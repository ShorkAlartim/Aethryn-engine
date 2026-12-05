#!/usr/bin/env python3
"""Build the Windows installer for Aethryn Engine.

The installer embeds a small custom file archive so it works offline.
At runtime it first tries to download the portable engine zip from GitHub;
if the repository is private or unavailable, it installs the embedded copy.

Usage:
    python3 installer/build_installer.py
    python3 installer/build_installer.py --test
"""

from __future__ import annotations

import argparse
import hashlib
import os
import shutil
import struct
import subprocess
import sys
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
INSTALLER_DIR = ROOT / "installer"
BUILD_DIR = INSTALLER_DIR / "build"
VERSION = "0.1.1"
DOWNLOAD_NAME = "Aethryn-engine-Windows-x64.zip"


def find_toolchain() -> Path:
    override = os.environ.get("AETHRYN_MINGW_BIN")
    if override:
        return Path(override)
    candidates = sorted(Path("/tmp/opencode/winbuild").glob("llvm-mingw-*/bin"))
    if not candidates:
        raise SystemExit("llvm-mingw toolchain not found in /tmp/opencode/winbuild")
    return candidates[-1]


def copy_engine(stage: Path) -> None:
    stage.mkdir(parents=True, exist_ok=True)
    windows = ROOT / "build-windows"
    files = [
        windows / "aethryn.exe",
        windows / "SDL2.dll",
        windows / "libc++.dll",
        windows / "libunwind.dll",
    ]
    for source in files:
        if not source.exists():
            raise SystemExit(f"missing build file: {source}")
        shutil.copy2(source, stage / source.name)

    shutil.copy2(ROOT / "README.md", stage / "README.md")
    shutil.copy2(INSTALLER_DIR / "engine_release_notes.md", stage / "RELEASE_NOTES.md")
    shutil.copy2(INSTALLER_DIR / "engine_changelog.md", stage / "CHANGELOG.md")
    (stage / "VERSION.txt").write_text(f"AETHRYN {VERSION}\n", encoding="utf-8")

    for directory in ("docs", "examples"):
        source = ROOT / directory
        if source.exists():
            shutil.copytree(source, stage / directory, dirs_exist_ok=True)


def build_payload(stage: Path, output: Path) -> None:
    files = sorted(path for path in stage.rglob("*") if path.is_file())
    with output.open("wb") as handle:
        handle.write(b"AETHPAY1")
        handle.write(struct.pack("<I", len(files)))
        for path in files:
            relative = path.relative_to(stage).as_posix().encode("utf-8")
            data = path.read_bytes()
            handle.write(struct.pack("<I", len(relative)))
            handle.write(relative)
            handle.write(struct.pack("<Q", len(data)))
            handle.write(data)


def write_resource(build: Path, output: Path, label: str) -> None:
    display = f"{VERSION}{label}"
    (build / "installer.rc").write_text(
        f'''#include <windows.h>
101 RCDATA "engine_payload.bin"
1 VERSIONINFO
FILEVERSION 0,1,1,0
PRODUCTVERSION 0,1,1,0
FILEFLAGSMASK 0x3fL
FILEFLAGS 0x0L
FILEOS 0x40004L
FILETYPE 0x1L
FILESUBTYPE 0x0L
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904b0"
    BEGIN
      VALUE "CompanyName", "Aethryn"
      VALUE "FileDescription", "Aethryn Engine Installer"
      VALUE "FileVersion", "{display}"
      VALUE "InternalName", "AethrynEngineSetup"
      VALUE "OriginalFilename", "AethrynEngine-Setup-{display}.exe"
      VALUE "ProductName", "Aethryn Engine"
      VALUE "ProductVersion", "{display}"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x409, 1200
  END
END
''',
        encoding="utf-8",
    )


def compile_installer(toolchain: Path, build: Path, output: Path) -> None:
    windres = toolchain / "x86_64-w64-mingw32-windres"
    compiler = toolchain / "x86_64-w64-mingw32-clang++"
    resource = build / "installer_res.o"
    subprocess.run(
        [str(windres), "installer.rc", "-O", "coff", "-o", str(resource)],
        cwd=build,
        check=True,
    )
    subprocess.run(
        [
            str(compiler),
            "-std=c++17",
            "-O2",
            "-municode",
            "-mwindows",
            "-static",
            "-static-libgcc",
            "-static-libstdc++",
            str(INSTALLER_DIR / "engine_installer.cpp"),
            str(resource),
            "-o",
            str(output),
            "-lurlmon",
            "-lshell32",
            "-lole32",
            "-luuid",
        ],
        check=True,
    )


