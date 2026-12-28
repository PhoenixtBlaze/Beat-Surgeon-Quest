#include "Chat.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <optional>
#include <sstream>
#include <vector>

#include "Colors.hpp"
#include "Config.hpp"
#include "Effects.hpp"
#include "Ranked.hpp"
#include "main.hpp"

namespace Surgeon::Chat {
    namespace {
        using Clock = std::chrono::steady_clock;
        std::array<Clock::time_point, CommandCount> readyAt{};
        bool paused = false;

        std::string Lower(std::string text) {
            std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::tolower(c); });
            return text;
        }

        std::vector<std::string> Words(std::string const& text) {
            std::istringstream in(text);
            std::vector<std::string> words;
            for (std::string word; in >> word;)
                words.push_back(word);
            return words;
        }

        std::optional<Command> Which(std::string const& name) {
            if (name == "notecolor" || name == "notecolour" || name == "rainbownotes")
                return Rainbow;
            if (name == "disappearingarrows")
                return Disappear;
            if (name == "ghostnotes")
                return Ghost;
            if (name == "bmsg" || name == Lower(config.bombName))
                return Bomb;
            for (int i = 0; i < CommandCount; i++)
                if (name == Commands[i].key)
                    return (Command) i;
            return std::nullopt;
        }

        // Cuts after a number of letters, never inside one
        std::string Cut(std::string const& text, size_t max) {
            size_t letters = 0;
            for (size_t i = 0; i < text.size(); i++)
                if ((text[i] & 0xC0) != 0x80 && letters++ == max)
                    return text.substr(0, i);
            return text;
        }

        std::string Trim(std::string text) {
            auto from = text.find_first_not_of(" \t");
            if (from == std::string::npos)
                return "";
            return text.substr(from, text.find_last_not_of(" \t") - from + 1);
        }

        void Moderate(std::vector<std::string> const& words) {
            if (words.size() < 2)
                return;
            auto what = Lower(words[1]);
            if (what == "disable" || what == "enable") {
                paused = what == "disable";
            } else if (auto command = Which(what); command && words.size() >= 3) {
                auto to = Lower(words[2]);
                if (to == "enable" || to == "on")
                    config.on[*command] = true;
                else if (to == "disable" || to == "off")
                    config.on[*command] = false;
                else
                    return;
                config.Save();
            } else {
                return;
            }
            RefreshMenus();
        }
    }

    bool Paused() { return paused; }
    void SetPaused(bool to) { paused = to; }

    void Handle(Twitch::Message const& m) {
        // the first word that starts with !, wherever it is in the message
        size_t start = m.text.find('!');
        while (start != std::string::npos && start > 0 && m.text[start - 1] != ' ')
            start = m.text.find('!', start + 1);
        if (start == std::string::npos)
            return;
        auto text = m.text.substr(start + 1);
        auto words = Words(text);
        if (words.empty() || text[0] == ' ')
            return;
        auto name = Lower(words[0]);
        bool trusted = m.mod || m.broadcaster;
        if (name == "surgeon") {
            if (trusted)
                Moderate(words);
            return;
        }
        auto command = Which(name);
        if (!command)
            return;
        auto refuse = [&](char const* why) { logger.info("{} asked for {}: {}", m.user, name, why); };
        if (paused)
            return refuse("turned off by a moderator");
        if (!config.on[*command])
            return refuse("that command is off");
        if (!trusted && !config.everyone && !(config.vips && m.vip) && !(config.subs && m.sub))
            return refuse("not allowed to use commands");
        if (!Effects::InMap())
            return refuse("not in a map");
        if (Effects::Multiplayer())
            return refuse("not in multiplayer");
        if (Ranked::Blocks())
            return refuse("ranked map");
        auto now = Clock::now();
        if (now < readyAt[*command])
            return refuse("on cooldown");

        bool done = false;
        switch (*command) {
            case Rainbow:
                if (name.starts_with("note")) {
                    auto colors = Colors::Read(words, 1);
                    if (colors.size() < 2)
                        return refuse("needs two colors");
                    done = Effects::NoteColor(colors[0], colors[1]);
                } else {
                    done = Effects::Rainbow();
                }
                break;
            case Disappear: done = Effects::Disappear(); break;
            case Ghost: done = Effects::Ghost(); break;
            case Bomb: {
                std::string shown = m.user;
                if (name == "bmsg")
                    if (auto message = Trim(Cut(Trim(text.substr(words[0].size())), 70)); !message.empty())
                        shown = message + (config.showName ? "\n~" + Cut(m.user, 32) : "");
                done = Effects::Bomb(shown);
                break;
            }
            case Faster: done = Effects::Speed(Faster); break;
            case SuperFast: done = Effects::Speed(SuperFast); break;
            case Slower: done = Effects::Speed(Slower); break;
            case Flashbang: done = Effects::Flashbang(); break;
            default: break;
        }
        if (!done)
            return refuse("could not start it");
        logger.info("{} used {}", m.user, name);
        readyAt[*command] = now + std::chrono::seconds(config.cooldown[*command]);
    }
}
