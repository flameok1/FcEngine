#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
cd "$PROJECT_DIR"

if [[ "$(uname -s)" != "Darwin" ]]; then
  echo "This script runs the macOS editor. Current platform: $(uname -s)." >&2
  exit 1
fi

if ! command -v brew >/dev/null 2>&1; then
  if [[ -x /opt/homebrew/bin/brew ]]; then
    BREW_PATH=/opt/homebrew/bin/brew
  elif [[ -x /usr/local/bin/brew ]]; then
    BREW_PATH=/usr/local/bin/brew
  fi
  if [[ -n "${BREW_PATH:-}" ]]; then
    eval "$("$BREW_PATH" shellenv)"
  fi
fi

if ! command -v cmake >/dev/null 2>&1; then
  echo "CMake is missing. Run ./mac-init.sh first." >&2
  exit 1
fi

cmake --preset macos-debug
cmake --build out/build/macos-debug
echo "Launching FcEditor (close its window to return to the terminal)."
exec ./out/build/macos-debug/bin/FcEditor
