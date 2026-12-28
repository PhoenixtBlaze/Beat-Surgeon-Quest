#pragma once

#include <string>

// Commands are blocked on ranked maps, and while a map is still being checked.
namespace Surgeon::Ranked {
    // hash is empty for the game's own songs, which are never ranked
    void Check(std::string hash, std::string mode, int difficulty);
    bool Blocks();
    // True once this map's checks have finished and the map is ranked
    bool Ranked();
}
