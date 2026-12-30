"""Fail closed on unexpected staged files or obvious private data."""
from pathlib import Path
import re
import subprocess
import sys

ALLOWED = {
    ".github/workflows/test.yml",
    ".gitignore",
    "Makefile",
    "README.md",
    "RELEASE.md",
    "docs/audio.md",
    "docs/porting.md",
    "examples/probe.c",
    "platform/leaf.c",
    "platform/leaf_pace.h",
    "tests/pace.c",
    "platform/leaf.h",
    "platform/leaf_rows.c",
    "platform/leaf_rows.h",
    "platform/leaf_save.c",
    "platform/leaf_save.h",
    "platform/wince.c",
    "platform/wince.h",
    "tests/platform.c",
    "tests/test_timing.py",
    "tools/timing.py",
    "tools/latency.py",
    "tools/continuity.py",
    "tests/test_continuity.py",
    "host/input_sources.py",
    "tests/test_input_sources.py",
    "lib/leaf_clock.h",
    "lib/leaf_pcm.c",
    "lib/leaf_pcm.h",
    "tests/test.c",
    "tests/sh4.c",
    "tools/audit.py",
}
ROOT = Path(__file__).resolve().parents[1]


def git(*args):
    return subprocess.check_output(["git", *args], cwd=ROOT)


def main():
    staged = (ROOT / ".git").exists()
    if staged:
        files = set(git("ls-files", "-z").decode().split("\0")[:-1])
    else:
        files = {p.relative_to(ROOT).as_posix() for p in ROOT.rglob("*")
                 if p.is_file() and "build" not in p.relative_to(ROOT).parts}
    if files != ALLOWED:
        sys.exit("Review changed file list " + str(sorted(files ^ ALLOWED)))
    patterns = [
        rb"/(?:home|Users)/[^/\s]+/",
        rb"-----BEGIN [A-Z ]*PRIVATE KEY-----",
        rb"\b(?:ghp_|github_pat_|gho_)[A-Za-z0-9_]{20,}",
        rb"\b[A-Za-z0-9-]+\.ts\.net\b",
        rb"(?:0[xX][0-9a-fA-F]{2},\s*){32,}",
        rb"[A-Za-z0-9+/]{160}",
    ]
    for name in sorted(files):
        if staged:
            mode = git("ls-files", "-s", "--", name).split()[0]
            if mode != b"100644":
                sys.exit("Unexpected index mode in " + name)
            data = git("show", ":" + name)
        else:
            if (ROOT / name).is_symlink():
                sys.exit("Unexpected link in " + name)
            data = (ROOT / name).read_bytes()
        if len(data) > 32768 or b"\x00" in data or any(re.search(p, data) for p in patterns):
            sys.exit("Content requires review in " + name)
        data.decode("utf-8")
    print("PASS reviewed file list and basic text checks")


if __name__ == "__main__":
    main()
