#ifndef UTIL_ASSETS_PATH_HPP
#define UTIL_ASSETS_PATH_HPP

// Locates PTSD's own assets (shaders) at runtime, so a build can be moved to
// another folder or machine. The first existing folder wins:
//   1. $PTSD_ASSETS_DIR
//   2. ptsd-assets/ next to the executable (what `cmake --install` creates)
//   3. PTSD_ASSETS_DIR, the source-tree path compiled in by CMake
// Added for the PokemonRIPOFF Release build; only used inside PTSD's .cpp files.

#include <SDL_filesystem.h>
#include <SDL_stdinc.h>

#include <cstdlib>
#include <filesystem>
#include <string>
#include <system_error>

namespace Util {

inline const std::string &AssetsDir() {
    static const std::string dir = [] {
        namespace fs = std::filesystem;
        std::error_code ec;
        if (const char *env = std::getenv("PTSD_ASSETS_DIR");
            env && fs::is_directory(fs::u8path(env), ec)) {
            return std::string(env);
        }
        if (char *base = SDL_GetBasePath()) {
            std::string next = std::string(base) + "ptsd-assets";
            SDL_free(base);
            if (fs::is_directory(fs::u8path(next), ec)) {
                return next;
            }
        }
        return std::string(PTSD_ASSETS_DIR);
    }();
    return dir;
}

// AssetsDir() + "/" + relative, e.g. AssetsPath("shaders/Base.vert").
inline std::string AssetsPath(const std::string &relative) {
    return AssetsDir() + "/" + relative;
}

} // namespace Util

#endif
