#!/usr/bin/env bash
# Configure, build and start the Auth API on http://localhost:3000
# Settings come from .env (see .env.example); real environment variables win.
set -euo pipefail
cd "$(dirname "$0")"
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j "$(nproc)"
exec ./build/auth_api
