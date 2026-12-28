#pragma once

#include <string>

// Local Integration API. Off until the player turns it on.
namespace Surgeon::Api {
    void Start();
    void Apply();
    std::string Status();
}
