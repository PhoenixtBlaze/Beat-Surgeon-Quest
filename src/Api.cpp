// Local Integration API. Bound to 127.0.0.1 only. The token is never logged.

#include "Api.hpp"

#include <arpa/inet.h>
#include <fcntl.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <unistd.h>

#include <algorithm>
#include <cstdint>
#include <cstring>
#include <cerrno>
#include <chrono>
#include <deque>
#include <map>
#include <mutex>
#include <random>
#include <string>
#include <thread>
#include <vector>

#include "Account.hpp"
#include "Chat.hpp"
#include "Config.hpp"
#include "Effects.hpp"
#include "Events.hpp"
#include "Ranked.hpp"
#include "Store.hpp"
#include "main.hpp"

#include "beatsaber-hook/shared/rapidjson/include/rapidjson/document.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/stringbuffer.h"
#include "beatsaber-hook/shared/rapidjson/include/rapidjson/writer.h"

namespace Surgeon::Api {
    namespace {
        constexpr char const* Protocol = "beatsurgeon.integration";
        std::mutex lock;
        std::string token, status = "Integration API is off";
        int listenFd = -1, boundPort = 0;
        bool running = false;
        struct Client { int fd; std::string pending; bool ready; };
        std::vector<Client> clients;
        std::deque<std::string> inbound;
        std::map<std::string, int64_t> seen;

        // Small SHA-1 for the WebSocket accept value.
        void Sha1(std::string const& text, unsigned char out[20]) {
            uint32_t h[5] = {0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0};
            std::string data = text;
            uint64_t bits = data.size() * 8;
            data.push_back((char) 0x80);
            while (data.size() % 64 != 56)
                data.push_back(0);
            for (int i = 7; i >= 0; i--)
                data.push_back((char) ((bits >> (i * 8)) & 0xff));
            for (size_t at = 0; at < data.size(); at += 64) {
                uint32_t w[80];
                for (int i = 0; i < 16; i++)
                    w[i] = ((unsigned char) data[at + i * 4] << 24) | ((unsigned char) data[at + i * 4 + 1] << 16) | ((unsigned char) data[at + i * 4 + 2] << 8) | (unsigned char) data[at + i * 4 + 3];
                for (int i = 16; i < 80; i++) {
                    uint32_t v = w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16];
                    w[i] = (v << 1) | (v >> 31);
                }
                uint32_t a = h[0], b = h[1], c = h[2], d = h[3], e = h[4];
                for (int i = 0; i < 80; i++) {
                    uint32_t f, k;
                    if (i < 20) { f = (b & c) | ((~b) & d); k = 0x5A827999; }
                    else if (i < 40) { f = b ^ c ^ d; k = 0x6ED9EBA1; }
                    else if (i < 60) { f = (b & c) | (b & d) | (c & d); k = 0x8F1BBCDC; }
                    else { f = b ^ c ^ d; k = 0xCA62C1D6; }
                    uint32_t next = ((a << 5) | (a >> 27)) + f + e + k + w[i];
                    e = d; d = c; c = (b << 30) | (b >> 2); b = a; a = next;
                }
                h[0] += a; h[1] += b; h[2] += c; h[3] += d; h[4] += e;
            }
            for (int i = 0; i < 5; i++) {
                out[i * 4] = (h[i] >> 24) & 0xff;
                out[i * 4 + 1] = (h[i] >> 16) & 0xff;
                out[i * 4 + 2] = (h[i] >> 8) & 0xff;
                out[i * 4 + 3] = h[i] & 0xff;
            }
        }

        std::string Base64(unsigned char const* data, size_t size) {
            static char const* abc = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
            std::string out;
            for (size_t i = 0; i < size; i += 3) {
                int n = data[i] << 16;
                if (i + 1 < size) n |= data[i + 1] << 8;
                if (i + 2 < size) n |= data[i + 2];
                out.push_back(abc[(n >> 18) & 63]);
                out.push_back(abc[(n >> 12) & 63]);
                out.push_back(i + 1 < size ? abc[(n >> 6) & 63] : '=');
                out.push_back(i + 2 < size ? abc[n & 63] : '=');
            }
            return out;
        }

