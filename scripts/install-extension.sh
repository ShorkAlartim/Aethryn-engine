#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "$0")/.." && pwd)"
SRC="${ROOT}/vscode-aethryn"
DEST="${HOME}/.vscode/extensions/aethryn.aethryn-0.1.0"

if [[ ! -d "${SRC}" ]]; then
    echo "vscode-aethryn/ not found" >&2
    exit 1
fi

mkdir -p "${DEST}/syntaxes" "${DEST}/snippets"
cp "${SRC}/extension.js" "${DEST}/extension.js"
cp "${SRC}/package.json" "${DEST}/package.json"
cp "${SRC}/language-configuration.json" "${DEST}/language-configuration.json"
cp "${SRC}/README.md" "${DEST}/README.md"
cp "${SRC}/syntaxes/"* "${DEST}/syntaxes/"
cp "${SRC}/snippets/"* "${DEST}/snippets/"

echo "AETHRYN extension installed to: ${DEST}"
echo "In VS Code run: Developer: Reload Window"
