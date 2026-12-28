#include "Wire.hpp"

#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

#include "Net.hpp"
#include "main.hpp"

#include "libcurl/shared/curl.h"
#include "libcurl/shared/websockets.h"

namespace Surgeon::Wire {
    namespace {
        constexpr size_t MaxMessageBytes = 1024 * 1024;
    }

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
        rxBuffer.clear();
        return true;
    }

    bool Socket::Send(std::string const& text) {
        if (!curl)
            return false;
        auto* easy = (CURL*) curl;
        curl_socket_t sock = CURL_SOCKET_BAD;
        curl_easy_getinfo(easy, CURLINFO_ACTIVESOCKET, &sock);
        size_t offset = 0;
        int retries = 0;
        while (offset < text.size() || (text.empty() && retries == 0)) {
            size_t sent = 0;
            unsigned int flags = offset == 0 ? (CURLWS_TEXT | CURLWS_OFFSET) : CURLWS_OFFSET;
            curl_off_t fragSize = offset == 0 ? (curl_off_t) text.size() : 0;
            auto result = curl_ws_send(easy, text.data() + offset, text.size() - offset, &sent, fragSize, flags);
            if (result == CURLE_OK) {
                offset += sent;
                retries = 0;
                if (text.empty())
                    break;
                if (sent == 0 && offset < text.size()) {
                    if (++retries > 20)
                        return false;
                    if (sock != CURL_SOCKET_BAD) {
                        pollfd pfd{sock, POLLOUT, 0};
                        poll(&pfd, 1, 100);
                    }
                }
                continue;
            }
            if (result == CURLE_AGAIN) {
                if (++retries > 20)
                    return false;
                if (sock != CURL_SOCKET_BAD) {
                    pollfd pfd{sock, POLLOUT, 0};
                    if (poll(&pfd, 1, 100) < 0)
                        return false;
                } else {
                    usleep(50000);
                }
                continue;
            }
            return false;
        }
        return true;
    }

    bool Socket::Recv(std::string& text) {
        text.clear();
        if (!curl)
            return false;
        auto* easy = (CURL*) curl;
        char part[4096];
        for (int i = 0; i < 64; i++) {
            size_t got = 0;
            curl_ws_frame const* frame = nullptr;
            auto result = curl_ws_recv(easy, part, sizeof part, &got, &frame);
            if (result == CURLE_AGAIN)
                return true; // keep any partial fragment buffered in rxBuffer
            if (result != CURLE_OK || !frame)
                return false;
            if (frame->flags & CURLWS_CLOSE)
                return false;
            if (frame->flags & CURLWS_PING) {
                size_t pongSent = 0;
                curl_ws_send(easy, part, got, &pongSent, 0, CURLWS_PONG);
                continue;
            }
            if (frame->flags & CURLWS_PONG)
                continue;
            if (frame->flags & (CURLWS_TEXT | CURLWS_BINARY | CURLWS_CONT)) {
                if (rxBuffer.size() + got > MaxMessageBytes) {
                    rxBuffer.clear();
                    return false;
                }
                rxBuffer.append(part, got);
            }
            if (frame->bytesleft == 0 && !(frame->flags & CURLWS_CONT)) {
                text.swap(rxBuffer);
                rxBuffer.clear();
                return true; // return one complete message at a time
            }
        }
        return true;
    }

    void Socket::Close() {
        rxBuffer.clear();
        if (!curl)
            return;
        curl_easy_cleanup((CURL*) curl);
        curl = nullptr;
    }
}