        std::string Accept(std::string const& key) {
            unsigned char hash[20];
            Sha1(key + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11", hash);
            return Base64(hash, 20);
        }

        std::string Envelope(char const* type, std::string const& correlation, std::string const& payload) {
            return std::string("{\"protocol\":\"") + Protocol + "\",\"version\":1,\"type\":\"" + type + "\",\"id\":\"quest\",\"correlationId\":\"" + correlation + "\",\"payload\":" + payload + "}";
        }

        bool SendText(int fd, std::string const& text) {
            std::string frame;
            frame.push_back((char) 0x81);
            if (text.size() < 126) {
                frame.push_back((char) text.size());
            } else {
                frame.push_back(126);
                frame.push_back((char) ((text.size() >> 8) & 0xff));
                frame.push_back((char) (text.size() & 0xff));
            }
            frame += text;
            return send(fd, frame.data(), frame.size(), MSG_NOSIGNAL) == (ssize_t) frame.size();
        }

        std::string QueryToken(std::string const& target) {
            auto q = target.find('?');
            if (q == std::string::npos)
                return "";
            auto query = target.substr(q + 1);
            for (size_t at = 0; at < query.size();) {
                auto end = query.find('&', at);
                auto pair = query.substr(at, end == std::string::npos ? end : end - at);
                if (pair.rfind("token=", 0) == 0)
                    return pair.substr(6);
                if (end == std::string::npos)
                    break;
                at = end + 1;
            }
            return "";
        }

        bool Handshake(Client& client, std::string const& request) {
            auto lineEnd = request.find("\r\n");
            if (lineEnd == std::string::npos)
                return false;
            auto line = request.substr(0, lineEnd);
            auto first = line.find(' '), second = line.find(' ', first == std::string::npos ? first : first + 1);
            if (first == std::string::npos || second == std::string::npos)
                return false;
            auto target = line.substr(first + 1, second - first - 1);
            auto path = target.substr(0, target.find('?'));
            if (path != "/v1/integration")
                return false;
            std::string key;
            for (size_t at = lineEnd + 2; at < request.size();) {
                auto end = request.find("\r\n", at);
                auto header = request.substr(at, end - at);
                auto colon = header.find(':');
                if (colon != std::string::npos) {
                    auto name = header.substr(0, colon);
                    auto value = header.substr(colon + 1);
                    while (!value.empty() && value.front() == ' ')
                        value.erase(value.begin());
                    if (name == "Sec-WebSocket-Key")
                        key = value;
                }
                if (end == std::string::npos)
                    break;
                at = end + 2;
            }
            std::string expect;
            {
                std::lock_guard guard(lock);
                expect = token;
            }
            if (key.empty() || expect.empty() || QueryToken(target) != expect)
                return false;
            std::string reply = "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Accept: " + Accept(key) + "\r\n\r\n";
            return send(client.fd, reply.data(), reply.size(), MSG_NOSIGNAL) == (ssize_t) reply.size();
        }

        bool ReadFrame(Client& client, std::string& text) {
            text.clear();
            if (client.pending.size() < 2)
                return true;
            unsigned char b0 = client.pending[0], b1 = client.pending[1];
            size_t length = b1 & 0x7f, at = 2;
            if (length == 126) {
                if (client.pending.size() < 4)
                    return true;
                length = ((unsigned char) client.pending[2] << 8) | (unsigned char) client.pending[3];
                at = 4;
            } else if (length == 127) {
                return false;
            }
            bool masked = b1 & 0x80;
            size_t need = at + (masked ? 4 : 0) + length;
            if (length > 64 * 1024 || client.pending.size() < need)
                return client.pending.size() < need;
            unsigned char mask[4]{};
            if (masked) {
                memcpy(mask, client.pending.data() + at, 4);
                at += 4;
            }
            text.resize(length);
            for (size_t i = 0; i < length; i++)
                text[i] = client.pending[at + i] ^ (masked ? mask[i % 4] : 0);
            client.pending.erase(0, need);
            if ((b0 & 0x0f) == 8)
                return false;
            if ((b0 & 0x0f) != 1)
                text.clear();
            return true;
        }

        void CloseAll() {
            for (auto& client : clients)
                close(client.fd);
            clients.clear();
            if (listenFd >= 0)
                close(listenFd);
            listenFd = -1;
            running = false;
        }

        void Listen() {
            int port = std::clamp(config.integrationPort, 1024, 65535);
            int fd = socket(AF_INET, SOCK_STREAM, 0);
            if (fd < 0)
                return;
            int yes = 1;
            setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &yes, sizeof yes);
            sockaddr_in addr{};
            addr.sin_family = AF_INET;
            addr.sin_port = htons((uint16_t) port);
            addr.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
            if (bind(fd, (sockaddr*) &addr, sizeof addr) != 0 || listen(fd, 3) != 0) {
                close(fd);
                std::lock_guard guard(lock);
                status = "Integration API could not bind localhost";
                return;
            }
            fcntl(fd, F_SETFL, O_NONBLOCK);
            listenFd = fd;
            boundPort = port;
            running = true;
            std::lock_guard guard(lock);
            status = "Integration API on 127.0.0.1";
        }

