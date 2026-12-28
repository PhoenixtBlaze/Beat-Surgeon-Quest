// Runs the mod's network code for the headset's processor against the real servers, without a login.
#include "Net.hpp"
#include <cstdio>
#include <cstdlib>
#include <arpa/inet.h>
#include <netdb.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <string>
#include "libcurl/shared/curl.h"

// Names can't be looked up outside Android, so the build looks them up first: ADDRESSES="name=1.2.3.4 ..."
extern "C" int __wrap_getaddrinfo(char const* name, char const* port, addrinfo const* hints, addrinfo** found) {
    std::string all = std::string(" ") + getenv("ADDRESSES") + " ", key = std::string(" ") + name + "=";
    auto at = all.find(key);
    printf("looking up %s %s, family %d\n", name, port ? port : "", hints ? hints->ai_family : -1);
    if (at == std::string::npos || (hints && hints->ai_family == AF_INET6))
        return EAI_NONAME;
    at += key.size();
    struct Both { addrinfo info; sockaddr_in address; };
    auto both = (Both*) calloc(1, sizeof(Both)); // bionic frees it in one go too
    both->address.sin_family = AF_INET;
    both->address.sin_port = htons(port ? atoi(port) : 0);
    inet_pton(AF_INET, all.substr(at, all.find(' ', at) - at).c_str(), &both->address.sin_addr);
    both->info.ai_family = AF_INET;
    both->info.ai_socktype = SOCK_STREAM;
    both->info.ai_protocol = IPPROTO_TCP;
    both->info.ai_addrlen = sizeof(sockaddr_in);
    both->info.ai_addr = (sockaddr*) &both->address;
    *found = &both->info;
    return 0;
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
