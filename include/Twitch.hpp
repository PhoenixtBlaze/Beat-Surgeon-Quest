#pragma once

#include <string>

// Reads a Twitch chat over TLS without logging in. Bits, subs and raids are in there too.
namespace Surgeon::Twitch {
    struct Message {
        std::string user, text, id;
        bool mod = false, broadcaster = false, vip = false, sub = false;
    };

    // "name", "@name" or a twitch.tv link. Empty when it can't be a channel.
    std::string Clean(std::string text);
    void Connect(std::string const& channel);
    void Disconnect();
    // For the menu
    std::string Status();
}