        void Loop() {
            while (true) {
                bool want = config.integrationApi;
                if (!want) {
                    if (running)
                        CloseAll();
                    std::this_thread::sleep_for(std::chrono::milliseconds(200));
                    continue;
                }
                if (!running)
                    Listen();
                if (listenFd >= 0 && clients.size() < 3) {
                    int fd = accept(listenFd, nullptr, nullptr);
                    if (fd >= 0) {
                        fcntl(fd, F_SETFL, O_NONBLOCK);
                        clients.push_back({fd, "", false});
                    }
                }
                for (size_t i = 0; i < clients.size();) {
                    char part[2048];
                    ssize_t got = recv(clients[i].fd, part, sizeof part, 0);
                    if (got == 0 || (got < 0 && errno != EAGAIN && errno != EWOULDBLOCK)) {
                        close(clients[i].fd);
                        clients.erase(clients.begin() + (long) i);
                        continue;
                    }
                    if (got > 0)
                        clients[i].pending.append(part, (size_t) got);
                    if (!clients[i].ready) {
                        auto end = clients[i].pending.find("\r\n\r\n");
                        if (end != std::string::npos) {
                            if (!Handshake(clients[i], clients[i].pending.substr(0, end + 4))) {
                                close(clients[i].fd);
                                clients.erase(clients.begin() + (long) i);
                                continue;
                            }
                            clients[i].pending.erase(0, end + 4);
                            clients[i].ready = true;
                        }
                    } else {
                        std::string text;
                        if (!ReadFrame(clients[i], text)) {
                            close(clients[i].fd);
                            clients.erase(clients.begin() + (long) i);
                            continue;
                        }
                        if (!text.empty()) {
                            std::lock_guard guard(lock);
                            inbound.push_back(std::to_string(clients[i].fd) + "\n" + text);
                        }
                    }
                    i++;
                }
                std::this_thread::sleep_for(std::chrono::milliseconds(20));
            }
        }

