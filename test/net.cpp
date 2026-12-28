// Runs the mod's network code for the headset's processor against the real servers, without a login.
#include "Net.hpp"
#include <cstdio>
#include <cstdlib>
#include <netdb.h>
#include <string>
#include "libcurl/shared/curl.h"

// Names can't be looked up outside Android, so the build looks them up first: ADDRESSES="name=1.2.3.4 ..."
extern "C" int __real_getaddrinfo(char const*, char const*, addrinfo const*, addrinfo**);
extern "C" int __wrap_getaddrinfo(char const* name, char const* port, addrinfo const* hints, addrinfo** found) {
    std::string all = std::string(" ") + getenv("ADDRESSES") + " ", key = std::string(" ") + name + "=";
    auto at = all.find(key);
    if (at == std::string::npos)
        return EAI_NONAME;
    at += key.size();
    return __real_getaddrinfo(all.substr(at, all.find(' ', at) - at).c_str(), port, hints, found);
}

// Android wants this much alignment from a static program
alignas(64) thread_local volatile char room[64];

int main() {
    room[0] = 1;
    auto about = curl_version_info(CURLVERSION_NOW);
    printf("%s, %s\n", about->version, about->ssl_version ? about->ssl_version : "no TLS");
    int bad = 0;
    auto check = [&](char const* method, char const* url, int want, char const* body = "") {
        auto reply = Surgeon::Net::Send(method, url, {}, body);
        printf("%s %s %s: %d, expected %d\n", reply.status == want ? "ok " : "BAD", method, url, reply.status, want);
        bad += reply.status != want;
    };
    check("GET", "https://phoenixblaze0.duckdns.org/token?state=quest-build-check", 404);
    check("GET", "https://api.twitch.tv/helix/users", 401);
    check("PATCH", "https://api.twitch.tv/helix/channel_points/custom_rewards?broadcaster_id=1&id=1", 401, "{\"is_enabled\":false}");
    check("GET", "https://wrong.host.badssl.com/", 0); // a server that isn't who it says it is
    check("GET", "https://self-signed.badssl.com/", 0);
    return bad;
}
