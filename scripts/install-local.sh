#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BIN="${ROOT}/build/aethryn"

if [[ ! -x "${BIN}" ]]; then
    echo "AETHRYN is not built yet." >&2
    echo "Run: ${ROOT}/scripts/build.sh" >&2
    exit 1
fi

mkdir -p "${HOME}/.local/bin"
ln -sfn "${BIN}" "${HOME}/.local/bin/aethryn"

echo "Installed: ${HOME}/.local/bin/aethryn -> ${BIN}"

case ":${PATH}:" in
    *":${HOME}/.local/bin:"*)
        echo "You can now use: aethryn run <game.ae>"
        ;;
    *)
        echo "Add this to your shell profile:"
        echo "  export PATH=\"\$HOME/.local/bin:\$PATH\""
        ;;
esac
