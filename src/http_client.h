#pragma once

#include <functional>
#include <string>
#include <thread>
#include <atomic>

namespace app {

// Streaming HTTP client for OpenAI-compatible chat completions (SSE).
// Each instance owns a worker thread; the caller polls isRunning()/cancel().
class StreamClient {
public:
    struct Config {
        std::string base_url;
        std::string api_key;
        std::string model;
        std::string prompt;
        int max_tokens = 2048;
        double temperature = 0.7;
    };

    using ChunkCallback = std::function<void(const std::string& delta)>;
    using DoneCallback  = std::function<void(bool ok, const std::string& error)>;

    StreamClient() = default;
    ~StreamClient();

    StreamClient(const StreamClient&) = delete;
    StreamClient& operator=(const StreamClient&) = delete;

    void start(const Config& cfg, ChunkCallback on_chunk, DoneCallback on_done);
    void cancel();
    bool isRunning() const { return running_.load(); }

private:
    std::thread worker_;
    std::atomic<bool> running_{false};
    std::atomic<bool> cancel_flag_{false};
};

} // namespace app
