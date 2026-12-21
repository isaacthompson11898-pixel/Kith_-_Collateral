#!/usr/bin/env python3
"""Send morpheus_voice requests to a running llama.cpp server and write the replies for --check.

    llama-server -m models/Qwen3-1.7B-Q8_0.gguf -c 4096 --port 8080
    python3 tools/voice_run.py requests.jsonl results.tsv [--url http://127.0.0.1:8080] [--limit N]

Standard library only. The server applies the model's own chat template, so swapping the model file
changes nothing here. Output columns: key, wall seconds, prompt ms, generation ms, prompt tokens,
completion tokens, reply. Sampling and model-specific extras come from --profile (data/voice_profiles/).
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
    ap.add_argument("--profile", default=None, help="model profile JSON (sampling and model-specific extras)")
    ap.add_argument("--no-schema", action="store_true", help="do not force the JSON shape (tests an unconstrained model)")
    a = ap.parse_args()

    profile = {"sampling": {"temperature": 0.7, "top_p": 0.8}, "extra": {}, "constrained_output": True}
    if a.profile:
        with open(a.profile, encoding="utf-8") as f:
            profile = json.load(f)

    with open(a.requests, encoding="utf-8") as f:
        reqs = [json.loads(line) for line in f if line.strip()]
    if a.limit:
        reqs = reqs[: a.limit]

    with open(a.results, "w", encoding="utf-8") as out:
        for i, r in enumerate(reqs):
            body = {
                "messages": [{"role": "system", "content": r["system"]}, {"role": "user", "content": r["user"]}],
                "max_tokens": r["max_tokens"],
                "seed": r["seed"],  # per line, from its fingerprint: a retry with a new fingerprint changes it
            }
            body.update(profile.get("sampling", {}))
            body.update(profile.get("extra", {}))
            if profile.get("constrained_output", True) and not a.no_schema:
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
            prompt_ms = timings.get("prompt_ms", 0.0)
            gen_ms = timings.get("predicted_ms", 0.0)
            ptok = usage.get("prompt_tokens", 0)
            ctok = usage.get("completion_tokens", 0)
            flat = " ".join(reply.split())
            out.write(f"{r['key']}\t{wall:.3f}\t{prompt_ms:.1f}\t{gen_ms:.1f}\t{ptok}\t{ctok}\t{flat}\n")
            out.flush()
            print(f"[{i + 1}/{len(reqs)}] {r['persona']:<18} {r['kind']:<20} {wall:5.1f}s  {flat}", flush=True)
    return 0


if __name__ == "__main__":
    sys.exit(main())
