#include <algorithm>
#include <list>

#include "Account.hpp"
#include "Chat.hpp"
#include "Config.hpp"
#include "Effects.hpp"
#include "Twitch.hpp"
#include "main.hpp"

#include "bsml/shared/BSML-Lite/Creation/Buttons.hpp"
#include "bsml/shared/BSML-Lite/Creation/Layout.hpp"
#include "bsml/shared/BSML-Lite/Creation/Misc.hpp"
#include "bsml/shared/BSML-Lite/Creation/Settings.hpp"
#include "bsml/shared/BSML-Lite/Creation/Text.hpp"
#include "bsml/shared/BSML.hpp"
#include "bsml/shared/BSML/Components/Settings/IncrementSetting.hpp"
#include "bsml/shared/BSML/Components/Settings/ToggleSetting.hpp"

#include "HMUI/CurvedTextMeshPro.hpp"
#include "HMUI/InputFieldView.hpp"
#include "HMUI/ViewController.hpp"
#include "UnityEngine/GameObject.hpp"
#include "UnityEngine/Transform.hpp"

namespace Surgeon {
    namespace {
        // Settings that chat or the other menu can change too
        struct Switch { SafePtrUnity<BSML::ToggleSetting> toggle; bool (*now)(int); int which; };
        std::list<Switch> switches;
        struct Line { SafePtrUnity<HMUI::CurvedTextMeshPro> text; std::string (*now)(); };
        std::list<Line> statuses;
        bool refreshing = false; // so showing a value doesn't count as changing it
        std::string typed;

        void Add(UnityEngine::Transform* to, std::string const& label, std::string const& hint, bool (*now)(int), int which, std::function<void(bool)> change) {
            auto toggle = BSML::Lite::CreateToggle(to, label, now(which), [change](bool on) {
                if (refreshing)
                    return;
                Guard("Changing a setting", [&]() {
                    change(on);
                    config.Save();
                    RefreshMenus();
                });
            });
            if (!hint.empty())
                BSML::Lite::AddHoverHint(toggle->get_gameObject(), hint);
            auto& entry = switches.emplace_back();
            entry.toggle = toggle;
            entry.now = now;
            entry.which = which;
        }
        // For a plain on/off setting
        template <bool Config::*Setting>
        void Add(UnityEngine::Transform* to, std::string const& label, std::string const& hint = "") {
            Add(to, label, hint, [](int) { return config.*Setting; }, 0, [](bool on) { config.*Setting = on; });
        }

        void Title(UnityEngine::Transform* to, std::string const& text) { BSML::Lite::CreateText(to, "<b>" + text + "</b>", 5.0f); }

        void Status(UnityEngine::Transform* to, std::string (*now)()) {
            auto& line = statuses.emplace_back();
            line.text = BSML::Lite::CreateText(to, now(), 4.0f);
            line.now = now;
        }

        void AddCommands(UnityEngine::Transform* to) {
            Add(to, "Commands on", "Moderators can also type !surgeon disable and !surgeon enable", [](int) { return !Chat::Paused(); }, 0, [](bool on) { Chat::SetPaused(!on); });
            for (int i = 0; i < CommandCount; i++)
                Add(to, Commands[i].label, Commands[i].hint, [](int which) { return config.on[which]; }, i, [i](bool on) { config.on[i] = on; });
        }

        void AddDemo(UnityEngine::Transform* to) {
            Add(to, "Try every effect in the next map", "Plays all effects one after another without a chat. Your score won't count", [](int) { return Effects::demo; }, 0, [](bool on) { Effects::demo = on; });
        }

