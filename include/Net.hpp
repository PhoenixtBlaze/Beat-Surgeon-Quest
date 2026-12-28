#pragma once

#include <string>
#include <vector>

// Web requests. They wait for the answer, so never call Send from the game's main thread.
namespace Surgeon::Net {
    // Once, before anything else here
    void Start();
    struct Reply {
        int status = 0; // 0 when the server could not be reached
        std::string body;
        bool Good() const { return status >= 200 && status < 300; }
    };
    Reply Send(char const* method, std::string const& url, std::vector<std::string> const& headers, std::string const& body = "");
    std::string Escape(std::string const& text);
    // Same headset certificates as Send. curl is a CURL*.
    void Trust(void* curl);
}
