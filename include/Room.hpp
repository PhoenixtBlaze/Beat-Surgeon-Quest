#pragma once

#include <string>

// Multiplayer+ sync, using the same room messages as Beat Surgeon on PC.
namespace Surgeon::Room {
    void Start();
    // Main thread. Reads the Multiplayer+ room and applies synced effects.
    void Tick();
    // True while this player is in a Multiplayer+ room and the room socket is open.
    bool Synced();
    bool Host();
    // A client sends its chat command to the host. False when it could not be sent.
    bool Forward(std::string const& command, std::string const& user);
    // The host publishes a one-shot so every player starts together.
    void Publish(std::string const& command, std::string const& user);
    // Host cooldown for a command, or -1 when this player is not following the host.
    int Cooldown(std::string const& command);
    bool CommandOn(std::string const& command, bool otherwise);
    bool RoomCommand(std::string const& command);
    void Admit(std::string const& command, std::string const& user);
    std::string Status();
}
