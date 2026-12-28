#pragma once

#include <string>

// Reads a Twitch chat without logging in, so it can't send messages.
namespace Surgeon::Twitch {
    struct Message {
        std::string user, text;
        bool mod = false, broadcaster = false, vip = false, sub = false;
    };

    // "name", "@name" or a twitch.tv link. Empty when it can't be a channel.
    std::string Clean(std::string text);
    void Connect(std::string const& channel);
    void Disconnect();
    // For the menu
    std::string Status();
}
