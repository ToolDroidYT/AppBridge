#!/usr/bin/env python3
"""Fetch a launcher image from an installed Android app's base APK."""

from __future__ import annotations

import os
import re
import shutil
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path


def sdk_aapt2() -> str | None:
    installed = shutil.which("aapt2")
    if installed:
        return installed

    sdk_roots = [
        os.environ.get("ANDROID_SDK_ROOT"),
        os.environ.get("ANDROID_HOME"),
        str(Path.home() / "Android" / "Sdk"),
        "/opt/android-sdk",
        "/usr/lib/android-sdk",
    ]
    for root in filter(None, sdk_roots):
        build_tools = Path(root) / "build-tools"
        versions = sorted(
            (path for path in build_tools.iterdir() if path.is_dir()),
            key=lambda path: tuple(int(part) if part.isdigit() else 0 for part in path.name.split(".")),
            reverse=True,
        ) if build_tools.is_dir() else []
        for version in versions:
            candidate = version / "aapt2"
            if candidate.is_file() and os.access(candidate, os.X_OK):
                return str(candidate)
    return None


def run(args: list[str], timeout: int = 90) -> subprocess.CompletedProcess[bytes]:
    return subprocess.run(args, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, timeout=timeout, check=False)


def apk_icon_path(aapt2: str, apk: Path) -> str | None:
    result = run([aapt2, "dump", "badging", str(apk)])
    if result.returncode:
        return None
    match = re.search(rb"^application:.*?\bicon='([^']+)'", result.stdout, re.MULTILINE)
    return match.group(1).decode("utf-8", "replace") if match else None


def png_candidates(aapt2: str, apk: Path, icon_path: str | None) -> list[str]:
    result = run([aapt2, "dump", "resources", str(apk)])
    if result.returncode:
        return []

    entries: list[tuple[str, str, str, str]] = []
    current_name = ""
    for line in result.stdout.decode("utf-8", "replace").splitlines():
        resource = re.search(r"\bresource\s+0x[0-9a-fA-F]+\s+(?:[^\s:]+:)?((?:mipmap|drawable)/[^\s:]+)\s*$", line)
        if resource:
            current_name = resource.group(1)
            continue
        file_match = re.search(r"\(([^)]*)\)\s+\(file\)\s+(res/\S+)\s+type=(PNG|WEBP)\b", line, re.IGNORECASE)
        if file_match and current_name and file_match.group(3).upper() == "PNG":
            entries.append((current_name, file_match.group(2), file_match.group(3).upper(), file_match.group(1).lower()))

    icon_name = ""
    if icon_path:
        for name, path, _kind, _density in entries:
            if path == icon_path:
                icon_name = name.rsplit("/", 1)[-1]
                break

    preferred_names = [icon_name, "ic_launcher", "ic_launcher_round", "launcher_icon", "app_icon", "icon"]
    preferred_names = list(dict.fromkeys(name for name in preferred_names if name))
    density_rank = {"xxxhdpi": 7, "xxhdpi": 6, "xhdpi": 5, "hdpi": 4, "tvdpi": 3, "mdpi": 2, "ldpi": 1}

    def rank(entry: tuple[str, str, str, str]) -> tuple[int, int, int]:
        name, _path, kind, density_name = entry
        base = name.rsplit("/", 1)[-1].lower()
        preferred = len(preferred_names) - preferred_names.index(base) if base in preferred_names else 0
        density = density_rank.get(density_name, 0)
        return (preferred, density, 1 if kind == "PNG" else 0)

    entries.sort(key=rank, reverse=True)
    return [path for _name, path, _kind, _density in entries]


def extract_icon(serial: str, package: str, output: Path) -> bool:
    if not re.fullmatch(r"[A-Za-z0-9._:-]+", serial) or not re.fullmatch(r"[A-Za-z][A-Za-z0-9_]*(?:\.[A-Za-z][A-Za-z0-9_]*)*", package):
        return False

    adb = shutil.which("adb")
    aapt2 = sdk_aapt2()
    if not adb or not aapt2:
        return False

    paths = run([adb, "-s", serial, "shell", "pm", "path", package], timeout=20)
    if paths.returncode:
        return False
    remote_paths = [line.removeprefix("package:").strip() for line in paths.stdout.decode("utf-8", "replace").splitlines() if line.startswith("package:")]
    apk_remote = next((path for path in remote_paths if path.endswith("/base.apk")), remote_paths[0] if remote_paths else "")
    if not apk_remote:
        return False

    output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(prefix="appbridge-icon-") as temporary:
        apk = Path(temporary) / "base.apk"
        pulled = run([adb, "-s", serial, "pull", apk_remote, str(apk)], timeout=120)
        if pulled.returncode:
            return False

        icon_path = apk_icon_path(aapt2, apk)
        candidates = ([icon_path] if icon_path and icon_path.lower().endswith(".png") else [])
        candidates += png_candidates(aapt2, apk, icon_path)
        try:
            with zipfile.ZipFile(apk) as archive:
                for candidate in dict.fromkeys(candidates):
                    try:
                        info = archive.getinfo(candidate)
                        if info.file_size > 8 * 1024 * 1024:
                            continue
                        data = archive.read(info)
                    except (KeyError, OSError, zipfile.BadZipFile):
                        continue
                    if not data:
                        continue
                    temporary_output = output.with_suffix(output.suffix + ".tmp")
                    temporary_output.write_bytes(data)
                    temporary_output.replace(output)
                    return True
        except (OSError, zipfile.BadZipFile):
            return False
    return False


def main() -> int:
    if len(sys.argv) != 4:
        return 2
    try:
        return 0 if extract_icon(sys.argv[1], sys.argv[2], Path(sys.argv[3])) else 1
    except (OSError, subprocess.SubprocessError, ValueError):
        return 1


if __name__ == "__main__":
    raise SystemExit(main())