        std::string Word(rapidjson::Value const& from, char const* key) {
            if (!from.IsObject())
                return "";
            auto it = from.FindMember(key);
            return it != from.MemberEnd() && it->value.IsString() ? it->value.GetString() : "";
        }
    }

    void Start() {
        auto saved = Store::LoadNamed("api");
        if (saved.size() < 16) {
            std::random_device random;
            saved.clear();
            for (int i = 0; i < 32; i++)
                saved += "0123456789abcdef"[random() & 15];
            Store::SaveNamed("api", saved);
        }
        {
            std::lock_guard guard(lock);
            token = saved;
        }
        std::thread(Loop).detach();
    }

    void Apply() {
        std::deque<std::string> batch;
        {
            std::lock_guard guard(lock);
            batch.swap(inbound);
        }
        for (auto& raw : batch) {
            auto split = raw.find('\n');
            if (split == std::string::npos)
                continue;
            int fd = std::atoi(raw.substr(0, split).c_str());
            rapidjson::Document d;
            d.Parse(raw.c_str() + split + 1);
            auto reply = [&](char const* type, std::string const& id, std::string const& payload) {
                for (auto& client : clients)
                    if (client.fd == fd)
                        SendText(fd, Envelope(type, id, payload));
            };
            if (d.HasParseError() || !d.IsObject() || Word(d, "protocol") != Protocol || !d.HasMember("version") || !d["version"].IsInt() || d["version"].GetInt() != 1) {
                reply("error", "", "{\"reason\":\"InvalidMessage\"}");
                continue;
            }
            std::string type = Word(d, "type"), id = Word(d, "id");
            auto& payload = d.HasMember("payload") && d["payload"].IsObject() ? d["payload"] : d;
            if (type == "handshake") {
                std::string body = "{\"serverVersion\":\"" VERSION "\",\"entitlements\":{\"hasVisualsAccess\":";
                body += Account::Supporter() ? "true" : "false";
                body += ",\"tier\":" + std::to_string(Account::Tier()) + ",\"provider\":\"" + (Account::Supporter() ? "twitch" : "None") + "\"},\"gameState\":{\"inMap\":";
                body += Effects::InMap() ? "true" : "false";
                body += ",\"rankedBlocked\":";
                body += Ranked::Blocks() ? "true" : "false";
                body += ",\"globalDisabled\":";
                body += Chat::Paused() ? "true" : "false";
                body += "},\"capabilities\":{\"standardCommands\":[],\"supporterCommands\":[]},\"connection\":{\"connectedClients\":" + std::to_string(clients.size()) + ",\"maxClients\":3}}";
                reply("handshake.ack", id, body);
            } else if (type == "ping") {
                reply("pong", id, "{}");
            } else if (type == "command.invoke") {
                std::string command = Word(payload, "command");
                Twitch::Message message;
                message.text = command;
                if (!command.empty() && command[0] != '!')
                    message.text = "!" + command;
                if (payload.HasMember("viewer") && payload["viewer"].IsObject()) {
                    auto& viewer = payload["viewer"];
                    message.user = Word(viewer, "name");
                    message.id = Word(viewer, "id");
                    if (viewer.HasMember("roles") && viewer["roles"].IsObject()) {
                        auto& roles = viewer["roles"];
                        auto flag = [&](char const* key) { return roles.HasMember(key) && roles[key].IsBool() && roles[key].GetBool(); };
                        message.mod = flag("moderator");
                        message.vip = flag("vip");
                        message.sub = flag("subscriber");
                        message.broadcaster = flag("broadcaster");
                    }
                }
                if (message.user.empty())
                    message.user = "Unknown";
                std::string why = Chat::Invoke(message, false);
                std::string result = std::string("{\"status\":\"") + (why.empty() ? "accepted" : "rejected") + "\",\"commandKey\":\"\",\"reason\":\"" + (why.empty() ? "None" : why) + "\",\"message\":\"" + (why.empty() ? "Command accepted." : why) + "\",\"refundRecommended\":" + (why.empty() ? "false" : "true") + "}";
                reply("command.result", id, result);
            } else if (type == "event.raise") {
                std::string name = Word(payload, "name");
                std::string user = "Someone";
                if (payload.HasMember("data") && payload["data"].IsObject() && payload["data"].HasMember("viewer"))
                    user = Word(payload["data"]["viewer"], "name");
                if (user.empty())
                    user = "Someone";
                bool ok = false;
                if (name == "follow.received") {
                    Events::Add(Events::Follow(user));
                    ok = true;
                } else if (name == "subscription.received") {
                    Events::Add(Events::Event{Events::Kind::Sub, user + "\nSubscribed!", 10});
                    ok = true;
                } else if (name == "cheer.received") {
                    int bits = 1;
                    if (payload.HasMember("data") && payload["data"].IsObject() && payload["data"].HasMember("bits") && payload["data"]["bits"].IsInt())
                        bits = payload["data"]["bits"].GetInt();
                    Events::Add(Events::Bits(bits));
                    ok = true;
                }
                reply("event.result", id, ok ? "{\"status\":\"accepted\"}" : "{\"status\":\"rejected\",\"reason\":\"InvalidMessage\"}");
            } else {
                reply("error", id, "{\"reason\":\"InvalidMessage\"}");
            }
        }
    }

    std::string Status() {
        std::lock_guard guard(lock);
        return config.integrationApi ? status : "Integration API is off";
    }
}
