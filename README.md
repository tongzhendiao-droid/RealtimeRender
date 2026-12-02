# Prompt Arena

基于 C++ / Dear ImGui 的多模型 Prompt 实时对比台。同一 Prompt 并发发给多个 OpenAI 兼容模型，并排流式显示输出，统计首字延迟、总耗时与字符数。

## 构建

依赖已全部 vendor 进项目（GLFW 3.3.9 / Dear ImGui 1.90.9 / libcurl 头文件 / nlohmann json），无需 sudo。系统需有 g++、cmake、libGL、libX11（本机已具备）。

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j4
```

## 运行

```bash
./build/prompt_arena
```

首次运行在 `prompt_arena_config.json` 写入三个默认模型（DeepSeek / Qwen / OpenAI）。在左侧面板填入各自的 API Key（输入框显示为 `****`，仅本地保存），顶部输入 Prompt，点 **Run All** 即可并排对比。

- 任意兼容 OpenAI `/chat/completions` 接口的服务都可直接添加：填入名称、Base URL（以 `/v1` 结尾）、API Key、模型名。
- **Config** 复选框可收起配置栏，扩大结果区。
- 运行中按钮变为 **Stop**，可随时取消。

## 端到端验证

项目自带 mock 服务器，可不开真实 Key 验证完整链路：

```bash
python3 tools/mock_server.py   # 监听 127.0.0.1:8766
```

把配置里模型的 Base URL 改为 `http://127.0.0.1:8766/v1`、Key 填任意值，重启程序点 Run All，即可看到三路流式输出与指标。

## 说明

- 每个模型在独立后台线程用 libcurl 发 SSE 请求，主线程只负责绘制，推理延迟不卡 UI。
- 配置与 Prompt 在退出时自动保存，下次启动恢复。
