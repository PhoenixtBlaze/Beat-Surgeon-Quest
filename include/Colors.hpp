#pragma once

#include <string>
#include <vector>

#include "UnityEngine/Color.hpp"

namespace Surgeon::Colors {
    // Up to two colours from chat words: names of up to three words ("light blue") or hex, with or without #
    std::vector<UnityEngine::Color> Read(std::vector<std::string> const& words, size_t from);
}
