#pragma once

#include <string>

// Twitch EventSub. Used while the streamer is signed in.
namespace Surgeon::Sub {
    void Start(std::string access, std::string userId);
    void Stop();
    bool Live();
}
