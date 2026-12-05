#!/usr/bin/env python3
"""Build an incremental update package from a previous engine package.

Example:
    python3 installer/build_update.py \
        --base /path/to/Aethryn-engine-0.1.0-Windows-x64 \
        --target dist/Aethryn-engine-0.1.1-Windows-x64 \
        --output dist/github/V0.1.1/Aethryn-engine-0.1.1-update.zip
"""

from __future__ import annotations

import argparse
import hashlib
import zipfile
from pathlib import Path


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    digest.update(path.read_bytes())
    return digest.hexdigest()


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--base", required=True, type=Path)
    parser.add_argument("--target", required=True, type=Path)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--base-version", default="0.1.0")
    parser.add_argument("--target-version", default="0.1.1")
    args = parser.parse_args()

    base = args.base.resolve()
    target = args.target.resolve()
    if not base.is_dir():
        raise SystemExit(f"base package not found: {base}")
    if not target.is_dir():
        raise SystemExit(f"target package not found: {target}")

    rows: list[tuple[str, Path, str]] = []
    for path in sorted(target.rglob("*")):
        if not path.is_file():
            continue
        relative = path.relative_to(target)
        previous = base / relative
        if not previous.exists():
            status = "NEW"
        elif sha256(path) != sha256(previous):
            status = "CHANGED"
        else:
            continue
        rows.append((status, relative, sha256(path)))

    args.output.parent.mkdir(parents=True, exist_ok=True)
    with zipfile.ZipFile(args.output, "w", zipfile.ZIP_DEFLATED) as archive:
        for _, relative, _ in rows:
            archive.write(target / relative, arcname=str(relative))

        manifest_lines = [
            f"# Aethryn Engine {args.target_version} — update",
            "",
            f"Базовая версия: {args.base_version}",
            f"Новая версия: {args.target_version}",
            "",
            "Архив содержит только новые и изменённые файлы.",
            "Распакуйте его в папку установленного движка с заменой файлов.",
            "Неизменённые файлы, DLL и пользовательские данные не затрагиваются.",
            "",
            "## Файлы",
            "",
            "| Статус | Файл | SHA256 |",
            "|---|---|---|",
        ]
        for status, relative, digest in rows:
            manifest_lines.append(f"| {status} | `{relative.as_posix()}` | `{digest}` |")
        manifest = "\n".join(manifest_lines) + "\n"
        archive.writestr("UPDATE_MANIFEST.md", manifest)

        changed = "".join(f"{status}  {relative.as_posix()}  {digest}\n"
                          for status, relative, digest in rows)
        archive.writestr("CHANGED_FILES.txt", changed)

    print(f"update package: {args.output}")
    print(f"changed/new files: {len(rows)}")
    for status, relative, _ in rows:
        print(f"  {status:7} {relative.as_posix()}")


if __name__ == "__main__":
    main()
