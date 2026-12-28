#include "Net.hpp"

#include <cctype>
#include <filesystem>
#include <fstream>
#include <iterator>

#include "libcurl/shared/curl.h"
#include "libcurl/shared/easy.h"
#include "main.hpp"

namespace Surgeon::Net {
    namespace {
        // The headset's own list of trusted certificates, so a login is only ever sent to the real servers.
        // curl can't use that folder directly because Android names the files differently.
        std::string const& Certificates() {
            static std::string all = []() {
                std::string text;
                for (auto folder : {"/apex/com.android.conscrypt/cacerts", "/system/etc/security/cacerts"}) {
                    std::error_code error;
                    for (std::filesystem::directory_iterator at(folder, error), end; !error && at != end; at.increment(error)) {
                        std::ifstream in(at->path());
                        std::string one((std::istreambuf_iterator<char>(in)), {});
                        auto from = one.find("-----BEGIN CERTIFICATE-----"), to = one.find("-----END CERTIFICATE-----");
                        if (from != std::string::npos && to != std::string::npos && to > from)
                            text += one.substr(from, to + 25 - from) + "\n";
                    }
                    if (!text.empty())
                        break;
                }
                if (text.empty())
                    logger.error("Found no trusted certificates on this headset");
                return text;
            }();
            return all;
        }

        size_t Take(char* data, size_t size, size_t count, void* to) {
            auto body = static_cast<std::string*>(to);
            if (body->size() + size * count > 4 * 1024 * 1024)
                return 0;
            body->append(data, size * count);
            return size * count;
        }
    }

    void Start() { curl_global_init(CURL_GLOBAL_ALL); }

    void Trust(void* curl) {
        auto& trusted = Certificates();
        curl_blob blob{(void*) trusted.data(), trusted.size(), CURL_BLOB_NOCOPY};
        curl_easy_setopt((CURL*) curl, CURLOPT_CAINFO_BLOB, &blob);
        curl_easy_setopt((CURL*) curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt((CURL*) curl, CURLOPT_SSL_VERIFYHOST, 2L);
    }

    Reply Send(char const* method, std::string const& url, std::vector<std::string> const& headers, std::string const& body) {
        Reply reply;
        auto curl = curl_easy_init();
        if (!curl)
            return reply;
        curl_slist* list = nullptr;
        for (auto& header : headers)
            list = curl_slist_append(list, header.c_str());
        if (!body.empty()) {
            list = curl_slist_append(list, "Content-Type: application/json");
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, (long) body.size());
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, body.c_str());
        }
        auto& trusted = Certificates();
        curl_blob blob{(void*) trusted.data(), trusted.size(), CURL_BLOB_NOCOPY};
        curl_easy_setopt(curl, CURLOPT_CAINFO_BLOB, &blob);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYPEER, 1L);
        curl_easy_setopt(curl, CURLOPT_SSL_VERIFYHOST, 2L);
        curl_easy_setopt(curl, CURLOPT_CUSTOMREQUEST, method);
        curl_easy_setopt(curl, CURLOPT_HTTPHEADER, list);
        curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
        curl_easy_setopt(curl, CURLOPT_USERAGENT, "BeatSurgeonQuest/" VERSION);
        curl_easy_setopt(curl, CURLOPT_TIMEOUT, 15L);
        curl_easy_setopt(curl, CURLOPT_NOSIGNAL, 1L);
        curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, Take);
        curl_easy_setopt(curl, CURLOPT_WRITEDATA, &reply.body);
        auto result = curl_easy_perform(curl);
        if (result == CURLE_OK) {
            long status = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &status);
            reply.status = (int) status;
        } else {
            // without what follows the ?, that can hold the login code
            logger.warn("{} {}: curl error {}", method, url.substr(0, url.find('?')), (int) result);
        }
        curl_slist_free_all(list);
        curl_easy_cleanup(curl);
        return reply;
    }

    std::string Escape(std::string const& text) {
        static char const* hex = "0123456789ABCDEF";
        std::string out;
        for (unsigned char c : text)
            if (std::isalnum(c) || c == '-' || c == '_' || c == '.' || c == '~')
                out += (char) c;
            else
                (out += '%') += {hex[c >> 4], hex[c & 15]};
        return out;
    }
}
