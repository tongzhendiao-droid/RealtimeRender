#include "http_client.h"

#include <curl/curl.h>
#include <json.hpp>

#include <chrono>
#include <cstring>
#include <sstream>

namespace app {

using json = nlohmann::json;

namespace {

struct WriteCtx {
    StreamClient::ChunkCallback* callback;
    std::string buffer;
    bool cancelled;
    std::atomic<bool>* cancel_flag;
};

size_t writeCallback(char* ptr, size_t size, size_t nmemb, void* userdata) {
    auto* ctx = static_cast<WriteCtx*>(userdata);
    size_t n = size * nmemb;
    if (ctx->cancel_flag->load()) return 0;
    ctx->buffer.append(ptr, n);

    // SSE events are separated by a blank line; process complete lines.
    size_t pos;
    while ((pos = ctx->buffer.find('\n')) != std::string::npos) {
        std::string line = ctx->buffer.substr(0, pos);
        ctx->buffer.erase(0, pos + 1);
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (line.empty()) continue;
        if (line.rfind("data:", 0) != 0) continue;
        std::string data = line.substr(5);
        if (!data.empty() && data[0] == ' ') data.erase(0, 1);
        if (data == "[DONE]") continue;

        try {
            auto j = json::parse(data);
            if (j.contains("choices") && !j["choices"].empty()) {
                auto& ch = j["choices"][0];
                std::string delta;
                if (ch.contains("delta") && ch["delta"].is_object()) {
                    auto& d = ch["delta"];
                    if (d.contains("content") && d["content"].is_string()) {
                        delta = d["content"].get<std::string>();
                    }
                }
                if (!delta.empty() && ctx->callback) {
                    (*ctx->callback)(delta);
                }
            }
        } catch (const std::exception&) {
            // Ignore malformed SSE fragments.
        }
    }
    return n;
}

} // namespace

StreamClient::~StreamClient() {
    cancel();
    if (worker_.joinable()) worker_.join();
}

void StreamClient::start(const Config& cfg, ChunkCallback on_chunk, DoneCallback on_done) {
    cancel();
    if (worker_.joinable()) worker_.join();
    cancel_flag_.store(false);
    running_.store(true);

    worker_ = std::thread([this, cfg, on_chunk, on_done]() mutable {
        CURL* curl = curl_easy_init();
        std::string error;
        bool ok = false;

        do {
            if (!curl) { error = "curl_easy_init failed"; break; }

            json body;
            body["model"] = cfg.model;
            body["messages"] = json::array({
                {{"role", "user"}, {"content", cfg.prompt}}
            });
            body["stream"] = true;
            body["max_tokens"] = cfg.max_tokens;
            body["temperature"] = cfg.temperature;
            std::string payload = body.dump();

            std::string url = cfg.base_url;
            if (!url.empty() && url.back() == '/') url.pop_back();
            url += "/chat/completions";

            curl_slist* headers = nullptr;
            headers = curl_slist_append(headers, "Content-Type: application/json");
            std::string auth = "Authorization: Bearer " + cfg.api_key;
            headers = curl_slist_append(headers, auth.c_str());
            headers = curl_slist_append(headers, "Accept: text/event-stream");

            WriteCtx ctx{&on_chunk, "", false, &cancel_flag_};

            curl_easy_setopt(curl, CURLOPT_URL, url.c_str());
            curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);
            curl_easy_setopt(curl, CURLOPT_POST, 1L);
            curl_easy_setopt(curl, CURLOPT_POSTFIELDS, payload.c_str());
            curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, static_cast<long>(payload.size()));
            curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, writeCallback);
            curl_easy_setopt(curl, CURLOPT_WRITEDATA, &ctx);
            curl_easy_setopt(curl, CURLOPT_TIMEOUT, 120L);
            curl_easy_setopt(curl, CURLOPT_CONNECTTIMEOUT, 10L);
            curl_easy_setopt(curl, CURLOPT_USERAGENT, "PromptArena/0.1");
#ifdef _WIN32
            curl_easy_setopt(curl, CURLOPT_SSL_NO_REVOKE, 1L);
#endif

            CURLcode res = curl_easy_perform(curl);
            long http_code = 0;
            curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &http_code);

            if (cancel_flag_.load()) {
                error.clear();
            } else if (res != CURLE_OK) {
                error = std::string("curl: ") + curl_easy_strerror(res);
            } else if (http_code < 200 || http_code >= 300) {
                error = "HTTP " + std::to_string(http_code);
            } else {
                ok = true;
            }

            curl_slist_free_all(headers);
        } while (false);

        if (curl) curl_easy_cleanup(curl);
        running_.store(false);
        if (on_done) on_done(ok, error);
    });
}

void StreamClient::cancel() {
    cancel_flag_.store(true);
}

} // namespace app
