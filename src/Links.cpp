// YouTube and Patreon logins go through the same Beat Surgeon server as on PC.

#include "Links.hpp"

#include <chrono>
#include <mutex>
#include <random>
#include <algorithm>
#include <deque>
#include <set>
#include <string>
#include <thread>

#include "Chat.hpp"
#include "Net.hpp"
#include "Store.hpp"
#include "Supporter.hpp"
#include "main.hpp"

#include "UnityEngine/Application.hpp"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/document.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/stringbuffer.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/writer.h"

namespace Surgeon::Links {
    namespace {
        using Clock = std::chrono::steady_clock;
        constexpr char const* Server = "https://phoenixblaze0.duckdns.org";

        std::mutex lock;
        std::recursive_mutex data;
        std::string youtubeStatus = "YouTube is not connected", patreonStatus = "Patreon is not connected";
        bool patreonSupporter = false;
        int64_t patreonUntil = 0;

        std::string ytAccess, ytRefresh, ptAccess, ptRefresh, ptUser;
        int64_t ytExpires = 0, ptExpires = 0;
        std::string ytState, ptState;
        int ytTries = 0, ptTries = 0;
        std::string liveChat, pageToken;
        bool skipBacklog = true;
        std::set<std::string> seen;
        std::deque<std::string> seenOrder;
        Clock::time_point nextChat{}, nextPass{};

        int64_t Seconds() { return (int64_t) std::time(nullptr); }

        void Wipe(std::string& text) {
            volatile char* bytes = text.empty() ? nullptr : text.data();
            for (size_t i = 0; bytes && i < text.size(); i++)
                bytes[i] = 0;
            text.clear();
        }

        std::string Word(rapidjson::Value const& from, char const* key) {
            if (!from.IsObject())
                return "";
            auto it = from.FindMember(key);
            return it != from.MemberEnd() && it->value.IsString() ? it->value.GetString() : "";
        }

        void Save() {
            std::lock_guard dataGuard(data);
            rapidjson::StringBuffer buffer;
            rapidjson::Writer<rapidjson::StringBuffer> w(buffer);
            w.StartObject();
            w.Key("ytAccess"); w.String(ytAccess.c_str());
            w.Key("ytRefresh"); w.String(ytRefresh.c_str());
            w.Key("ytExpires"); w.Int64(ytExpires);
            w.Key("ptAccess"); w.String(ptAccess.c_str());
            w.Key("ptRefresh"); w.String(ptRefresh.c_str());
            w.Key("ptExpires"); w.Int64(ptExpires);
            w.Key("ptUser"); w.String(ptUser.c_str());
            w.EndObject();
            std::string text = buffer.GetString();
            if (!Store::SaveNamed("links", text))
                logger.warn("Could not keep the YouTube or Patreon login");
            Wipe(text);
        }

        void Load() {
            std::lock_guard dataGuard(data);
            auto text = Store::LoadNamed("links");
            rapidjson::Document d;
            d.Parse(text.c_str());
            if (!d.HasParseError() && d.IsObject()) {
                ytAccess = Word(d, "ytAccess");
                ytRefresh = Word(d, "ytRefresh");
                ytExpires = d.HasMember("ytExpires") && d["ytExpires"].IsInt64() ? d["ytExpires"].GetInt64() : 0;
                ptAccess = Word(d, "ptAccess");
                ptRefresh = Word(d, "ptRefresh");
                ptExpires = d.HasMember("ptExpires") && d["ptExpires"].IsInt64() ? d["ptExpires"].GetInt64() : 0;
                ptUser = Word(d, "ptUser");
            }
            Wipe(text);
        }

        bool Take(std::string const& body, std::string& access, std::string& refresh, int64_t& expires) {
            rapidjson::Document d;
            d.Parse(body.c_str());
            if (d.HasParseError() || Word(d, "access_token").empty())
                return false;
            auto next = Word(d, "refresh_token");
            if (refresh.empty() && next.empty())
                return false;
            access = Word(d, "access_token");
            if (!next.empty())
                refresh = next;
            int64_t life = d.HasMember("expires_in") && d["expires_in"].IsNumber() ? (int64_t) d["expires_in"].GetDouble() : 3600;
            expires = Seconds() + life;
            Save();
            return true;
        }

