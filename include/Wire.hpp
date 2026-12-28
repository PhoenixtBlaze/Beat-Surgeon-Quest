#pragma once

#include <string>
#include <vector>

// One TLS WebSocket, using the same certificate checks as the other web requests.
namespace Surgeon::Wire {
    struct Socket {
        void* curl = nullptr;
        std::string rxBuffer;
        bool Open(std::string const& url, std::vector<std::string> const& headers);
        bool Send(std::string const& text);
        // True while the socket is open. text receives at most one complete message, or stays empty when nothing is ready yet.
        bool Recv(std::string& text);
        void Close();
    };
}
