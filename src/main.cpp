#include "app_state.h"

#include <imgui.h>
#include <imgui_stdlib.h>
#include <imgui_impl_glfw.h>
#include <imgui_impl_opengl3.h>
#include <GLFW/glfw3.h>

#include <cstdio>
#include <string>

namespace {

void glfwError(int code, const char* desc) {
    std::fprintf(stderr, "[GLFW] %d: %s\n", code, desc);
}

void loadFont(ImGuiIO& io) {
    io.Fonts->Clear();
    const char* candidates[] = {
        "assets/NotoSansCJKsc-Regular.otf",
        "/usr/share/fonts/opentype/noto/NotoSansCJK-Regular.ttc",
    };
    for (const char* path : candidates) {
        FILE* f = std::fopen(path, "rb");
        if (!f) continue;
        std::fclose(f);
        if (io.Fonts->AddFontFromFileTTF(path, 16.0f, nullptr,
                io.Fonts->GetGlyphRangesChineseSimplifiedCommon())) {
            io.Fonts->Build();
            return;
        }
    }
    io.Fonts->AddFontDefault();
    io.Fonts->Build();
}

void renderConfigPanel(app::AppState& state) {
    ImGui::BeginChild("Configs", ImVec2(310, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
    ImGui::TextUnformatted("模型配置");
    ImGui::Separator();

    for (size_t i = 0; i < state.slots.size(); ++i) {
        auto& slot = *state.slots[i];
        auto& c = slot.config;
        ImGui::PushID(static_cast<int>(i));

        ImGui::Checkbox("##enabled", &c.enabled);
        ImGui::SameLine();
        char title[128];
        std::snprintf(title, sizeof(title), "%s%s", c.name.empty() ? "Model" : c.name.c_str(),
                      slot.running ? "  (running)" : "");
        ImGui::TextUnformatted(title);

        ImGui::Indent(10);
        ImGui::SetNextItemWidth(-1);
        ImGui::InputText("##name", &c.name);
        ImGui::SetNextItemWidth(-1);
        ImGui::InputText("##url", &c.base_url);
        ImGui::SetNextItemWidth(-1);
        ImGui::InputText("##key", &c.api_key, ImGuiInputTextFlags_Password);
        ImGui::SetNextItemWidth(-1);
        ImGui::InputText("##model", &c.model);
        ImGui::Unindent(10);
        ImGui::Separator();
        ImGui::PopID();
    }

    ImGui::EndChild();
}

void renderResultPanel(app::ModelSlot& slot) {
    ImGui::TextUnformatted(slot.config.name.c_str());
    ImGui::SameLine();
    ImGui::TextDisabled("[%s]", slot.status.c_str());

    ImGui::Separator();
    ImGui::Text("首字: %.0f ms   总耗时: %.0f ms   字符: %d",
                slot.first_token_ms, slot.total_ms, slot.char_count);
    ImGui::Separator();

    std::string text;
    {
        std::lock_guard<std::mutex> lock(slot.mutex);
        text = slot.output;
    }
    ImGui::TextUnformatted(text.c_str());
    if (slot.running) ImGui::TextUnformatted("|");
}

} // namespace

int main(int, char**) {
    glfwSetErrorCallback(glfwError);
    if (!glfwInit()) {
        std::fprintf(stderr, "glfwInit failed\n");
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
    GLFWwindow* window = glfwCreateWindow(1400, 900, "Prompt Arena - Multi-Model Compare", nullptr, nullptr);
    if (!window) {
        std::fprintf(stderr, "glfwCreateWindow failed\n");
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
    glfwSwapInterval(1);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    loadFont(io);

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 130");

    app::AppState state;
    bool show_config = true;

    while (!glfwWindowShouldClose(window)) {
        glfwPollEvents();

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        ImGui::SetNextWindowPos(ImVec2(0, 0));
        ImVec2 display = io.DisplaySize;
        ImGui::SetNextWindowSize(display);
        ImGui::Begin("Main", nullptr,
            ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
            ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoCollapse);

        // Top toolbar
        ImGui::Checkbox("Config", &show_config);
        ImGui::SameLine();
        bool running = state.anyRunning();
        if (running) {
            if (ImGui::Button("Stop")) state.cancelAll();
        } else {
            if (ImGui::Button("Run All")) state.launchAll();
        }
        ImGui::TextUnformatted("Prompt:");
        ImGui::InputTextMultiline("##prompt", &state.prompt, ImVec2(-1, 70));

        ImGui::Separator();

        // Body
        if (show_config) {
            renderConfigPanel(state);
            ImGui::SameLine();
        }

        int active = 0;
        for (const auto& s : state.slots) active += (s && s->config.enabled) ? 1 : 0;
        if (active == 0) active = 1;

        float width = (ImGui::GetContentRegionAvail().x - (active - 1) * 8.0f) / active;
        size_t col = 0;
        for (size_t i = 0; i < state.slots.size(); ++i) {
            if (!state.slots[i] || !state.slots[i]->config.enabled) continue;
            if (col > 0) ImGui::SameLine();
            ImGui::SetNextItemWidth(width);
            ImGui::BeginChild(("Slot##" + std::to_string(i)).c_str(),
                              ImVec2(width, 0), true, ImGuiWindowFlags_HorizontalScrollbar);
            renderResultPanel(*state.slots[i]);
            ImGui::EndChild();
            ++col;
        }

        ImGui::End();

        ImGui::Render();
        int display_w, display_h;
        glfwGetFramebufferSize(window, &display_w, &display_h);
        glViewport(0, 0, display_w, display_h);
        glClearColor(0.08f, 0.08f, 0.10f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT);
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
    }

    state.cancelAll();
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