        void Main(UnityEngine::Transform* view) {
            auto to = BSML::Lite::CreateScrollableSettingsContainer(view)->get_transform();
            Title(to, "Twitch chat");
            Status(to, Twitch::Status);
            typed = config.channel;
            BSML::Lite::CreateStringSetting(to, "Twitch channel", config.channel, [](StringW value) { typed = value ? static_cast<std::string>(value) : ""; });
            BSML::Lite::CreateUIButton(to, "Connect", []() {
                Guard("Connecting", []() {
                    auto channel = Twitch::Clean(typed);
                    if (channel.empty()) {
                        for (auto& line : statuses)
                            if (line.text && line.now == Twitch::Status)
                                line.text->set_text("Type your channel name first, like phoenixblaze0");
                        return;
                    }
                    config.channel = channel;
                    config.connect = true;
                    config.Save();
                    Twitch::Connect(channel);
                });
            });
            BSML::Lite::CreateUIButton(to, "Disconnect", []() {
                Guard("Disconnecting", []() {
                    config.connect = false;
                    config.Save();
                    Twitch::Disconnect();
                });
            });

            Title(to, "Twitch login");
            Status(to, Account::Status);
            BSML::Lite::CreateText(to, "Needed for channel points, follows and chat replies. Commands, bits, subs and raids work without it.", 3.0f);
            BSML::Lite::CreateUIButton(to, "Sign in with Twitch", []() { Guard("Signing in", Account::SignIn); });
            BSML::Lite::CreateUIButton(to, "Sign out", []() { Guard("Signing out", Account::SignOut); });
            Add<&Config::replies>(to, "Reply in chat", "Says in your chat when a reward is refunded or a moderator changes a command");

            Title(to, "Stream events");
            Add<&Config::bitEffects>(to, "Bits", "Your next cuts spray sparkles, more of them for more bits");
            Add<&Config::subEffects>(to, "Subs and gift subs", "Shows who it was, and your next cuts sparkle");
            Add<&Config::followEffects>(to, "Follows", "Shows who followed. Needs the Twitch login");
            Add<&Config::raidEffects>(to, "Raids", "Shows who raids, and one note sparkles for each raider, up to 100");
            BSML::Lite::CreateText(to, "Events during a ranked map or in the menu are shown in your next unranked map.", 3.0f);
            BSML::Lite::CreateText(to, "Beat Surgeon supporters can also use !glitter, !raid, !smsg, !subcubes and !fmsg.", 3.0f);

            Title(to, "Commands");
            AddCommands(to);
            Add<&Config::speedExclusive>(to, "One speed effect at a time");
            Add<&Config::showName>(to, "Show the name under !bmsg texts");
            BSML::Lite::CreateStringSetting(to, "Other name for !bomb", config.bombName, [](StringW value) {
                Guard("Renaming the bomb", [&]() {
                    std::string name = value ? static_cast<std::string>(value) : "";
                    std::erase_if(name, [](unsigned char c) { return c == '!' || std::isspace(c); });
                    config.bombName = name.empty() ? "bomb" : name;
                    config.Save();
                });
            });

            Title(to, "Who can use commands");
            Add<&Config::everyone>(to, "Everyone", "Moderators and you can always use them");
            Add<&Config::vips>(to, "VIPs");
            Add<&Config::subs>(to, "Subscribers");

            Title(to, "Cooldowns in seconds");
            for (int i = 0; i < CommandCount; i++)
                BSML::Lite::CreateIncrementSetting(to, Commands[i].label, 0, 5, config.cooldown[i], 0, 600, [i](float value) {
                    config.cooldown[i] = (int) value;
                    config.Save();
                    if (config.points[i])
                        Account::SyncRewards(true);
                });

            Title(to, "Channel points");
            BSML::Lite::CreateText(to, "Needs the Twitch login and an Affiliate or Partner channel. Viewers get their points back when it can't start.", 3.0f);
            for (int i = 0; i < CommandCount; i++) {
                Add(to, Commands[i].label, "Adds a reward for this to your channel. The command itself has to be on too", [](int which) { return config.points[which]; }, i, [i](bool on) {
                    config.points[i] = on;
                    Account::SyncRewards(true);
                });
                BSML::Lite::CreateIncrementSetting(to, "Cost", 0, 100, config.cost[i], 100, 100000, [i](float value) {
                    config.cost[i] = (int) value;
                    config.Save();
                    Account::SyncRewards(true);
                });
            }

            Title(to, "Ranked maps");
            Add<&Config::protectRanked>(to, "No commands on ranked maps");
            Add<&Config::beatLeader>(to, "Check BeatLeader");
            Add<&Config::scoreSaber>(to, "Check ScoreSaber");
            Add<&Config::accSaber>(to, "Check AccSaber");

            Title(to, "Try it");
            AddDemo(to);
            BSML::Lite::CreateText(to, "Flashbang is a bright flash. Turn it off if you or your viewers are sensitive to flashing lights.", 3.0f);
            BSML::Lite::CreateText(to, "Beat Surgeon by PhoenixBlaze0. Quest port by iamgage, version " VERSION, 3.0f);
        }

        void Tab(UnityEngine::Transform* view) {
            auto to = BSML::Lite::CreateScrollableSettingsContainer(view)->get_transform();
            Status(to, Twitch::Status);
            AddCommands(to);
            AddDemo(to);
        }
    }

    void RefreshMenus() {
        Guard("Refreshing the menu", []() {
            statuses.remove_if([](auto& line) { return !line.text; });
            switches.remove_if([](auto& entry) { return !entry.toggle; });
            for (auto& line : statuses)
                line.text->set_text(line.now());
            refreshing = true;
            for (auto& entry : switches)
                Guard("Refreshing a switch", [&]() {
                    if (bool now = entry.now(entry.which); entry.toggle->get_Value() != now)
                        entry.toggle->set_Value(now);
                });
            refreshing = false;
        });
    }

    void RegisterMenus() {
        BSML::Register::RegisterMainMenu("Beat Surgeon", "Beat Surgeon", "Let your Twitch chat mess with your gameplay", [](HMUI::ViewController* self, bool first, bool, bool) {
            Guard("Opening the menu", [&]() {
                if (first)
                    Main(self->get_transform());
                else
                    RefreshMenus();
            });
        });
        BSML::Register::RegisterGameplaySetupTab("Surgeon", [](UnityEngine::GameObject* self, bool first) {
            Guard("Opening the tab", [&]() {
                if (first)
                    Tab(self->get_transform());
                else
                    RefreshMenus();
            });
        });
    }
}
