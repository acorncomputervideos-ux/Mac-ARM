#!/usr/bin/env python3
"""Reads what apps/tincans/talk.h asks, and answers it.   test_talk.py PROGRAM"""
import json
import subprocess
import sys

PROG = sys.argv[1]
bad = 0


def check(ok, what):
    global bad
    if not ok:
        bad += 1
        print("  FAILED:", what)


def run(args, data):
    p = subprocess.run([PROG] + args, input=data, capture_output=True)
    return p.returncode, p.stdout


def ask(service, model, chat):
    code, out = run(["ask", str(service), model], b"".join(r.encode() + t.encode("mac_roman") + b"\1" for r, t in chat))
    if code:
        return code, None, None
    head, body = out.split(b"\r\n\r\n", 1)
    lines = head.decode("ascii").split("\r\n")
    h = {k.lower(): v for k, v in (ln.split(": ", 1) for ln in lines[1:])}
    check(int(h["content-length"]) == len(body), "the length")
    return lines[0], h, json.loads(body.decode("utf-8"))


CHAT = [("b", "hello?"), ("u", "Où est “le café”? \\ \"x\"\nnew"), ("-", "a note"), ("b", "Là-bas… π"), ("u", "a"), ("-", "failed"), ("u", "b")]
WANT = [{"role": "user", "content": CHAT[1][1]}, {"role": "assistant", "content": "Là-bas… π"}, {"role": "user", "content": "a\nb"}]
WHO = "You are \"Beep\" é\\."
for model in ("claude-opus-5-6", "claude-haiku-5-5"):
    line, h, j = ask(1, model, CHAT)
    check(line == "POST /v1/messages HTTP/1.1" and h["x-api-key"] == "sk-test" and h["anthropic-version"] == "2026-10-21", "Claude's headers")
    check(j["model"] == model and j["stream"] is True and j["system"] == WHO and j["messages"] == WANT and j["max_tokens"] > 0, "Claude's body: %s" % j)
    check(("fallbacks" in j) == ("haiku" not in model) == ("anthropic-beta" in h), "fallbacks for %s" % model)
line, h, j = ask(2, "llama3.2", CHAT)
check(line == "POST /api/chat HTTP/1.1" and "x-api-key" not in h, "one's own server's headers")
check(j["messages"] == [{"role": "system", "content": WHO}] + WANT and j["stream"] is True, "one's own server's body: %s" % j)
check(ask(1, "m", [("b", "only them")])[0] == 3, "nothing to ask")
check(ask(1, "m", [("u", "x"), ("b", "y")])[0] == 3, "nothing new to ask")
check(ask(1, "bad\r\nmodel", CHAT)[0] == 3, "a model's name that would break the request")
check(ask(1, "m", [("u", "é" * 200000)])[0] == 3, "too long")


def chunks(b, size):
    out = b""
    for i in range(0, len(b), size):
        out += b"%x\r\n" % len(b[i:i + size]) + b[i:i + size] + b"\r\n"
    return out + b"0\r\n\r\n"


def sse(*events):
    return b"".join(b"event: %s\r\ndata: %s\n\n" % (e["type"].encode(), json.dumps(e, ensure_ascii=k % 2 == 0).encode()) for k, e in enumerate(events))


def delta(t):
    return {"type": "content_block_delta", "index": 0, "delta": {"type": "text_delta", "text": t}}


def stop(why):
    return {"type": "message_delta", "delta": {"stop_reason": why, "stop_sequence": None}, "usage": {"output_tokens": 9}}


START = {"type": "message_start", "message": {"id": "m", "type": "message", "role": "assistant", "content": [], "text": "no"}}
THINK = {"type": "content_block_delta", "index": 0, "delta": {"type": "thinking_delta", "thinking": "hmm", "text": "no"}}
OK = b"HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nX-Long: " + b"y" * 20000 + b"\r\n"
whole = sse(START, {"type": "ping"}, THINK, delta("Héllo “you”"), delta(" 😀 → “x”\n"), {"type": "content_block_stop"}, stop("end_turn"), {"type": "message_stop"})
TEXT = "Héllo “you” :D -> “x”\n"
ev = [START, delta("part"), stop("refusal"), {"type": "message_stop"}]
own = b"".join(json.dumps({"model": "m", "message": {"role": "assistant", "content": t}, "done": False}).encode() + b"\n" for t in ("Hi", " é", " 1 < 2")) + b'{"done":true,"done_reason":"stop"}\n'
cases = [
    ("a whole answer", 1, OK + b"\r\n" + whole, "1 200", TEXT, ""),
    ("cut off", 1, OK + b"\r\n" + sse(START, delta("abc")), "2 200", "abc", "cut off"),
    ("declined", 1, OK + b"\r\n" + sse(*ev), "3 200", "part", "declined"),
    ("too long", 1, OK + b"\r\n" + sse(START, delta("abc"), stop("max_tokens"), {"type": "message_stop"}), "4 200", "abc", "too long"),
    ("overloaded midway", 1, OK + b"\r\n" + sse(START, delta("abc"), {"type": "error", "error": {"type": "overloaded_error", "message": "Overloaded"}}), "5 200", "abc", "busy"),
    ("a bad key", 1, b"HTTP/1.1 401 Unauthorized\r\n\r\n" + json.dumps({"type": "error", "error": {"type": "authentication_error", "message": "invalid x-api-key"}}).encode(), "5 401", "", "key was not accepted"),
    ("a bad request", 1, b"HTTP/1.1 400 Bad\r\nTransfer-Encoding: chunked\r\n\r\n" + chunks(b'{"type":"error","error":{"type":"invalid_request_error","message":"it is wrong"}}', 7), "5 400", "", "it is wrong"),
    ("busy", 1, b"HTTP/1.1 529 X\r\n\r\n", "5 529", "", "busy"),
    ("one's own", 2, b"HTTP/1.1 200 OK\r\n\r\n" + own, "1 200", "Hi é 1 < 2", ""),
    ("no such model", 2, b"HTTP/1.1 404 Not Found\r\n\r\n" + b'{"error":"model \\"x\\" not found"}', "5 404", "", "no model"),
    ("something else altogether", 2, b"SSH-2.0-OpenSSH_9.6\r\n", "5 0", "", "not a web server"),
    ("nothing", 2, b"", "2 0", "", "cut off"),
]
n = 0
for what, service, data, state, text, why in cases:
    forms = [data]
    if b"200 OK" in data:
        i = data.index(b"\r\n\r\n") + 4
        forms += [b"HTTP/1.1 100 Continue\r\n\r\n" + data[:i - 2] + b"transfer-encoding: Chunked\r\n\r\n" + chunks(data[i:], z) for z in (1, 13, 100000)]
    for form in forms:
        for step in (1, 9, 100000, 0):
            out = run(["hear", str(service), str(step)], form)[1].decode("mac_roman").split("|")
            n += 1
            check(out[0] == state and out[1] == text and why in out[2] and bool(why) == bool(out[2]), "%s: %s" % (what, out))
code, out = run([], b"")
print("  " + out.decode("mac_roman").strip())
check(code == 0, "nonsense")
print("talk: %s" % ("%d FAILED" % bad if bad else "requests and %d answers are as they should be" % n))
sys.exit(bool(bad))
