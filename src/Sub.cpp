// Twitch EventSub over WebSocket. Access tokens are never logged.

#include "Sub.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <map>
#include <mutex>
#include <set>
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
        using Clock = std::chrono::steady_clock;

        std::mutex lock;
        std::atomic<uint64_t> generation{0};
        std::atomic<bool> syncRequested{false};
        bool liveFollows = false, liveSubs = false, liveRaids = false, liveRedemptions = false;
        std::string access, userId;

        void ResetLive() {
            std::lock_guard guard(lock);
            liveFollows = liveSubs = liveRaids = liveRedemptions = false;
        }

        std::string Word(rapidjson::Value const& from, char const* key) {
            if (!from.IsObject())
                return "";
            auto it = from.FindMember(key);
            return it != from.MemberEnd() && it->value.IsString() ? it->value.GetString() : "";
        }

        bool SleepStep(uint64_t mine, int totalMs) {
            for (int elapsed = 0; elapsed < totalMs; elapsed += 100) {
                if (mine != generation.load())
                    return false;
                std::this_thread::sleep_for(std::chrono::milliseconds(std::min(100, totalMs - elapsed)));
            }
            return mine == generation.load();
        }

        bool Subscribe(std::string const& sessionId, std::string const& type, std::string const& version, std::map<std::string, std::string> const& condition) {
            auto token = Account::Access();
            if (token.empty() || sessionId.empty())
                return false;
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
            auto reply = Net::Send("POST", "https://api.twitch.tv/helix/eventsub/subscriptions", {
                "Authorization: Bearer " + token,
                "Client-Id: dyq6orcrvl9cxd8d1usx6rtczt3tfb",
                "Content-Type: application/json",
            }, buffer.GetString());
            if (reply.Good() || reply.status == 409)
                return true;
            logger.warn("EventSub {} : {}", type, reply.status);
            return false;
        }

        void Reconcile(uint64_t mine, std::string const& sessionId, std::set<std::string>& subscribed) {
            auto id = Account::UserId();
            if (id.empty() || sessionId.empty() || mine != generation.load())
                return;
            auto ensure = [&](std::string const& type, std::string const& version, std::map<std::string, std::string> const& cond) -> bool {
                if (subscribed.count(type))
                    return true;
                if (mine != generation.load())
                    return false;
                if (Subscribe(sessionId, type, version, cond)) {
                    subscribed.insert(type);
                    return true;
                }
                return false;
            };

            bool okFollow = false;
            if (config.followEffects)
                okFollow = ensure("channel.follow", "2", {{"broadcaster_user_id", id}, {"moderator_user_id", id}});

            bool okSubs = false;
            if (config.subEffects) {
                bool s1 = ensure("channel.subscribe", "1", {{"broadcaster_user_id", id}});
                bool s2 = ensure("channel.subscription.message", "1", {{"broadcaster_user_id", id}});
                bool s3 = ensure("channel.subscription.gift", "1", {{"broadcaster_user_id", id}});
                okSubs = s1 && s2 && s3;
            }

            bool okRaid = false;
            if (config.raidEffects)
                okRaid = ensure("channel.raid", "1", {{"to_broadcaster_user_id", id}});

            bool okRedemptions = ensure("channel.channel_points_custom_reward_redemption.add", "1", {{"broadcaster_user_id", id}});

            if (mine != generation.load())
                return;
            std::lock_guard guard(lock);
            liveFollows = okFollow;
            liveSubs = okSubs;
            liveRaids = okRaid;
            liveRedemptions = okRedemptions;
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

        void Run(uint64_t mine) {
            int wait = 1;
            std::string nextUrl = "wss://eventsub.wss.twitch.tv/ws";
            while (mine == generation.load()) {
                Wire::Socket socket;
                if (!socket.Open(nextUrl, {})) {
                    nextUrl = "wss://eventsub.wss.twitch.tv/ws";
                    if (!SleepStep(mine, wait * 1000))
                        return;
                    wait = std::min(wait * 2, 30);
                    continue;
                }
                wait = 1;
                nextUrl = "wss://eventsub.wss.twitch.tv/ws";
                std::string sessionId;
                std::set<std::string> subscribed;
                Clock::time_point nextRetry = Clock::now() + std::chrono::seconds(60);

                while (mine == generation.load()) {
                    std::string text;
                    if (!socket.Recv(text))
                        break;
                    if (text.empty()) {
                        if (!sessionId.empty() && (syncRequested.exchange(false) || Clock::now() >= nextRetry)) {
                            Reconcile(mine, sessionId, subscribed);
                            nextRetry = Clock::now() + std::chrono::seconds(60);
                        }
                        std::this_thread::sleep_for(std::chrono::milliseconds(50));
                        continue;
                    }
                    rapidjson::Document d;
                    d.Parse(text.c_str());
                    if (d.HasParseError() || !d.IsObject())
                        continue;
                    std::string kind = d.HasMember("metadata") ? Word(d["metadata"], "message_type") : "";
                    if (kind == "session_welcome") {
                        sessionId.clear();
                        subscribed.clear();
                        if (d.HasMember("payload") && d["payload"].HasMember("session"))
                            sessionId = Word(d["payload"]["session"], "id");
                        syncRequested.store(false);
                        Reconcile(mine, sessionId, subscribed);
                        nextRetry = Clock::now() + std::chrono::seconds(60);
                    } else if (kind == "notification") {
                        Notice(d);
                    } else if (kind == "session_reconnect") {
                        if (d.HasMember("payload") && d["payload"].HasMember("session")) {
                            auto url = Word(d["payload"]["session"], "reconnect_url");
                            if (url.starts_with("wss://"))
                                nextUrl = url;
                        }
                        break;
                    } else if (kind == "revocation") {
                        if (d.HasMember("payload") && d["payload"].HasMember("subscription")) {
                            auto revoked = Word(d["payload"]["subscription"], "type");
                            subscribed.erase(revoked);
                            syncRequested.store(true);
                        }
                    }
                }
                socket.Close();
                if (mine == generation.load())
                    ResetLive();
                if (!SleepStep(mine, 2000))
                    return;
            }
        }
    }

    void Start(std::string token, std::string id) {
        uint64_t mine = ++generation;
        {
            std::lock_guard guard(lock);
            access = std::move(token);
            userId = std::move(id);
            liveFollows = liveSubs = liveRaids = liveRedemptions = false;
        }
        syncRequested.store(true);
        std::thread([mine]() { Guard("EventSub", [&]() { Run(mine); }); }).detach();
    }

    void Stop() {
        ++generation;
        std::lock_guard guard(lock);
        liveFollows = liveSubs = liveRaids = liveRedemptions = false;
        access.clear();
        userId.clear();
    }

    void Sync() {
        syncRequested.store(true);
    }

    bool Live() {
        std::lock_guard guard(lock);
        return liveFollows || liveSubs || liveRaids || liveRedemptions;
    }

    bool LiveFollows() {
        std::lock_guard guard(lock);
        return liveFollows;
    }

    bool LiveSubs() {
        std::lock_guard guard(lock);
        return liveSubs;
    }

    bool LiveRaids() {
        std::lock_guard guard(lock);
        return liveRaids;
    }

    bool LiveRedemptions() {
        std::lock_guard guard(lock);
        return liveRedemptions;
    }
}
