#pragma once

#include <string>

// Twitch EventSub. Used while the streamer is signed in.
namespace Surgeon::Sub {
    void Start(std::string access, std::string userId);
    void Stop();
    // Call when event toggles change so newly enabled topics subscribe on the active session.
    void Sync();
    bool Live();
    bool LiveFollows();
    bool LiveSubs();
    bool LiveRaids();
    bool LiveRedemptions();
}
