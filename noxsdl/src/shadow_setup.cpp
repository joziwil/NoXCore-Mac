// The shadow masks, found, or made (shadow_setup.hpp).
#include "shadow_setup.hpp"

#include "app.hpp"
#include "backend_hooks.hpp"
#include "map_cache_dir.hpp"
#include "exe_dir.hpp"

#include "noxcore/io/file.hpp"
#include "noxcore/strings/l10n.hpp"
#include "noxcore/video/image_pack.hpp"

#include <algorithm>
#include <map>
#include <span>
#include <utility>

namespace noxsdl {

namespace fs = std::filesystem;

namespace {


std::uint32_t videoIdxCrc(App& app)
{
    auto& crc = app.shadowSetup.videoIdx;
    if (!crc) {
        crc = nox::video::packCrc(nox::readFileBytes(app.gameDir / "video.idx"));
    }
    return *crc;
}

/// The HD packs there are, in use or not: the images' and the animations'.
std::vector<fs::path> hdPacks(const App& app)
{
    std::vector<fs::path> packs;
    for (const fs::path& pack : {app.imagePack, app.animationPack}) {
        if (!pack.empty()) {
            packs.push_back(pack);
        }
    }
    return packs;
}

/// An HD pack's id.
std::uint32_t idOf(App& app, const fs::path& pack)
{
    const auto [at, fresh] = app.shadowSetup.packIds.try_emplace(pack, 0);
    if (fresh) {
        try {
            at->second = nox::video::imagePackId(pack);
        } catch (const std::exception& ex) {
            SDL_Log("image pack %s: %s", nox::pathUtf8(pack).c_str(), ex.what());
        }
    }
    return at->second;
}

/// The HD pack whose pictures the masks read from `file` are of: the one they were made from, else the one
/// they're named after, else the images'. Empty: there's no pack.
fs::path packOf(App& app, const nox::video::ShadowPack& masks, const fs::path& file)
{
    const std::vector<fs::path> packs = hdPacks(app);
    for (const fs::path& pack : packs) {
        if (masks.imagePack() == idOf(app, pack)) {
            return pack;
        }
    }
    for (const fs::path& pack : packs) {
        if (nox::video::hdShadowPackFile(pack).filename() == file.filename()) {
            return pack;
        }
    }
    return app.imagePack;
}

/// The cache draws by these from now on, `pack`'s own or (empty) the game's pictures'; what it made by others is
/// made again.
void use(App& app, std::unique_ptr<nox::video::ShadowPack> masks, const fs::path& pack)
{
    ShadowSetup& s = app.shadowSetup;
    const bool right = masks->rules() >= nox::video::kShadowRules;
    if (!pack.empty()) {
        const bool same = masks->imagePack() == idOf(app, pack);
        if (same && right) {
            s.hdFits.insert(pack);
        } else {
            s.hdFits.erase(pack);
        }
        app.sprites->setHdShadowMasks(pack, std::move(masks), !same);
    } else {
        const bool same = masks->sourceIdxCrc() == videoIdxCrc(app);
        s.any = true;
        s.fits = same && right;
        app.sprites->setShadowMasks(std::move(masks), !same);
    }
}

/// Looks for the files: of each kind the first that fits, or else the first there is.
void look(App& app)
{
    ShadowSetup& s = app.shadowSetup;
    s.looked = true;
    std::vector<fs::path> files = s.only;
    if (files.empty()) {
        for (const fs::path& dir : {exeFolder(), app.gameDir, prefFolder()}) {
            files.push_back(dir / nox::video::kShadowPackFile);
        }
        for (const fs::path& pack : hdPacks(app)) {
            const fs::path hd = nox::video::hdShadowPackFile(pack);
            files.push_back(hd);
            files.push_back(prefFolder() / hd.filename());
        }
        if (!hdPacks(app).empty()) {
            files.push_back(exeFolder() / nox::video::kNewerHdShadowFile);
        }
    }
    struct Found {
        std::unique_ptr<nox::video::ShadowPack> masks;
        bool fitting = false;
    };
    std::map<fs::path, Found> found; // (by the pack they're of, none for the game's own pictures)
    for (const fs::path& file : files) {
        std::error_code ec;
        if (!fs::is_regular_file(file, ec)) {
            continue;
        }
        try {
            auto masks = std::make_unique<nox::video::ShadowPack>(file);
            const bool ofHd = masks->imagePack() != 0;
            const fs::path pack = ofHd ? packOf(app, *masks, file) : fs::path();
            const bool fitting = masks->rules() >= nox::video::kShadowRules &&
                                 (!ofHd ? masks->sourceIdxCrc() == videoIdxCrc(app) : !pack.empty() && masks->imagePack() == idOf(app, pack));
            SDL_Log("shadow masks %s: %zu, of %s%s", nox::pathUtf8(file).c_str(), masks->size(),
                    ofHd ? "an HD image pack's pictures" : "the game's own pictures",
                    fitting ? "" : "; not made from the ones there are now: each picture checked before its mask is used");
            if (ofHd && pack.empty()) {
                continue;
            }
            Found& to = found[pack];
            if (!to.masks || (fitting && !to.fitting)) {
                to = {std::move(masks), fitting};
            }
        } catch (const std::exception& ex) {
            SDL_Log("shadow masks %s: %s", nox::pathUtf8(file).c_str(), ex.what());
        }
    }
    for (auto& [pack, best] : found) {
        use(app, std::move(best.masks), pack);
    }
}

/// Makes what's missing or doesn't fit, on a thread of its own, with nothing asked or shown.
void start(App& app)
{
    ShadowSetup& s = app.shadowSetup;
    const auto writable = [](const fs::path& dir) { return !dir.empty() && canWriteIn(dir) ? dir : prefFolder(); };
    std::vector<ShadowJob::Task> tasks;
    if (!s.fits) {
        // (never beside noxcore.exe, where an update puts the one that comes with the game)
        tasks.push_back({{}, prefFolder() / nox::video::kShadowPackFile, {}});
    }
    for (const fs::path& pack : hdPacks(app)) {
        if (s.hdFits.contains(pack)) {
            continue;
        }
        const fs::path hd = nox::video::hdShadowPackFile(pack);
        tasks.push_back({pack, writable(hd.parent_path()) / hd.filename(), {}});
    }
    if (tasks.empty()) {
        return;
    }
    s.tried = true;
    SDL_Log("shadow masks: missing or out of date, making them");
    s.job = std::make_unique<ShadowJob>(nox::shadows::GameArt{app.gameDir / "video.bag", app.gameDir / "video.idx", app.gameDir / "thing.bin"},
                                        std::move(tasks), app.live != nullptr);
}

void finish(App& app)
{
    ShadowSetup& s = app.shadowSetup;
    const auto job = std::move(s.job);
    if (job->error().empty()) {
        const bool others = s.any || app.light.shadows(); // (or by none: with dynamic shadows on all the same)
        for (auto& task : job->tasks()) {
            if (task.masks) {
                use(app, std::move(task.masks), task.hdPack);
            }
        }
        if (others) {
            remakePictures(app, app.sprites->usingPack(app.imagePack), app.sprites->usingPack(app.animationPack));
        }
    } else {
        s.without = true; // (dynamic shadows go on, the pictures as they are)
    }
    if (std::exchange(s.waiting, false)) {
        const OptionsWindow::Extras e = currentExtras(app); // (with dynamic shadows, as wanted)
        applyExtras(app, e);
    }
}

} // namespace

// ---------------------------------------------------------------------------------- ShadowJob

ShadowJob::ShadowJob(nox::shadows::GameArt game, std::vector<Task> tasks, bool inGame)
    : game_(std::move(game)), tasks_(std::move(tasks)),
      threads_(static_cast<int>(std::max(1u, std::thread::hardware_concurrency() / (inGame ? 4 : 2)))), thread_([this] { run(); })
{
}

ShadowJob::~ShadowJob() { progress_.cancel = true; }

int ShadowJob::percent() const
{
    const std::size_t total = progress_.total;
    return total == 0 ? 0 : static_cast<int>(std::min<std::size_t>(100, progress_.done * 100 / total));
}

void ShadowJob::run()
{
    try {
        for (Task& task : tasks_) {
            const std::uint64_t from = SDL_GetTicks();
            progress_.total = 0;
            progress_.done = 0;
            atHdPack_ = !task.hdPack.empty();
            auto made = nox::shadows::makeMasks(game_, nox::shadows::builtInTables(), threads_, false, &progress_, task.hdPack);
            if (progress_.cancel) {
                break;
            }
            for (const std::string& warning : made.warnings) {
                SDL_Log("shadow masks: %s", warning.c_str());
            }
            const auto bytes = nox::video::writeShadowPack(std::move(made.masks), {made.imageCount, made.sourceIdxCrc, made.imagePack},
                                                           nox::video::ShadowPress::Quick);
            task.masks = std::make_unique<nox::video::ShadowPack>(std::span<const std::uint8_t>(bytes));
            const bool written = nox::tryReplaceFileBytes(task.file, bytes);
            SDL_Log("shadow masks: made in %llu ms on %d threads, of %s, %s %s", static_cast<unsigned long long>(SDL_GetTicks() - from), threads_,
                    atHdPack_ ? "the HD image pack's pictures" : "the game's own pictures",
                    written ? "kept in" : "but they couldn't be written to", nox::pathUtf8(task.file).c_str());
        }
    } catch (const std::exception& ex) {
        error_ = ex.what();
        SDL_Log("shadow masks: couldn't be made: %s", ex.what());
    }
    finished_ = true;
}

// ---------------------------------------------------------------------------------- the App's

bool shadowMasksReady(App& app, bool wanted)
{
    ShadowSetup& s = app.shadowSetup;
    if (!app.sprites) {
        return true;
    }
    if (!s.looked) {
        look(app);
    }
    const bool hdMissing = std::ranges::any_of(hdPacks(app), [&](const fs::path& pack) { return !s.hdFits.contains(pack); });
    // (--shadow-masks: these files and no others, none made)
    if ((!s.fits || hdMissing) && !s.tried && !s.job && s.only.empty()) {
        start(app);
    }
    // Dynamic shadows wait only while there are no masks of the game's own pictures at all.
    s.waiting = wanted && !s.any && s.job != nullptr;
    if (s.waiting) {
        return false; // (Pixel Light, till they're made)
    }
    if (wanted && !s.any) {
        SDL_Log("shadow masks: none (%s): with dynamic shadows the pictures keep their painted ones too", nox::video::kShadowPackFile);
    }
    return true;
}

void shadowSetupFrame(App& app)
{
    ShadowSetup& s = app.shadowSetup;
    if (s.job && s.job->finished()) {
        finish(app);
    }
}

} // namespace noxsdl
