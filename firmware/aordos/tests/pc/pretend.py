"""A made-up Claude server, to test the Claude app without a key and without paying. Only for tests.
   py -3 firmware/aordos/tests/pc/pretend.py        then: aordos.ps1 do "online; claude pretend on; open claude; ..."
It checks every request as the real server would, and answers as a stream. What it answers depends on a word in the question."""
import hashlib, http.server, json, sys, time
PORT = 8765
NEXT = [0]; BUSY = [0]
APP = open(__file__.replace("pretend.py", "pretend_app.luau"), encoding="utf-8").read()
def sign(req, upto):  # the signature of a thinking block stands for everything that came before it
    return hashlib.sha256(json.dumps([req["system"], req["tools"], req["messages"][:upto]], sort_keys=True).encode()).hexdigest()
def check(req):
    if req.get("model") != "claude-opus-5-6": return "model"
    for bad in ("temperature", "top_p", "top_k", "thinking"):
        if bad in req: return bad + " is not allowed"
    if req.get("fallbacks") != "default" or not req.get("stream"): return "fallbacks or stream"
    names = [t["name"] for t in req["tools"]]
    for t in req["tools"]:
        if "input_schema" in t and (t["input_schema"]["type"] != "object" or not isinstance(t["input_schema"]["properties"], dict) or not isinstance(t["input_schema"]["required"], list)): return "schema of " + t["name"]
    role, open_calls = "user", []
    for i, m in enumerate(req["messages"]):
        if m["role"] != role: return f"messages.{i}: the roles must take turns"
        if not m["content"]: return f"messages.{i}: empty"
        if role == "user":
            got = [b["tool_use_id"] for b in m["content"] if b["type"] == "tool_result"]
            if got != open_calls: return f"messages.{i}: tool_result for {got}, but the calls were {open_calls}"
            if open_calls and len(got) != len(m["content"]): return f"messages.{i}: only tool_result blocks may answer"
        else:
            open_calls = []
            for b in m["content"]:
                if b["type"] == "thinking" and b["signature"] != sign(req, i): return f"messages.{i}: Invalid `signature` in `thinking` block. The block is bound to a different conversation."
                if b["type"] == "tool_use":
                    if b["name"] not in names or not isinstance(b["input"], dict): return f"messages.{i}: tool_use"
                    open_calls.append(b["id"])
                if b["type"] == "web_search_tool_result" and any(r["encrypted_content"] != "secret+/=" for r in b["content"]): return "encrypted_content was changed"
                if b["type"] == "text" and not b["text"]: return "empty text"
        role = "assistant" if role == "user" else "user"
    if req["messages"][-1]["role"] != "user": return "the last message must be from the user"
