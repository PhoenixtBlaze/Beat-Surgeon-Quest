#pragma once

#include <string>

// Twitch EventSub. Used while the streamer is signed in.
namespace Surgeon::Sub {
    void Start(std::string access, std::string userId);
    void Stop();
    // True while Twitch sends this kind of event, for example "channel.raid". Otherwise chat or polling has to cover it.
    bool Live(std::string const& type);
}
