#pragma once

#include <string>

#include "Config.hpp"
#include "Twitch.hpp"

namespace Surgeon::Chat {
    // Main thread only
    void Handle(Twitch::Message const& message);
    // Something bought with channel points. Empty when it started, otherwise why not.
    std::string Redeem(Command which, std::string const& user);
    // Set by moderators with !surgeon disable, until !surgeon enable or a restart
    bool Paused();
    void SetPaused(bool paused);
}
