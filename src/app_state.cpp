#include "app_state.h"

#include <fstream>
#include <utility>

namespace app {

using json = nlohmann::json;

json ModelConfig::toJson() const {
    return {
        {"name", name}, {"base_url", base_url}, {"api_key", api_key},
        {"model", model}, {"enabled", enabled}
    };
}

ModelConfig ModelConfig::fromJson(const json& j) {
    ModelConfig c;
    c.name = j.value("name", "");
    c.base_url = j.value("base_url", "https://api.openai.com/v1");
    c.api_key = j.value("api_key", "");
    c.model = j.value("model", "");
    c.enabled = j.value("enabled", true);
    return c;
}

void ModelSlot::appendDelta(const std::string& delta) {
    std::lock_guard<std::mutex> lock(mutex);
    if (first_token_ms <= 0.0 && running) {
        first_token_ms = 0.0; // set by caller timing in launch callback
    }
    output += delta;
    char_count += static_cast<int>(delta.size());
}

std::string ModelSlot::snapshot() const {
    std::lock_guard<std::mutex> lock(mutex);
    return output;
}

AppState::AppState() {
    loadConfig();
}

AppState::~AppState() {
    cancelAll();
    saveConfig();
}

void AppState::launchAll() {
    cancelAll();
    for (auto& slot : slots) {
        if (!slot || !slot->config.enabled) continue;
        if (slot->config.api_key.empty() || slot->config.model.empty()) continue;

        {
            std::lock_guard<std::mutex> lock(slot->mutex);
            slot->output.clear();
            slot->status = "Connecting...";
            slot->running = true;
            slot->first_token_ms = 0.0;
            slot->total_ms = 0.0;
            slot->char_count = 0;
        }

        auto start = std::chrono::steady_clock::now();
        auto first_token = std::make_shared<bool>(true);

        slot->client = std::make_unique<StreamClient>();
        StreamClient::Config cfg;
        cfg.base_url = slot->config.base_url;
        cfg.api_key = slot->config.api_key;
        cfg.model = slot->config.model;
        cfg.prompt = prompt;

        ModelSlot* slot_ptr = slot.get();
        slot->client->start(cfg,
            [slot_ptr, start, first_token](const std::string& delta) {
                std::lock_guard<std::mutex> lock(slot_ptr->mutex);
                if (*first_token) {
                    *first_token = false;
                    slot_ptr->first_token_ms = std::chrono::duration<double, std::milli>(
                        std::chrono::steady_clock::now() - start).count();
                }
                slot_ptr->output += delta;
                slot_ptr->char_count += static_cast<int>(delta.size());
            },
            [slot_ptr, start](bool ok, const std::string& error) {
                std::lock_guard<std::mutex> lock(slot_ptr->mutex);
                slot_ptr->running = false;
                slot_ptr->total_ms = std::chrono::duration<double, std::milli>(
                    std::chrono::steady_clock::now() - start).count();
                if (!error.empty() && !ok) {
                    slot_ptr->status = "Error: " + error;
                } else {
                    slot_ptr->status = "Done";
                }
            });
    }
}

void AppState::cancelAll() {
    for (auto& slot : slots) {
        if (slot && slot->client) {
            slot->client->cancel();
        }
    }
}

bool AppState::anyRunning() const {
    for (const auto& slot : slots) {
        if (slot) {
            std::lock_guard<std::mutex> lock(slot->mutex);
            if (slot->running) return true;
        }
    }
    return false;
}

void AppState::loadConfig() {
    slots.clear();
    std::ifstream in(kConfigPath);
    json j;
    try {
        if (in.good()) {
            in >> j;
            if (j.contains("models") && j["models"].is_array()) {
                for (const auto& mj : j["models"]) {
                    auto slot = std::make_unique<ModelSlot>();
                    slot->config = ModelConfig::fromJson(mj);
                    slots.push_back(std::move(slot));
                }
            }
            prompt = j.value("prompt", "");
        }
    } catch (const std::exception&) {
        // Fall through to defaults.
    }

    if (slots.empty()) {
        struct Def { const char* name; const char* url; const char* model; };
        Def defaults[] = {
            {"DeepSeek", "https://api.deepseek.com/v1", "deepseek-chat"},
            {"Qwen", "https://dashscope.aliyuncs.com/compatible-mode/v1", "qwen-plus"},
            {"OpenAI", "https://api.openai.com/v1", "gpt-4o-mini"},
        };
        for (const auto& d : defaults) {
            auto slot = std::make_unique<ModelSlot>();
            slot->config.name = d.name;
            slot->config.base_url = d.url;
            slot->config.model = d.model;
            slots.push_back(std::move(slot));
        }
    }
    if (prompt.empty()) {
        prompt = "请用一句话介绍你自己。";
    }
}

void AppState::saveConfig() const {
    json j;
    j["models"] = json::array();
    for (const auto& slot : slots) {
        if (slot) j["models"].push_back(slot->config.toJson());
    }
    j["prompt"] = prompt;
    std::ofstream out(kConfigPath);
    if (out.good()) out << j.dump(2);
}

} // namespace app
