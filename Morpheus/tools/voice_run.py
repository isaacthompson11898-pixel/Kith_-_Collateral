#!/usr/bin/env python3
"""Send morpheus_voice requests to a running llama.cpp server and write the replies for --check.

    llama-server -m models/Qwen3-1.7B-Q8_0.gguf -c 4096 --port 8080
    python3 tools/voice_run.py requests.jsonl results.tsv [--url http://127.0.0.1:8080] [--limit N]

Standard library only. The server applies the model's own chat template, so swapping the model file
changes nothing here. Output columns: key, seconds, prompt tokens, completion tokens, reply.
"""
import argparse
import json
import sys
import time
import urllib.request


def main() -> int:
    ap = argparse.ArgumentParser()
    ap.add_argument("requests")
    ap.add_argument("results")
    ap.add_argument("--url", default="http://127.0.0.1:8080")
    ap.add_argument("--limit", type=int, default=0)
    ap.add_argument("--seed", type=int, default=7)
    ap.add_argument("--no-schema", action="store_true", help="do not force the JSON shape (tests an unconstrained model)")
    a = ap.parse_args()

    with open(a.requests, encoding="utf-8") as f:
        reqs = [json.loads(line) for line in f if line.strip()]
    if a.limit:
        reqs = reqs[: a.limit]

    with open(a.results, "w", encoding="utf-8") as out:
        for i, r in enumerate(reqs):
            body = {
                "messages": [{"role": "system", "content": r["system"]}, {"role": "user", "content": r["user"]}],
                "max_tokens": r["max_tokens"],
                # Qwen3 non-thinking settings; harmless for other models.
                "temperature": 0.7,
                "top_p": 0.8,
                "top_k": 20,
                "seed": a.seed,
                "chat_template_kwargs": {"enable_thinking": False},
            }
            if not a.no_schema:
                body["response_format"] = {"type": "json_schema", "json_schema": {"name": "lines", "schema": r["schema"]}}
            t0 = time.time()
            req = urllib.request.Request(a.url + "/v1/chat/completions", data=json.dumps(body).encode(),
                                         headers={"Content-Type": "application/json"})
            with urllib.request.urlopen(req, timeout=300) as resp:
                data = json.load(resp)
            wall = time.time() - t0
            reply = data["choices"][0]["message"]["content"] or ""
            timings = data.get("timings", {})
            usage = data.get("usage", {})
            seconds = timings.get("predicted_ms", wall * 1000) / 1000.0
            ptok = usage.get("prompt_tokens", 0)
            ctok = usage.get("completion_tokens", 0)
            flat = " ".join(reply.split())
            out.write(f"{r['key']}\t{seconds:.3f}\t{ptok}\t{ctok}\t{flat}\n")
            out.flush()
            print(f"[{i + 1}/{len(reqs)}] {r['persona']:<18} {r['slot']:<15} {wall:5.1f}s  {flat}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
