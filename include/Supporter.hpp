#pragma once

#include <cstdint>
#include <string>

namespace Surgeon::Supporter {
    struct Pass { int tier = 0; int64_t until = 0; };
    // Reads a supporter pass signed by Beat Surgeon's server. Tier 0 when it isn't genuine or belongs to someone else.
    Pass Read(std::string const& token, std::string const& userId);
}
