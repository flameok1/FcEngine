#!/usr/bin/env bash
set -euo pipefail

PROJECT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

if [[ "$(uname -s)" != "Darwin" ]]; then
  echo "This setup script is for macOS. Current platform: $(uname -s)." >&2
  exit 1
fi

if ! xcode-select -p >/dev/null 2>&1; then
  echo "Xcode Command Line Tools are required. Run: xcode-select --install" >&2
  exit 1
fi

if ! command -v brew >/dev/null 2>&1; then
  echo "Homebrew not found; installing it now..."
  if ! command -v curl >/dev/null 2>&1; then
    echo "curl is required to install Homebrew." >&2
    exit 1
  fi
  /bin/bash -c "$(curl -fsSL https://raw.githubusercontent.com/Homebrew/install/HEAD/install.sh)"
fi

# The installer may not update PATH in this non-interactive script process.
if command -v brew >/dev/null 2>&1; then
  BREW_PATH="$(command -v brew)"
elif [[ -x /opt/homebrew/bin/brew ]]; then
  BREW_PATH="/opt/homebrew/bin/brew"
elif [[ -x /usr/local/bin/brew ]]; then
  BREW_PATH="/usr/local/bin/brew"
else
  echo "Homebrew installation finished, but brew could not be located." >&2
  exit 1
fi
eval "$("$BREW_PATH" shellenv)"

missing=()
command -v cmake >/dev/null 2>&1 || missing+=(cmake)
command -v ninja >/dev/null 2>&1 || missing+=(ninja)
if ((${#missing[@]})); then
  "$BREW_PATH" install "${missing[@]}"
fi

echo "Setup complete. Run ./mac-run.sh to configure, build, and launch FcEditor."
