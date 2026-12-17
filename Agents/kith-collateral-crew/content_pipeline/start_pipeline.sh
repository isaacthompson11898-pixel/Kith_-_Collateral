#!/usr/bin/env sh
set -eu
cd "$(dirname "$0")/.."
python3 content_pipeline/run.py menu
