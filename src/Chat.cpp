#include "Chat.hpp"

#include <algorithm>
#include <array>
#include <cctype>
#include <chrono>
#include <cstdlib>
#include <optional>
#include <sstream>
#include <vector>

#include "Account.hpp"
#include "Colors.hpp"
#include "Config.hpp"
#include "Effects.hpp"
#include "Events.hpp"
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
                Account::Say(std::string("BeatSurgeon commands are now ") + (paused ? "disabled." : "enabled."));
            } else if (auto command = Which(what); command && words.size() >= 3) {
                auto to = Lower(words[2]);
                if (to == "enable" || to == "on")
                    config.on[*command] = true;
                else if (to == "disable" || to == "off")
                    config.on[*command] = false;
                else
                    return;
                config.Save();
                Account::Say(std::string("BeatSurgeon set the !") + Commands[*command].key + " command to " + (config.on[*command] ? "enabled." : "disabled."));
            } else {
                return;
            }
            RefreshMenus();
        }

        // What stops every command right now
        std::string Blocked() {
            if (paused)
                return "turned off by a moderator";
            if (!Effects::InMap())
                return "not in a map";
            if (Effects::Multiplayer())
                return "not in multiplayer";
            if (Ranked::Blocks())
                return "ranked map";
            return "";
        }

        // Empty when it started
        std::string Run(Command command, std::string const& user, std::string const& name, std::string const& text, std::vector<std::string> const& words) {
            if (auto why = Blocked(); !why.empty())
                return why;
            if (!config.on[command])
                return "that command is off";
            auto now = Clock::now();
            if (now < readyAt[command])
                return "on cooldown";
            bool done = false;
            switch (command) {
                case Rainbow:
                    if (name.starts_with("note")) {
                        auto colors = Colors::Read(words, 1);
                        if (colors.size() < 2)
                            return "needs two colors";
                        done = Effects::NoteColor(colors[0], colors[1]);
                    } else {
                        done = Effects::Rainbow();
                    }
                    break;
                case Disappear: done = Effects::Disappear(); break;
                case Ghost: done = Effects::Ghost(); break;
                case Bomb: {
                    std::string shown = user;
                    if (name == "bmsg")
                        if (auto message = Trim(Cut(Trim(text.substr(words[0].size())), 70)); !message.empty())
                            shown = message + (config.showName ? "\n~" + Cut(user, 32) : "");
                    done = Effects::Bomb(shown);
                    break;
                }
                case Faster:
                case SuperFast:
                case Slower: done = Effects::Speed(command); break;
                case Flashbang: done = Effects::Flashbang(); break;
                default: break;
            }
            if (!done)
                return "could not start it";
            logger.info("{} used {}", user, name);
            readyAt[command] = now + std::chrono::seconds(config.cooldown[command]);
            return "";
        }

        // Commands for Beat Surgeon supporters
        bool IsExtra(std::string const& name) { return name == "glitter" || name == "raid" || name == "smsg" || name == "subcubes" || name == "fmsg"; }

        void Extra(Twitch::Message const& m, std::string const& name, std::string const& rest) {
            using Events::Kind;
            int number = std::atoi(rest.c_str());
            Events::Event event{Kind::Follow, Cut(rest, 100), 0};
            if (name == "glitter" || name == "raid") {
                if (number <= 0)
                    return;
                event = name == "raid" ? Events::Raid(m.user, number) : Events::Bits(std::min(number, 10000));
            } else if (name == "subcubes") {
                event = {Kind::Sub, "", number > 0 ? std::min(number, 1000) : 5};
            } else if (rest.empty()) {
                return;
            } else if (name == "smsg") {
                event = {Kind::Sub, m.user + "\n" + Cut(rest, 100), 5};
            }
            bool wanted = event.kind == Kind::Bits ? config.bitEffects : event.kind == Kind::Sub ? config.subEffects : event.kind == Kind::Raid ? config.raidEffects : config.followEffects;
            if (!wanted || !Blocked().empty())
                return;
            auto play = [event, user = m.user, name](bool allowed) {
                if (!allowed)
                    logger.info("{} asked for {}: needs a Beat Surgeon supporter", user, name);
                else if (Blocked().empty())
                    Events::Play(event);
            };
            if (Account::Supporter())
                play(true);
            else
                Account::AskSupporter(m.id, play);
        }
    }

    std::string Redeem(Command which, std::string const& user) {
        std::string name = Commands[which].key;
        auto why = Run(which, user, name, name, {name});
        if (!why.empty())
            logger.info("{} redeemed {}: {}", user, name, why);
        return why;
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
        bool extra = !command && IsExtra(name);
        if (!command && !extra)
            return;
        auto refuse = [&](std::string const& why) { logger.info("{} asked for {}: {}", m.user, name, why); };
        if (!trusted && !config.everyone && !(config.vips && m.vip) && !(config.subs && m.sub))
            return refuse("not allowed to use commands");
        if (extra)
            return Extra(m, name, Trim(text.substr(words[0].size())));
        if (auto why = Run(*command, m.user, name, text, words); !why.empty())
            refuse(why);
    }
}
