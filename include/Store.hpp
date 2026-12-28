#pragma once

#include <string>

// Keeps the Twitch login encrypted with a key that stays in the Android Keystore.
// Never writes the tokens as plaintext.
namespace Surgeon::Store {
    // Empty when the file is missing, damaged, or the key can no longer decrypt it.
    // A damaged file is deleted so the player signs in again.
    std::string Load();
    bool Save(std::string const& text);
    void Clear();
    // Same key, a different file. name is letters only, like "links".
    std::string LoadNamed(std::string const& name);
    bool SaveNamed(std::string const& name, std::string const& text);
    void ClearNamed(std::string const& name);
}
