#!/usr/bin/env python3
"""Reject local build output and machine-specific paths from tracked files."""

from __future__ import annotations

import pathlib
import re
import subprocess
import sys


ROOT = pathlib.Path(__file__).resolve().parent.parent
LOCAL_PATH = re.compile(
    rb"/Users/(?!user/|runner/|example/|builder/|you/)[^/\s]+/"
    rb"|/home/(?!user/|runner/|example/|builder/|you/)[^/\s]+/"
    rb"|[A-Za-z]:\\Users\\(?!user\\|runner\\|example\\|builder\\|you\\)[^\\\s]+\\"
)
MANIFESTS = {"series_backward_manifest.txt", "series_routing_manifest.txt"}


def generated_path(path: pathlib.PurePosixPath) -> bool:
    parts = path.parts
    return (
        parts[0].startswith(("build_", "build-"))
        or parts[0] in {"build", "scratch"}
        or "_build" in parts
        or any(part.endswith(".dSYM") for part in parts)
        or path.name in MANIFESTS
        or str(path) in {"Makefile", "_probe.txt", ".claude/launch.json"}
    )


def main() -> int:
    tracked = subprocess.check_output(["git", "ls-files", "-z"], cwd=ROOT)
    violations = []
    for raw in filter(None, tracked.split(b"\0")):
        name = raw.decode("utf-8", "surrogateescape")
        path = pathlib.PurePosixPath(name)
        if generated_path(path):
            violations.append(f"generated artifact: {name}")
            continue
        if name == "tools/check_public_tree.py":
            continue  # This file contains the patterns used to detect paths.
        if parts_vendor(path):
            continue
        file = ROOT / name
        if not file.is_file():
            continue
        try:
            data = file.read_bytes()
        except OSError:
            continue
        if b"\0" in data:
            continue
        if LOCAL_PATH.search(data):
            violations.append(f"machine-specific path: {name}")
    for violation in violations:
        print(violation, file=sys.stderr)
    return 1 if violations else 0


def parts_vendor(path: pathlib.PurePosixPath) -> bool:
    return path.parts[0] == "ExLibs"


if __name__ == "__main__":
    raise SystemExit(main())
