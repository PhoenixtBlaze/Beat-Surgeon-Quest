// ranked <bl|ss|as> <hash> <mode> <difficulty 0-4>: prints what the mod's ranked check says about a real map
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>
#include "Config.hpp"
#include "Ranked.hpp"
#include "main.hpp"
namespace Surgeon {
    Config config;
    Config::Config() {}
    namespace Account { void Say(std::string) {} }
    static std::mutex lock;
    static std::vector<std::function<void()>> queue;
    void Later(std::function<void()> run) { std::lock_guard g(lock); queue.push_back(run); }
}
int main(int, char** a) {
    using namespace Surgeon;
    std::string site = a[1];
    config.protectRanked = true;
    config.beatLeader = site == "bl"; config.scoreSaber = site == "ss"; config.accSaber = site == "as";
    Ranked::Check(a[2], a[3], std::atoi(a[4]));
    bool answered = false;
    for (int i = 0; i < 200 && !answered; i++) {
        std::this_thread::sleep_for(std::chrono::milliseconds(100));
        std::lock_guard g(lock);
        for (auto& run : queue) run();
        answered = !queue.empty();
    }
    puts(!answered ? "no answer" : Ranked::Blocks() ? "ranked" : "not ranked");
    fflush(stdout);
    std::_Exit(0);
}
