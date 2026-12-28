// Runs the mod's network code for the headset's processor against the real servers, without a login.
#include "Net.hpp"
#include <cstdio>
#include "libcurl/shared/curl.h"

// Android wants this much alignment from a static program
alignas(64) thread_local volatile char room[64];

int main() {
    room[0] = 1;
    auto about = curl_version_info(CURLVERSION_NOW);
    printf("%s, %s\n", about->version, about->ssl_version ? about->ssl_version : "no TLS");
    auto curl = curl_easy_init();
    curl_blob blob{(void*) "x", 1, CURL_BLOB_COPY};
    printf("certificates from memory: %d\n", (int) curl_easy_setopt(curl, CURLOPT_CAINFO_BLOB, &blob));
    curl_easy_setopt(curl, CURLOPT_VERBOSE, 1L);
    curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 0L);
    curl_easy_setopt(curl, CURLOPT_URL, "https://api.twitch.tv/helix/users");
    printf("without checking: %d\n", (int) curl_easy_perform(curl));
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