        bool Fresh(std::string const& path, std::string& access, std::string& refresh, int64_t& expires) {
            std::lock_guard dataGuard(data);
            if (refresh.empty())
                return false;
            if (!access.empty() && expires - Seconds() > 300)
                return true;
            rapidjson::StringBuffer buffer;
            rapidjson::Writer<rapidjson::StringBuffer> w(buffer);
            w.StartObject();
            w.Key("refresh_token"); w.String(refresh.c_str());
            w.EndObject();
            auto reply = Net::Send("POST", Server + path, {}, buffer.GetString());
            return reply.Good() && Take(reply.body, access, refresh, expires);
        }

        void PollLogin(std::string& state, int& tries, char const* path, std::string& access, std::string& refresh, int64_t& expires, std::string& status, char const* name) {
            std::string asked;
            {
                std::lock_guard guard(lock);
                asked = state;
            }
            if (asked.empty())
                return;
            auto reply = Net::Send("GET", std::string(Server) + path + "?state=" + Net::Escape(asked), {});
            bool in = reply.Good() && Take(reply.body, access, refresh, expires);
            std::lock_guard guard(lock);
            if (state != asked)
                return; // a new sign-in was started meanwhile
            if (in) {
                state.clear();
                status = std::string(name) + " is connected";
                Later(RefreshMenus);
            } else if (reply.status != 0 && reply.status != 404 && reply.status != 400) {
                state.clear();
                status = std::string(name) + " sign-in failed. Try again";
                Later(RefreshMenus);
            } else if (++tries >= 150) {
                state.clear();
                status = std::string(name) + " sign-in took too long. Try again";
                Later(RefreshMenus);
            }
        }

        void Remember(std::string const& id) {
            if (id.empty() || !seen.insert(id).second)
                return;
            seenOrder.push_back(id);
            while (seenOrder.size() > 400) {
                seen.erase(seenOrder.front());
                seenOrder.pop_front();
            }
        }

        void YouTubeChat() {
            if (!Fresh("/youtube/refresh", ytAccess, ytRefresh, ytExpires))
                return;
            if (liveChat.empty()) {
                auto reply = Net::Send("GET", "https://www.googleapis.com/youtube/v3/liveBroadcasts?part=snippet&mine=true&broadcastStatus=active&maxResults=5", {"Authorization: Bearer " + ytAccess});
                rapidjson::Document d;
                d.Parse(reply.body.c_str());
                if (!reply.Good() || d.HasParseError() || !d.HasMember("items") || !d["items"].IsArray())
                    return;
                for (auto& item : d["items"].GetArray()) {
                    if (!item.HasMember("snippet"))
                        continue;
                    auto id = Word(item["snippet"], "liveChatId");
                    if (!id.empty()) {
                        liveChat = id;
                        skipBacklog = true;
                        pageToken.clear();
                        break;
                    }
                }
                if (liveChat.empty())
                    return;
            }
            std::string url = "https://www.googleapis.com/youtube/v3/liveChat/messages?part=snippet,authorDetails&maxResults=200&liveChatId=" + Net::Escape(liveChat);
            if (!pageToken.empty())
                url += "&pageToken=" + Net::Escape(pageToken);
            auto reply = Net::Send("GET", url, {"Authorization: Bearer " + ytAccess});
            rapidjson::Document d;
            d.Parse(reply.body.c_str());
            if (!reply.Good() || d.HasParseError())
                return;
            pageToken = Word(d, "nextPageToken");
            int wait = d.HasMember("pollingIntervalMillis") && d["pollingIntervalMillis"].IsInt() ? d["pollingIntervalMillis"].GetInt() : 2000;
            nextChat = Clock::now() + std::chrono::milliseconds(std::max(wait, 1000));
            if (skipBacklog) {
                skipBacklog = false;
                return;
            }
            if (!d.HasMember("items") || !d["items"].IsArray())
                return;
            for (auto& item : d["items"].GetArray()) {
                auto id = Word(item, "id");
                if (!id.empty() && seen.count(id))
                    continue;
                Remember(id);
                if (!item.HasMember("snippet") || !item.HasMember("authorDetails"))
                    continue;
                auto text = Word(item["snippet"], "displayMessage");
                if (text.empty() || text.find('!') == std::string::npos)
                    continue;
                Twitch::Message message;
                message.text = text;
                message.user = Word(item["authorDetails"], "displayName");
                message.id = Word(item["authorDetails"], "channelId");
                auto flag = [&](char const* key) {
                    auto& author = item["authorDetails"];
                    return author.HasMember(key) && author[key].IsBool() && author[key].GetBool();
                };
                message.broadcaster = flag("isChatOwner");
                message.mod = flag("isChatModerator") || message.broadcaster;
                message.sub = flag("isChatSponsor");
                Later([message]() { Chat::Handle(message); });
            }
        }

