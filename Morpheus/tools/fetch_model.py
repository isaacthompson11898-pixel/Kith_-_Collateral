#!/usr/bin/env python3
"""Download the test voice model into Morpheus/models/ (git-ignored) and verify its checksum.

    python3 Morpheus/tools/fetch_model.py            # Qwen3-1.7B Q8_0, 1.8 GB
    python3 Morpheus/tools/fetch_model.py qwen3-4b   # Qwen3-4B Q4_K_M, 2.5 GB

Qwen3-1.7B, official GGUF from the Qwen team, Q8_0 (1.8 GB), Apache-2.0 licence (allows commercial
shipping). To try another model, add an entry to MODELS; nothing else in Morpheus depends on which
model is installed.
"""
import hashlib
import os
import sys
import urllib.request

MODELS = {
    "qwen3-1.7b": {
        "url": "https://huggingface.co/Qwen/Qwen3-1.7B-GGUF/resolve/main/Qwen3-1.7B-Q8_0.gguf",
        "file": "Qwen3-1.7B-Q8_0.gguf",
        "sha256": "061b54daade076b5d3362dac252678d17da8c68f07560be70818cace6590cb1a",
        "licence": "https://huggingface.co/Qwen/Qwen3-1.7B-GGUF/resolve/main/LICENSE",
    },
    "qwen3-4b": {
        "url": "https://huggingface.co/Qwen/Qwen3-4B-GGUF/resolve/main/Qwen3-4B-Q4_K_M.gguf",
        "file": "Qwen3-4B-Q4_K_M.gguf",
        "sha256": "7485fe6f11af29433bc51cab58009521f205840f5b4ae3a32fa7f92e8534fdf5",
        "licence": "https://huggingface.co/Qwen/Qwen3-4B-GGUF/resolve/main/LICENSE",
    },
}


def sha256(path: str) -> str:
    h = hashlib.sha256()
    with open(path, "rb") as f:
        for chunk in iter(lambda: f.read(1 << 20), b""):
            h.update(chunk)
    return h.hexdigest()


def main() -> int:
    name = sys.argv[1] if len(sys.argv) > 1 else "qwen3-1.7b"
    m = MODELS[name]
    folder = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "models")
    os.makedirs(folder, exist_ok=True)
    path = os.path.join(folder, m["file"])
    if os.path.exists(path) and sha256(path) == m["sha256"]:
        print(f"{m['file']} already present and verified")
        return 0
    print(f"downloading {m['url']}")
    urllib.request.urlretrieve(m["url"], path + ".part")
    if sha256(path + ".part") != m["sha256"]:
        print("checksum mismatch: download discarded")
        os.remove(path + ".part")
        return 1
    os.replace(path + ".part", path)
    urllib.request.urlretrieve(m["licence"], os.path.join(folder, m["file"] + ".LICENSE"))
    print(f"saved and verified: {path}")
    return 0


if __name__ == "__main__":
    sys.exit(main())
