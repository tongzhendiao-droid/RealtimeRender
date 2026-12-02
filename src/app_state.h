#pragma once

#include "http_client.h"
#include <json.hpp>

#include <chrono>
#include <memory>
#include <mutex>
#include <string>
#include <vector>

namespace app {

struct ModelConfig {
    std::string name;
    std::string base_url;
    std::string api_key;
    std::string model;
    bool enabled = true;

    nlohmann::json toJson() const;
    static ModelConfig fromJson(const nlohmann::json& j);
};

struct ModelSlot {
    ModelConfig config;
    std::unique_ptr<StreamClient> client;

    mutable std::mutex mutex;
    std::string output;
    std::string status = "Idle";
    bool running = false;
    double first_token_ms = 0.0;
    double total_ms = 0.0;
    int char_count = 0;

    void appendDelta(const std::string& delta);
    std::string snapshot() const;
};

class AppState {
public:
    AppState();
    ~AppState();

    std::vector<std::unique_ptr<ModelSlot>> slots;
    std::string prompt;

    void launchAll();
    void cancelAll();
    bool anyRunning() const;

    void loadConfig();
    void saveConfig() const;

private:
    static constexpr const char* kConfigPath = "prompt_arena_config.json";
};

} // namespace app
