#pragma once
#include "game/GameState.hpp"
#include <string>

namespace miami {

class SaveSystem {
public:
    static bool saveSlot(int slot, const GameState& state, const std::string& saveDir = "saves");
    static bool loadSlot(int slot, GameState& state, const std::string& saveDir = "saves");
    static bool slotExists(int slot, const std::string& saveDir = "saves");
};

} // namespace miami