        void PatreonPass() {
            if (!Fresh("/patreon/refresh", ptAccess, ptRefresh, ptExpires))
                return;
            if (ptUser.empty()) {
                auto reply = Net::Send("GET", "https://www.patreon.com/api/oauth2/v2/identity?fields[user]=full_name", {"Authorization: Bearer " + ptAccess});
                rapidjson::Document d;
                d.Parse(reply.body.c_str());
                if (reply.Good() && !d.HasParseError() && d.HasMember("data"))
                    ptUser = Word(d["data"], "id");
                if (ptUser.empty())
                    return;
                Save();
            }
            auto reply = Net::Send("GET", std::string(Server) + "/patreon/entitlements", {"Authorization: Bearer " + ptAccess});
            Supporter::Pass pass;
            if (reply.Good()) {
                rapidjson::Document d;
                d.Parse(reply.body.c_str());
                if (!d.HasParseError())
                    pass = Supporter::Read(Word(d, "entitlementToken"), ptUser);
            }
            bool good = pass.tier >= 1 && pass.until > Seconds();
            {
                std::lock_guard guard(lock);
                patreonSupporter = good;
                patreonUntil = good ? pass.until : 0;
                patreonStatus = good ? "Patreon is connected, Beat Surgeon supporter" : "Patreon is connected";
            }
            nextPass = Clock::now() + std::chrono::seconds(good ? 600 : 300);
            Later(RefreshMenus);
        }

        void Run() {
            Load();
            {
            std::lock_guard guard(lock);
            if (!ytRefresh.empty())
                youtubeStatus = "YouTube is connected";
            if (!ptRefresh.empty())
                patreonStatus = "Patreon is connected";
            }
            while (true) {
                PollLogin(ytState, ytTries, "/youtube/token", ytAccess, ytRefresh, ytExpires, youtubeStatus, "YouTube");
                PollLogin(ptState, ptTries, "/patreon/token", ptAccess, ptRefresh, ptExpires, patreonStatus, "Patreon");
                if (!ytRefresh.empty() && Clock::now() >= nextChat)
                    YouTubeChat();
                if (!ptRefresh.empty() && Clock::now() >= nextPass)
                    PatreonPass();
                std::this_thread::sleep_for(std::chrono::seconds(!ytState.empty() || !ptState.empty() ? 2 : 3));
            }
        }

        std::string NewState() {
            std::random_device random;
            std::string state;
            for (int i = 0; i < 32; i++)
                state += "0123456789abcdef"[random() & 15];
            return state;
        }
    }

    void Start() { std::thread(Run).detach(); }

    void SignInYouTube() {
        auto state = NewState();
        {
            std::lock_guard guard(lock);
            ytState = state;
            ytTries = 0;
            youtubeStatus = "Finish the YouTube sign-in in the browser, then come back";
        }
        UnityEngine::Application::OpenURL(std::string(Server) + "/youtube/login?state=" + state);
    }

    void SignOutYouTube() {
        std::lock_guard dataGuard(data);
        Wipe(ytAccess);
        Wipe(ytRefresh);
        ytExpires = 0;
        liveChat.clear();
        Save();
        if (ytRefresh.empty() && ptRefresh.empty())
            Store::ClearNamed("links");
        std::lock_guard guard(lock);
        youtubeStatus = "YouTube is not connected";
    }

    void SignInPatreon() {
        auto state = NewState();
        {
            std::lock_guard guard(lock);
            ptState = state;
            ptTries = 0;
            patreonStatus = "Finish the Patreon sign-in in the browser, then come back";
        }
        UnityEngine::Application::OpenURL(std::string(Server) + "/patreon/login?state=" + state);
    }

    void SignOutPatreon() {
        std::lock_guard dataGuard(data);
        Wipe(ptAccess);
        Wipe(ptRefresh);
        ptUser.clear();
        ptExpires = 0;
        {
            std::lock_guard guard(lock);
            patreonSupporter = false;
            patreonUntil = 0;
            patreonStatus = "Patreon is not connected";
        }
        Save();
        if (ytRefresh.empty() && ptRefresh.empty())
            Store::ClearNamed("links");
    }

    std::string YouTubeStatus() {
        std::lock_guard guard(lock);
        return youtubeStatus;
    }

    std::string PatreonStatus() {
        std::lock_guard guard(lock);
        return patreonStatus;
    }

    bool PatreonSupporter() {
        std::lock_guard guard(lock);
        return patreonSupporter && patreonUntil > Seconds();
    }
}
