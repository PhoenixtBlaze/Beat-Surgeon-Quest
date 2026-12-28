#pragma once

#include "Twitch.hpp"

namespace Surgeon::Chat {
    // Main thread only
    void Handle(Twitch::Message const& message);
    // Set by moderators with !surgeon disable, until !surgeon enable or a restart
    bool Paused();
    void SetPaused(bool paused);
}
