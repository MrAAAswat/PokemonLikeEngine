#include "GameSettings.hpp"
#include "ResourcePaths.hpp"
#include "Util/BGM.hpp"
#include "Util/Logger.hpp"

#include <algorithm>
#include <fstream>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

std::string GameSettings::FilePath() {
    return ResourcePaths::UserFile("settings.json");
}

void GameSettings::Load() {
    std::ifstream f(FilePath());
    if (f.is_open()) {
        try {
            json j;
            f >> j;
            s_Volume = std::clamp(j.value("volume", s_Volume), 0, 100);
        } catch (const std::exception& e) {
            LOG_WARN("GameSettings: could not parse {}: {}", FilePath(), e.what());
        }
    }
    ApplyVolume();
}

void GameSettings::Save() {
    json j;
    j["volume"] = s_Volume;
    std::ofstream f(FilePath());
    if (!f.is_open()) {
        LOG_ERROR("GameSettings: could not write {}", FilePath());
        return;
    }
    f << j.dump(4);
}

void GameSettings::SetVolume(int percent) {
    s_Volume = std::clamp(percent, 0, 100);
    ApplyVolume();
}

void GameSettings::ApplyVolume() {
    int mixVol = s_Volume * MIX_MAX_VOLUME / 100;
    Mix_VolumeMusic(mixVol);
    Mix_Volume(-1, mixVol);   // all SFX channels
}
