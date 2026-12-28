#include "Wire.hpp"

#include <fcntl.h>
#include <unistd.h>

#include "Net.hpp"
#include "main.hpp"

#include "libcurl/shared/curl.h"
#include "libcurl/shared/websockets.h"

namespace Surgeon::Wire {
    bool Socket::Open(std::string const& url, std::vector<std::string> const& headers) {
        Close();
        auto* easy = curl_easy_init();
        if (!easy)
            return false;
        curl_slist* list = nullptr;
        for (auto& header : headers)
            list = curl_slist_append(list, header.c_str());
        curl_easy_setopt(easy, CURLOPT_URL, url.c_str());
        curl_easy_setopt(easy, CURLOPT_HTTPHEADER, list);
        curl_easy_setopt(easy, CURLOPT_CONNECT_ONLY, 2L);
        Net::Trust(easy);
        curl_easy_setopt(easy, CURLOPT_USERAGENT, "BeatSurgeonQuest/" VERSION);
        curl_easy_setopt(easy, CURLOPT_CONNECTTIMEOUT, 15L);
        curl_easy_setopt(easy, CURLOPT_TIMEOUT, 20L);
        curl_easy_setopt(easy, CURLOPT_NOSIGNAL, 1L);
        auto result = curl_easy_perform(easy);
        curl_slist_free_all(list);
        if (result != CURLE_OK) {
            logger.warn("WebSocket {}: curl error {}", url.substr(0, url.find('?')), (int) result);
            curl_easy_cleanup(easy);
            return false;
        }
        curl_socket_t socket = CURL_SOCKET_BAD;
        if (curl_easy_getinfo(easy, CURLINFO_ACTIVESOCKET, &socket) == CURLE_OK && socket != CURL_SOCKET_BAD) {
            int flags = fcntl(socket, F_GETFL, 0);
            if (flags >= 0)
                fcntl(socket, F_SETFL, flags | O_NONBLOCK);
        }
        curl_easy_setopt(easy, CURLOPT_TIMEOUT, 0L);
        curl = easy;
        return true;
    }

    bool Socket::Send(std::string const& text) {
        if (!curl)
            return false;
        size_t sent = 0;
        auto result = curl_ws_send((CURL*) curl, text.data(), text.size(), &sent, 0, CURLWS_TEXT);
        return result == CURLE_OK && sent == text.size();
    }

    bool Socket::Recv(std::string& text) {
        text.clear();
        if (!curl)
            return false;
        char part[4096];
        for (int i = 0; i < 16; i++) {
            size_t got = 0;
            curl_ws_frame const* frame = nullptr;
            auto result = curl_ws_recv((CURL*) curl, part, sizeof part, &got, &frame);
            if (result == CURLE_AGAIN)
                return true;
            if (result != CURLE_OK || !frame)
                return false;
            if (frame->flags & CURLWS_CLOSE)
                return false;
            if (frame->flags & (CURLWS_TEXT | CURLWS_BINARY | CURLWS_CONT))
                text.append(part, got);
            if (frame->bytesleft == 0 && !(frame->flags & CURLWS_CONT))
                return true;
        }
        return true;
    }

    void Socket::Close() {
        if (!curl)
            return;
        curl_easy_cleanup((CURL*) curl);
        curl = nullptr;
    }
}
