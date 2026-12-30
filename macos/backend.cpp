// The Mac implementation of the upstream client-backend contract.
#include "backend_hooks.hpp"
#include "startup.hpp"

#include <utility>

namespace {
std::filesystem::path userDirectory;
}

namespace noxsdl::macos {
void setSettingsDirectory(std::filesystem::path path) { userDirectory = std::move(path); }
}

namespace noxsdl::backend {
const std::filesystem::path& settingsDirectory(const std::filesystem::path& gameDir)
{
    return userDirectory.empty() ? gameDir : userDirectory;
}
// Retina drawing (every pixel of the display) unless the build turns it off: older Intel Macs
// draw at the display's point size, a quarter of the pixels, to keep the GPU cool.
SDL_WindowFlags additionalWindowFlags()
{
#if NOX_MAC_HIGH_PIXEL_DENSITY
    return SDL_WINDOW_HIGH_PIXEL_DENSITY;
#else
    return 0;
#endif
}

std::optional<SDL_Rect> usableRenderArea(SDL_Renderer* renderer)
{
    SDL_Rect area{};
    if (renderer && SDL_GetRenderSafeArea(renderer, &area) && area.w > 0 && area.h > 0) return area;
    return std::nullopt;
}

} // namespace noxsdl::backend
