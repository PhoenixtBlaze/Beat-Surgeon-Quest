#pragma once

#include <string>

// Multiplayer+ sync, using the same room messages as Beat Surgeon on PC.
namespace Surgeon::Room {
    void Start();
    // Main thread. Reads the Multiplayer+ room, drains the host queue, and applies synced effects.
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
    // Admits a command on the host. Empty string when admitted/queued, otherwise why it was rejected.
    std::string Admit(std::string const& command, std::string const& user, bool fromPoints = false, bool fromRemote = false);
    // Releases a duration slot when an effect finishes or the map ends.
    void NotifyEffectEnded(std::string const& key);
    void ResetActive();
    std::string Status();
}