def make_portable_zip(stage: Path, output: Path) -> None:
    with zipfile.ZipFile(output, "w", zipfile.ZIP_DEFLATED) as archive:
        for path in sorted(stage.rglob("*")):
            if path.is_file():
                archive.write(path, arcname=str(path.relative_to(stage)))


def sha256(path: Path) -> str:
    digest = hashlib.sha256()
    digest.update(path.read_bytes())
    return digest.hexdigest()


def run_test(installer: Path) -> None:
    target = Path("/tmp/opencode/aethryn-installer-test")
    if target.exists():
        shutil.rmtree(target)
    wine_dir = r"Z:\tmp\opencode\aethryn-installer-test"
    subprocess.run(
        ["wine", str(installer), "--silent", "--offline", "--dir", wine_dir],
        check=True,
        env={**os.environ, "WINEDEBUG": "-all"},
        timeout=120,
    )
    version_file = target / "VERSION.txt"
    if not version_file.exists():
        raise SystemExit("installer test failed: VERSION.txt missing")
    version = subprocess.run(
        ["wine", str(target / "aethryn.exe"), "--version"],
        check=True,
        capture_output=True,
        text=True,
        env={**os.environ, "WINEDEBUG": "-all"},
        timeout=60,
    ).stdout.strip()
    if VERSION not in version:
        raise SystemExit(f"installer test failed: unexpected version {version!r}")
    print(f"installer test OK: {version}")


def main() -> None:
    parser = argparse.ArgumentParser()
    parser.add_argument("--test", action="store_true", help="test the installer with Wine")
    parser.add_argument("--revision", default="", help="release revision label, e.g. r3")
    args = parser.parse_args()

    label = f"-{args.revision}" if args.revision else ""
    release_name = f"v{VERSION}{label}" if args.revision else f"V{VERSION}"
    stage = ROOT / "dist" / f"Aethryn-engine-{VERSION}{label}-Windows-x64"
    release_dir = ROOT / "dist" / "github" / release_name
    if stage.exists():
        shutil.rmtree(stage)
    if BUILD_DIR.exists():
        shutil.rmtree(BUILD_DIR)
    BUILD_DIR.mkdir(parents=True)
    release_dir.mkdir(parents=True, exist_ok=True)

    copy_engine(stage)
    payload = BUILD_DIR / "engine_payload.bin"
    build_payload(stage, payload)
    write_resource(BUILD_DIR, payload, label)

    toolchain = find_toolchain()
    installer = BUILD_DIR / f"AethrynEngine-Setup-{VERSION}{label}.exe"
    compile_installer(toolchain, BUILD_DIR, installer)

    portable = release_dir / DOWNLOAD_NAME
    make_portable_zip(stage, portable)

    exe_dir = ROOT / "dist" / "exe"
    exe_dir.mkdir(parents=True, exist_ok=True)
    shutil.copy2(installer, exe_dir / installer.name)

    target_installer = release_dir / installer.name
    shutil.copy2(installer, target_installer)
    shutil.copy2(INSTALLER_DIR / "engine_release_notes.md", release_dir / "RELEASE_NOTES.md")
    shutil.copy2(INSTALLER_DIR / "engine_changelog.md", release_dir / "CHANGELOG.md")
    shutil.copy2(INSTALLER_DIR / "github_readme.md", release_dir / "README.md")

    sums = release_dir / "SHA256SUMS.txt"
    sums.write_text(
        f"{sha256(target_installer)}  {target_installer.name}\n"
        f"{sha256(portable)}  {portable.name}\n",
        encoding="utf-8",
    )

    print(f"engine package: {stage}")
    print(f"installer:      {target_installer} ({target_installer.stat().st_size} bytes)")
    print(f"portable zip:   {portable} ({portable.stat().st_size} bytes)")
    print(f"release folder: {release_dir}")

    if args.test:
        run_test(target_installer)


if __name__ == "__main__":
    main()