class Server(http.server.BaseHTTPRequestHandler):
    protocol_version = "HTTP/1.1"
    def log_message(self, *a): pass
    def do_POST(self):
        raw = self.rfile.read(int(self.headers["content-length"])); req = json.loads(raw)
        last = req["messages"][-1]["content"]; results = [b for b in last if b["type"] == "tool_result"]
        asked = next(b["text"] for m in reversed(req["messages"]) if m["role"] == "user" for b in reversed(m["content"]) if b["type"] == "text").lower()
        problem = check(req) or ("key" if not self.headers.get("x-api-key") else None) or ("version" if self.headers.get("anthropic-version") != "2026-10-21" else None)
        print(f"{len(raw)} bytes, {len(req['messages'])} messages, {asked[-40:]!r}, results {[(r['content'][:60], r.get('is_error')) for r in results]} -> {problem or 'good'}", flush=True)
        if problem: return self.plain(400, "invalid_request_error", problem)
        if "busy" in asked and BUSY[0] < 2: BUSY[0] += 1; return self.plain(529, "overloaded_error", "Overloaded")
        if "wrong key" in asked: return self.plain(401, "authentication_error", "invalid x-api-key")
        self.send_response(200); self.send_header("content-type", "text/event-stream"); self.send_header("transfer-encoding", "chunked"); self.send_header("connection", "close"); self.end_headers()
        self.out = 0; self.index = -1
        self.event("message_start", message={"id": "msg_1", "type": "message", "role": "assistant", "model": req["model"], "content": [], "stop_reason": None, "usage": {"input_tokens": 400, "cache_creation_input_tokens": 1000, "cache_read_input_tokens": 2000, "output_tokens": 1}})
        self.event("ping")
        self.block({"type": "thinking", "thinking": "", "signature": ""}, [{"type": "signature_delta", "signature": sign(req, len(req["messages"]))}], 0.3)
        stop = self.answer(asked, results)
        if stop:
            self.event("message_delta", delta={"stop_reason": stop, "stop_sequence": None}, usage={"output_tokens": 300, "server_tool_use": {"web_search_requests": 1 if "look up" in asked else 0}})
            self.event("message_stop"); self.wfile.write(b"0\r\n\r\n")
        self.close_connection = True
    def answer(self, asked, results):
        if "refuse" in asked: self.say("I will"); return "refusal"
        if "break" in asked: self.say("This will break off in the mid"); return None
        if results:
            if "app" in asked and len(results[0]["content"]) > 3000: self.call("write_app", {"id": "pretend-dice", "source": APP}); return "tool_use"
            self.say("Done. " + results[0]["content"][:100]); return "end_turn"
        if "broken json" in asked: self.call("save_note", None, '{"text": "half'); return "tool_use"
        if "missing" in asked: self.call("save_note", {}); return "tool_use"
        if "two things" in asked: self.call("save_note", {"text": "Shopping\n[ ] Milk\n[ ] Bread"}); self.call("timers", {"action": "set", "seconds": 600, "text": "Tea is ready"}); return "tool_use"
        if "read my" in asked: self.call("list_notes", {}); return "tool_use"
        if "note" in asked: self.call("save_note", {"text": "Idea\nA handheld that \"talks\" \\ with Claude.\n\tÇok güzel! è ö ß €"}); return "tool_use"
        if "timer" in asked: self.call("timers", {"action": "set", "seconds": 5, "text": "Tea is ready"}); return "tool_use"
        if "open" in asked: self.call("open_app", {"id": "pong"}); return "tool_use"
        if "app" in asked: self.call("read_guide", {"topic": "apps"}); return "tool_use"
        if "look up" in asked:
            self.block({"type": "server_tool_use", "id": "srvtoolu_1", "name": "web_search", "input": {}}, [{"type": "input_json_delta", "partial_json": '{"query": "aqu'}, {"type": "input_json_delta", "partial_json": 'atic birds"}'}], 0.5)
            self.block({"type": "web_search_tool_result", "tool_use_id": "srvtoolu_1", "content": [{"type": "web_search_result", "url": "https://example.com", "title": "Ducks", "encrypted_content": "secret+/=", "page_age": None}] * 3}, [])
            self.say("I looked it up: "); cite = {"type": "citations_delta", "citation": {"type": "web_search_result_location", "url": "https://example.com", "title": "Ducks", "encrypted_index": "x", "cited_text": "Ducks can swim"}}
            self.block({"type": "text", "text": "", "citations": []}, [{"type": "text_delta", "text": "ducks can swim"}, cite]); self.say(", and "); self.block({"type": "text", "text": "", "citations": []}, [{"type": "text_delta", "text": "they can fly"}, cite]); self.say(".")
            return "end_turn"
        if "long" in asked: self.say("\n\n".join(f"Paragraph {i}: the quick brown fox jumps over the lazy dog, and then it does so once more because it was fun." for i in range(1, 9))); return "end_turn"
        self.say("Hello! I am only the made-up Claude for tests, but the way here was real.\n- It came in pieces.\n- Each one was checked."); return "end_turn"
    def say(self, text): self.block({"type": "text", "text": ""}, [{"type": "text_delta", "text": text[i:i + 9]} for i in range(0, len(text), 9)], 0.01)
    def call(self, name, value, raw=None):
        raw = raw or json.dumps(value); NEXT[0] += 1
        self.block({"type": "tool_use", "id": f"toolu_{NEXT[0]}", "name": name, "input": {}}, [{"type": "input_json_delta", "partial_json": raw[i:i + 60]} for i in range(0, len(raw), 60)], 0.01)
    def block(self, start, deltas, pause=0.0):
        self.index += 1; self.event("content_block_start", index=self.index, content_block=start)
        for d in deltas: time.sleep(pause); self.event("content_block_delta", index=self.index, delta=d)
        self.event("content_block_stop", index=self.index)
    def event(self, kind, **data):
        s = f"event: {kind}\ndata: {json.dumps({'type': kind, **data})}\n\n".encode(); self.wfile.write(b"%x\r\n" % len(s) + s + b"\r\n"); self.wfile.flush()
    def plain(self, status, kind, message):
        s = json.dumps({"type": "error", "error": {"type": kind, "message": message}}).encode()
        self.send_response(status); self.send_header("content-length", str(len(s))); self.end_headers(); self.wfile.write(s); self.close_connection = True
class Quick(http.server.ThreadingHTTPServer): daemon_threads = True
print("listening", flush=True); Quick(("127.0.0.1", PORT), Server).serve_forever()
