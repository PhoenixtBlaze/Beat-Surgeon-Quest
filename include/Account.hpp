#pragma once

#include <functional>
#include <string>

// The streamer's own Twitch login, through Beat Surgeon's server like on PC.
// Needed for channel points, follows, chat replies and supporter commands.
namespace Surgeon::Account {
    void Start();
    void SignIn();
    void SignOut();
    std::string Status();
    bool SignedIn();
    // The streamer supports Beat Surgeon
    bool Supporter();
    // Asks the server if a viewer does. The answer comes back on the main thread.
    void AskSupporter(std::string userId, std::function<void(bool)> answer);
    // Brings the channel point rewards in line with the settings. Main thread only.
    // Rewards are only switched off when the player changed something, so the PC mod's stay as they are.
    void SyncRewards(bool changed);
    void Say(std::string message);
}
