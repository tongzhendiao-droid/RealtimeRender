"""Local mock OpenAI-compatible streaming server for end-to-end testing."""
import json
import time
from http.server import BaseHTTPRequestHandler, HTTPServer

MODEL_REPLY = {
    "deepseek-chat": "我是 DeepSeek，由深度求索开发的 AI 助手，擅长代码与推理。",
    "qwen-plus": "我是通义千问，由阿里开发的大模型，可以帮你写作和分析。",
    "gpt-4o-mini": "我是 ChatGPT，由 OpenAI 开发，可以回答各种问题。",
}


class Handler(BaseHTTPRequestHandler):
    def do_POST(self):
        length = int(self.headers.get("Content-Length", 0))
        body = json.loads(self.rfile.read(length))
        model = body.get("model", "unknown")

        self.send_response(200)
        self.send_header("Content-Type", "text/event-stream")
        self.send_header("Cache-Control", "no-cache")
        self.end_headers()

        reply = MODEL_REPLY.get(model, f"我是 {model} 的模拟回复。")
        chunks = list(reply)
        for i, ch in enumerate(chunks):
            data = {
                "choices": [{
                    "delta": {"content": ch},
                    "index": 0,
                    "finish_reason": None,
                }]
            }
            self.wfile.write(f"data: {json.dumps(data, ensure_ascii=False)}\n\n".encode())
            self.wfile.flush()
            time.sleep(0.05)

        self.wfile.write(b"data: [DONE]\n\n")
        self.wfile.flush()

    def log_message(self, fmt, *args):
        pass


if __name__ == "__main__":
    print("Mock server on http://127.0.0.1:8766/v1", flush=True)
    HTTPServer(("127.0.0.1", 8766), Handler).serve_forever()
