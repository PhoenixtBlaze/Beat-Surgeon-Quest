#include "Ranked.hpp"

#include <algorithm>
#include <functional>
#include <map>
#include <memory>

#include "Config.hpp"
#include "main.hpp"

#include "beatsaber-hook/shared/rapidjson/include/rapidjson/document.h"
#include "web-utils/shared/WebUtils.hpp"

namespace Surgeon::Ranked {
    namespace {
        using Json = rapidjson::Value;
        constexpr char const* Difficulties[] = {"Easy", "Normal", "Hard", "Expert", "ExpertPlus"};

        std::map<std::string, bool> known; // map and site -> ranked
        int turn = 0, waiting = 0;
        bool ranked = false;

        Json const* Find(Json const& o, char const* key) {
            if (!o.IsObject())
                return nullptr;
            auto it = o.FindMember(key);
            return it == o.MemberEnd() ? nullptr : &it->value;
        }
        std::string Text(Json const& o, char const* key) {
            auto v = Find(o, key);
            std::string text = v && v->IsString() ? v->GetString() : "";
            // sites write ExpertPlus, EXPERT_PLUS and Expert+ for the same thing
            std::string clean;
            for (unsigned char c : text)
                if (c == '+')
                    clean += "plus";
                else if (std::isalnum(c))
                    clean += (char) std::tolower(c);
            return clean;
        }
        std::string Lower(std::string text) {
            std::transform(text.begin(), text.end(), text.begin(), [](unsigned char c) { return std::tolower(c); });
            return text;
        }

        void Ask(std::string const& key, std::string const& url, std::function<bool(Json const&)> read) {
            if (auto it = known.find(key); it != known.end()) {
                ranked |= it->second;
                return;
            }
            waiting++;
            WebUtils::URLOptions options(url, std::string("BeatSurgeonQuest/" VERSION " (+https://github.com/iamgage/Beat-Surgeon-Quest-)"), 10);
            options.noEscape = true;
            WebUtils::GetAsync<WebUtils::StringResponse>(options, [mine = turn, key, read](WebUtils::StringResponse response) {
                bool answered = false, yes = false;
                Guard("Reading a ranked check", [&]() {
                    int code = response.get_HttpCode();
                    answered = code == 404; // that site doesn't know the map
                    if (!response.IsSuccessful() || !response.responseData)
                        return;
                    rapidjson::Document d;
                    d.Parse(response.responseData->c_str());
                    if (d.HasParseError())
                        return;
                    yes = read(d);
                    answered = true;
                });
                Later([mine, key, answered, yes]() {
                    if (answered)
                        known[key] = yes;
                    if (mine != turn)
                        return; // another map by now
                    waiting--;
                    ranked |= yes;
                    if (waiting == 0)
                        logger.info("This map is {}", ranked ? "ranked, so commands are blocked" : "not ranked");
                });
            });
        }
    }

    bool Blocks() { return config.protectRanked && (config.beatLeader || config.scoreSaber || config.accSaber) && (ranked || waiting > 0); }

    void Check(std::string hash, std::string mode, int difficulty) {
        turn++;
        waiting = 0;
        ranked = false;
        if (!config.protectRanked || hash.empty() || difficulty < 0 || difficulty > 4)
            return;
        hash = Lower(hash);
        auto wantedMode = Lower(mode), wantedDifficulty = Lower(Difficulties[difficulty]);
        auto key = hash + wantedMode + wantedDifficulty;

        if (config.beatLeader)
            Ask(key + "bl", "https://api.beatleader.xyz/leaderboards/hash/" + hash, [=](Json const& o) {
                auto boards = Find(o, "leaderboards");
                if (boards && boards->IsArray())
                    for (auto const& board : boards->GetArray()) {
                        auto d = Find(board, "difficulty");
                        if (!d || Text(*d, "difficultyName") != wantedDifficulty || Text(*d, "modeName") != wantedMode)
                            continue;
                        auto status = Find(*d, "status");
                        return status && status->IsInt() && status->GetInt() == 3;
                    }
                return false;
            });
        if (config.scoreSaber)
            Ask(key + "ss", "https://scoresaber.com/api/leaderboard/by-hash/" + hash + "/info?difficulty=" + std::to_string(difficulty * 2 + 1) + "&gameMode=Solo" + mode, [](Json const& o) {
                auto is = Find(o, "ranked");
                return is && is->IsBool() && is->GetBool();
            });
        if (config.accSaber)
            Ask(key + "as", "https://api.accsaberreloaded.com/v1/maps/hash/" + hash, [=](Json const& o) {
                auto list = Find(o, "difficulties");
                if (list && list->IsArray())
                    for (auto const& d : list->GetArray()) {
                        auto itsMode = Text(d, "characteristic");
                        if (Text(d, "difficulty") == wantedDifficulty && (itsMode == wantedMode || itsMode == "solo" + wantedMode))
                            return Text(d, "status") == "ranked";
                    }
                return false;
            });
    }
}
