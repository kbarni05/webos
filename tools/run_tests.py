#!/usr/bin/env python3
"""Cross-platform C unit test runner (works on Windows with zig cc/clang/gcc and Linux/macOS with cc).

Runs the fork's core unit tests (addonhealth, mkvpeek, setsync) plus upstream portable tests (forced).
Supports --asan on Linux/macOS to run under AddressSanitizer + UndefinedBehaviorSanitizer.
"""
import argparse
import os
import shutil
import subprocess
import sys


def find_cc(explicit):
    if explicit:
        return explicit.split()
    if os.name != "nt":
        for c in ("cc", "clang", "gcc"):
            if shutil.which(c):
                return [c]
    for c in ("clang", "gcc"):
        if shutil.which(c):
            return [c]
    if shutil.which("zig"):
        return ["zig", "cc"]
    # Check local workspace scratch zig fallback if present
    for env_k in ("ZIG",):
        v = os.environ.get(env_k)
        if v and os.path.isfile(v):
            return [v, "cc"]
    raise RuntimeError("No C compiler found (pass --cc or install cc/clang/gcc/zig)")


SUITES = [
    (
        "addonhealth",
        ["tests/addonhealth/test_addonhealth.c", "src/core/addonhealth.c", "third_party/cjson/cJSON.c"],
        ["src", "third_party/cjson"],
        ["-lm"],
    ),
    (
        "mkvpeek",
        ["tests/mkvpeek/test_mkvpeek.c", "src/core/mkvpeek.c"],
        ["tests/stub", "src"],
        ["-lpthread"],
    ),
    (
        "setsync",
        [
            "tests/setsync/test_setsync.c",
            "src/core/setsync.c",
            "third_party/cjson/cJSON.c",
            "third_party/crypto/sbcrypto.c",
            "third_party/crypto/sha256.c",
            "third_party/crypto/aes.c",
        ],
        ["tests/stub", "src", "third_party/cjson", "third_party/crypto"],
        ["-lm"],
    ),
    (
        "forced",
        ["tests/forced/test_forced.c", "src/core/forcedsubs.c", "third_party/cjson/cJSON.c"],
        ["src", "third_party/cjson"],
        ["-lm"],
    ),
    (
        "core_safety",
        [
            "tests/core_safety/test_core_safety.c",
            "src/core/parental.c",
            "src/core/credits.c",
            "third_party/cjson/cJSON.c",
        ],
        ["src", "third_party/cjson"],
        ["-lm"],
    ),
    (
        "clay_ds",
        [
            "tests/clay_ds/test_clay_ds.c",
            "src/ui/clay_gl.c",
            "src/screens/home_tokens.c",
        ],
        ["tests/clay_ds/stub", "src"],
        ["-lm"],
    ),
    (
        "tmdb_providers",
        [
            "tests/tmdb_providers/test_tmdb_providers.c",
            "third_party/cjson/cJSON.c",
        ],
        ["tests/tmdb_providers/stub", "src", "third_party/cjson"],
        ["-lpthread", "-lm"],
    ),
    (
        "best",
        [
            "tests/best/test_best.c",
            "src/core/best.c",
            "third_party/cjson/cJSON.c",
        ],
        ["src", "third_party/cjson"],
        ["-lm"],
    ),
]


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", default=".")
    ap.add_argument("--cc", default=None, help="Compiler command (e.g. 'cc' or 'zig cc')")
    ap.add_argument("--asan", action="store_true", help="Enable AddressSanitizer + UBSan (Linux/macOS)")
    a = ap.parse_args()

    root = os.path.abspath(a.repo)
    out_dir = os.path.join(root, "build", "tests")
    os.makedirs(out_dir, exist_ok=True)
    cc = find_cc(a.cc)
    ext = ".exe" if os.name == "nt" else ""

    base_flags = ["-std=c11", "-D_GNU_SOURCE", "-Wall", "-Wextra", "-Werror", "-Wno-unused-parameter", "-Wno-deprecated-declarations", "-O1", "-g"]
    if a.asan:
        base_flags += ["-fsanitize=address,undefined", "-fno-omit-frame-pointer"]

    failed = 0
    for name, srcs, incs, libs in SUITES:
        exe = os.path.join(out_dir, f"{name}_test{ext}")
        cmd = (
            cc
            + base_flags
            + (["-DSB_HOME_PREVIEW_ONLY=1"] if name == "clay_ds" else [])
            + (["-DSB_BEST_PURE=1"] if name == "best" else [])
            + [f"-I{os.path.join(root, d)}" for d in incs]
            + [os.path.join(root, s) for s in srcs]
            + (libs if os.name != "nt" else [l for l in libs if l not in ("-lm",)])
            + ["-o", exe]
        )
        print(f"== compile {name}", flush=True)
        r = subprocess.run(cmd, capture_output=True, text=True)
        if r.returncode != 0:
            print(f"COMPILE FAILED ({name}):\n{r.stdout}\n{r.stderr}", file=sys.stderr)
            failed += 1
            continue
        print(f"== run {name}", flush=True)
        r2 = subprocess.run([exe], capture_output=True, text=True)
        if r2.stdout:
            print(r2.stdout.rstrip())
        if r2.stderr:
            print(r2.stderr.rstrip(), file=sys.stderr)
        if r2.returncode != 0:
            print(f"TEST FAILED ({name}, exit {r2.returncode})", file=sys.stderr)
            failed += 1

    print(f"\nAll unit test suites complete: {len(SUITES) - failed}/{len(SUITES)} passed")
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
