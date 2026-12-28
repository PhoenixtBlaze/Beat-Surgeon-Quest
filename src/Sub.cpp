// Twitch EventSub over the same websocket Twitch documents. The access token is never logged.

#include "Sub.hpp"

#include <chrono>
#include <algorithm>
#include <map>
#include <mutex>
#include <string>
#include <thread>

#include "Account.hpp"
#include "Config.hpp"
#include "Events.hpp"
#include "Net.hpp"
#include "Wire.hpp"
#include "main.hpp"

#include "beatsaber-hook/shared/rapidjson/include/rapidjson/document.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/stringbuffer.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/writer.h"

namespace Surgeon::Sub {
    namespace {
        std::mutex lock;
        bool live = false, stop = false;
        std::string access, userId, session;
        std::thread worker;

        std::string Word(rapidjson::Value const& from, char const* key) {
            if (!from.IsObject())
                return "";
            auto it = from.FindMember(key);
            return it != from.MemberEnd() && it->value.IsString() ? it->value.GetString() : "";
        }

        void Subscribe(std::string const& type, std::string const& version, std::map<std::string, std::string> const& condition) {
            auto token = Account::Access();
            auto sessionId = [&]() { std::lock_guard guard(lock); return session; }();
            if (token.empty() || sessionId.empty())
                return;
            rapidjson::StringBuffer buffer;
            rapidjson::Writer<rapidjson::StringBuffer> w(buffer);
            w.StartObject();
            w.Key("type"); w.String(type.c_str());
            w.Key("version"); w.String(version.c_str());
            w.Key("condition");
            w.StartObject();
            for (auto& [key, value] : condition) {
                w.Key(key.c_str());
                w.String(value.c_str());
            }
            w.EndObject();
            w.Key("transport");
            w.StartObject();
            w.Key("method"); w.String("websocket");
            w.Key("session_id"); w.String(sessionId.c_str());
            w.EndObject();
            w.EndObject();
            auto reply = Net::Send("POST", "https://api.twitch.tv/helix/eventsub/subscriptions", {"Authorization: Bearer " + token, "Client-Id: dyq6orcrvl9cxd8d1usx6rtczt3tfb", "Content-Type: application/json"}, buffer.GetString());
            if (!reply.Good())
                logger.warn("EventSub {} : {}", type, reply.status);
        }

        void SubscribeAll() {
            auto id = Account::UserId();
            if (id.empty())
                return;
            if (config.followEffects)
                Subscribe("channel.follow", "2", {{"broadcaster_user_id", id}, {"moderator_user_id", id}});
            if (config.subEffects) {
                Subscribe("channel.subscribe", "1", {{"broadcaster_user_id", id}});
                Subscribe("channel.subscription.message", "1", {{"broadcaster_user_id", id}});
                Subscribe("channel.subscription.gift", "1", {{"broadcaster_user_id", id}});
            }
            if (config.raidEffects)
                Subscribe("channel.raid", "1", {{"to_broadcaster_user_id", id}});
            Subscribe("channel.channel_points_custom_reward_redemption.add", "1", {{"broadcaster_user_id", id}});
        }

        void Notice(rapidjson::Document& d) {
            if (!d.HasMember("payload") || !d["payload"].HasMember("event"))
                return;
            auto& event = d["payload"]["event"];
            std::string type = d.HasMember("metadata") ? Word(d["metadata"], "subscription_type") : "";
            if (type == "channel.follow" && config.followEffects) {
                auto name = Word(event, "user_name");
                Later([name]() { Events::Add(Events::Follow(name.empty() ? "Someone" : name)); });
            } else if (type == "channel.raid" && config.raidEffects) {
                auto name = Word(event, "from_broadcaster_user_name");
                int viewers = event.HasMember("viewers") && event["viewers"].IsInt() ? event["viewers"].GetInt() : 1;
                Later([name, viewers]() { Events::Add(Events::Raid(name.empty() ? "Someone" : name, viewers)); });
            } else if ((type == "channel.subscribe" || type == "channel.subscription.message" || type == "channel.subscription.gift") && config.subEffects) {
                auto name = Word(event, "user_name");
                if (name.empty())
                    name = "Someone";
                std::string text = name + "\nSubscribed!";
                int notes = 10;
                if (type == "channel.subscription.gift") {
                    int count = event.HasMember("total") && event["total"].IsInt() ? event["total"].GetInt() : 1;
                    text = name + "\nGifted " + std::to_string(std::max(count, 1)) + (count == 1 ? " Sub!" : " Subs!");
                    notes = 5 * std::min(std::max(count, 1), 200);
                }
                Later([text, notes]() { Events::Add(Events::Event{Events::Kind::Sub, text, notes}); });
            } else if (type == "channel.channel_points_custom_reward_redemption.add") {
                auto id = Word(event, "id");
                if (!id.empty())
                    Account::NoteReward(id);
            }
        }

        void Run() {
            int wait = 1;
            while (true) {
                {
                    std::lock_guard guard(lock);
                    if (stop)
                        return;
                }
                Wire::Socket socket;
                if (!socket.Open("wss://eventsub.wss.twitch.tv/ws", {})) {
                    std::this_thread::sleep_for(std::chrono::seconds(wait));
                    wait = std::min(wait * 2, 30);
                    continue;
                }
                wait = 1;
                while (true) {
                    {
                        std::lock_guard guard(lock);
                        if (stop) {
                            socket.Close();
                            live = false;
                            return;
                        }
                    }
                    std::string text;
                    if (!socket.Recv(text))
                        break;
                    if (text.empty()) {
                        std::this_thread::sleep_for(std::chrono::milliseconds(50));
                        continue;
                    }
                    rapidjson::Document d;
                    d.Parse(text.c_str());
                    if (d.HasParseError() || !d.IsObject())
                        continue;
                    std::string kind = d.HasMember("metadata") ? Word(d["metadata"], "message_type") : "";
                    if (kind == "session_welcome") {
                        std::string id;
                        if (d.HasMember("payload") && d["payload"].HasMember("session"))
                            id = Word(d["payload"]["session"], "id");
                        {
                            std::lock_guard guard(lock);
                            session = id;
                            live = !session.empty();
                        }
                        SubscribeAll();
                    } else if (kind == "notification") {
                        Notice(d);
                    } else if (kind == "session_reconnect") {
                        break;
                    }
                }
                socket.Close();
                {
                    std::lock_guard guard(lock);
                    live = false;
                    session.clear();
                }
                std::this_thread::sleep_for(std::chrono::seconds(2));
            }
        }
    }

    void Start(std::string token, std::string id) {
        Stop();
        {
            std::lock_guard guard(lock);
            access = std::move(token);
            userId = std::move(id);
            stop = false;
        }
        worker = std::thread(Run);
        worker.detach();
    }

    void Stop() {
        {
            std::lock_guard guard(lock);
            stop = true;
            live = false;
            access.clear();
            userId.clear();
            session.clear();
        }
    }

    bool Live() {
        std::lock_guard guard(lock);
        return live;
    }
}
