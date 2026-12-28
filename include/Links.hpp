#pragma once

#include <string>

// YouTube live chat and Patreon login, through the same Beat Surgeon server as on PC.
namespace Surgeon::Links {
    void Start();
    void SignInYouTube();
    void SignOutYouTube();
    void SignInPatreon();
    void SignOutPatreon();
    std::string YouTubeStatus();
    std::string PatreonStatus();
    bool PatreonSupporter();
}
