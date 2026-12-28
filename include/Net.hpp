#pragma once

#include <string>
#include <vector>

// Web requests for the Twitch login. Only the login's own thread uses this.
namespace Surgeon::Net {
    struct Reply {
        int status = 0; // 0 when the server could not be reached
        std::string body;
        bool Good() const { return status >= 200 && status < 300; }
    };
    Reply Send(char const* method, std::string const& url, std::vector<std::string> const& headers, std::string const& body = "");
    std::string Escape(std::string const& text);
}
