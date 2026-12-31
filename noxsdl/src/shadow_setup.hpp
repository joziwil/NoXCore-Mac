// The shadow masks (noxcore/video/shadow_pack.hpp) the shadow copies of the pictures are made by, found, or
// made here from the player's own files. There are these files:
//   video_shadows.nxs      the game's own pictures', which comes with the game. Looked for beside noxcore.exe, in the
//                          game folder and in the user's settings folder. It fits when it was made from the game's
//                          video.idx, by rules no older than this program's.
//   video_hd_shadows.nxs   the HD image pack's, which comes with that pack: beside it, or in the settings folder
//                          (the HD animations' pack has its own likewise: video_hd_animations_shadows.nxs).
//                          It fits when it was made from that very pack. With none, the HD pictures go by their
//                          originals' masks.
// They're always looked for at start, whether or not dynamic shadows are on. What's missing or doesn't fit is made
// without asking, on a thread of its own: the game's own into the settings folder, an HD pack's beside it or, where
// that can't be written, in the settings folder too. With dynamic shadows on and no masks of the game's own pictures
// yet, the lighting stays Pixel Light till they're made. If they can't be made, it goes on with the pictures as they
// are.
#pragma once


#include "noxcore/video/shadow_pack.hpp"
#include "noxcore/video/shadows/make_masks.hpp"
#include "noxcore/util/joining_thread.hpp"

#include <SDL3/SDL.h>

#include <atomic>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <thread>
#include <vector>

namespace noxsdl {

/// The files made, one after the other, on a thread of its own and as many more as half the processor has (a
/// quarter with a game going on meanwhile).
class ShadowJob {
public:
    struct Task {
        std::filesystem::path hdPack; ///< whose pictures: this pack's, or (empty) the game's own
        std::filesystem::path file;   ///< where it's written
        /// Once it's finished, the masks (they're good also when the file couldn't be written).
        std::unique_ptr<nox::video::ShadowPack> masks;
    };
    ShadowJob(nox::shadows::GameArt game, std::vector<Task> tasks, bool inGame);
    /// Stops it, if it's still at it.
    ~ShadowJob();

    bool finished() const { return finished_; }
    int percent() const; ///< of the one it's at
    bool atHdPack() const { return atHdPack_; }
    // Once it's finished:
    std::vector<Task>& tasks() { return tasks_; }
    /// Why it stopped (then not every task has its masks); empty: it didn't.
    const std::string& error() const { return error_; }

private:
    void run();

    nox::shadows::GameArt game_;
    std::vector<Task> tasks_;
    int threads_ = 1;
    nox::shadows::Progress progress_;
    std::atomic<bool> atHdPack_{false};
    std::string error_;
    std::atomic<bool> finished_{false};
    nox::JoiningThread thread_; // (last: it's over before what it works on goes)
};

/// The App's.
struct ShadowSetup {
    /// --shadow-masks, once for each file: these and no others (none: the two files, found or made).
    std::vector<std::filesystem::path> only;
    bool waiting = false;   ///< dynamic shadows are wanted, and held back till there are masks
    bool without = false;   ///< making them failed: dynamic shadows go on, the pictures as they are
    bool tried = false;     ///< making the missing or out-of-date ones has been started
    bool looked = false;    ///< the files have been looked for
    // Those in use:
    bool any = false;       ///< there are some of the game's own pictures
    bool fits = false;      ///< and they fit
    std::set<std::filesystem::path> hdFits; ///< the HD packs whose own fit
    std::optional<std::uint32_t> videoIdx;  ///< the game's video.idx's CRC-32, once read
    std::map<std::filesystem::path, std::uint32_t> packIds; ///< the HD packs' ids, once read (0: it doesn't read)
    std::unique_ptr<ShadowJob> job;
};

} // namespace noxsdl
