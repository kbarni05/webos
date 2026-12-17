#!/usr/bin/env python3
"""Upstream drift, merge-risk, complexity guard, and cross-fork sync audit.

Usage:
  python tools/upstream_audit.py
  python tools/upstream_audit.py --fetch
  python tools/upstream_audit.py --other ../android-phone
"""
import argparse
import filecmp
import os
import subprocess
import sys

SHARED_CORE_MODS = [
    "src/core/addonhealth.c",
    "src/core/ai.c", "src/core/ai.h",
    "src/core/setsync.c", "src/core/setsync.h",
    "src/core/mkvpeek.c", "src/core/mkvpeek.h",
    "src/core/hproxy.c", "src/core/hproxy.h",
    "src/core/credits.c", "src/core/credits.h",
    "src/core/parental.c", "src/core/parental.h",
    "src/core/tmdb.c", "src/core/tmdb.h",
    "src/core/trailer.c", "src/core/trailer.h",
    "src/core/trakt.c", "src/core/trakt.h",
    "src/ui/ambient.c", "src/ui/ambient.h",
    "src/ui/nerds.c",
]


def git(repo, *args, check=True):
    r = subprocess.run(["git", "-C", repo, *args], capture_output=True, text=True, encoding="utf-8", errors="replace")
    if check and r.returncode != 0:
        raise RuntimeError(f"git {' '.join(args)} failed: {r.stderr.strip()}")
    return r.stdout.strip()


def detect_upstream(repo):
    remotes = set(git(repo, "remote").splitlines())
    if "upstream" in remotes:
        return "upstream/main"
    if "origin" in remotes:
        return "origin/main"
    return None


def numstat(repo, rev_range, path="src/"):
    out = git(repo, "diff", "--numstat", rev_range, "--", path, check=False)
    rows = []
    for ln in out.splitlines():
        parts = ln.split("\t")
        if len(parts) != 3 or parts[0] == "-":
            continue
        rows.append((int(parts[0]), int(parts[1]), parts[2]))
    return rows


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--repo", default=".")
    ap.add_argument("--upstream", default=None, help="Upstream ref (default: auto upstream/main or origin/main)")
    ap.add_argument("--other", default=None, help="Sibling fork repo path to check shared module parity")
    ap.add_argument("--fetch", action="store_true", help="Fetch upstream remote before auditing")
    ap.add_argument("--max-lines", type=int, default=1500, help="File complexity warning threshold (lines)")
    a = ap.parse_args()

    repo = os.path.abspath(a.repo)
    up = a.upstream or detect_upstream(repo)
    if not up:
        print("ERROR: no upstream/origin remote found", file=sys.stderr)
        return 1

    if a.fetch:
        rem = up.split("/")[0]
        print(f"Fetching {rem}...")
        git(repo, "fetch", rem)

    branch = git(repo, "rev-parse", "--abbrev-ref", "HEAD")
    ahead = int(git(repo, "rev-list", "--count", f"{up}..HEAD"))
    behind = int(git(repo, "rev-list", "--count", f"HEAD..{up}"))
    print(f"=== Upstream Drift Audit ({os.path.basename(repo)} @ {branch} vs {up}) ===")
    print(f"Commits: +{ahead} ahead, -{behind} behind")

    # Classify src/ changes into new fork-isolated files vs modified upstream files
    st_out = git(repo, "diff", "--name-status", f"{up}..HEAD", "--", "src/")
    status_map = {}
    for ln in st_out.splitlines():
        p = ln.split("\t")
        if len(p) >= 2:
            status_map[p[-1]] = p[0][0]

    stats = numstat(repo, f"{up}..HEAD", "src/")
    new_lines = mod_add = mod_del = 0
    new_files, mod_files = [], []
    for add, dele, path in stats:
        if status_map.get(path) == "A":
            new_lines += add
            new_files.append((add, path))
        else:
            mod_add += add
            mod_del += dele
            mod_files.append((add + dele, add, dele, path))

    tot_added = new_lines + mod_add
    iso_pct = (100.0 * new_lines / tot_added) if tot_added else 100.0
    print(f"Fork isolation in src/: {new_lines} lines in {len(new_files)} new modules ({iso_pct:.1f}%), "
          f"+{mod_add}/-{mod_del} lines across {len(mod_files)} upstream files")

    print("\nTop modified upstream files (merge conflict hotspots):")
    mod_files.sort(reverse=True)
    for churn, add, dele, path in mod_files[:12]:
        risk = "HIGH" if churn >= 800 else "MED " if churn >= 250 else "LOW "
        print(f"  [{risk}] {path:<40} +{add:<5} -{dele}")

    if behind > 0:
        print(f"\nIncoming upstream commits ({behind}):")
        log = git(repo, "log", "--oneline", f"HEAD..{up}")
        for ln in log.splitlines()[:20]:
            print("  ", ln)
        up_files = set(git(repo, "diff", "--name-only", f"HEAD..{up}", "--", "src/").splitlines())
        our_mod = {p for _, _, _, p in mod_files}
        overlap = sorted(up_files & our_mod)
        if overlap:
            print(f"\nWARNING: {len(overlap)} overlapping file(s) with incoming upstream changes:")
            for p in overlap:
                print("  CONFLICT RISK:", p)
        else:
            print("\nIncoming upstream changes have ZERO overlap with modified fork files (clean merge).")
    else:
        print("\nUpstream is up to date (0 incoming commits).")

    # File complexity guard
    big = []
    src_dir = os.path.join(repo, "src")
    for dp, _, fns in os.walk(src_dir):
        for fn in fns:
            if fn.endswith(".c"):
                fp = os.path.join(dp, fn)
                with open(fp, encoding="utf-8", errors="replace") as f:
                    n = sum(1 for _ in f)
                if n > a.max_lines:
                    big.append((n, os.path.relpath(fp, repo).replace("\\", "/")))
    big.sort(reverse=True)
    print(f"\nComplexity guard (C files > {a.max_lines} lines): {len(big)}")
    for n, rel in big:
        print(f"  {n:>5} lines  {rel}")

    if a.other:
        other = os.path.abspath(a.other)
        print(f"\nCross-fork shared module parity vs {os.path.basename(other)}:")
        same = diff = miss = 0
        for rel in SHARED_CORE_MODS:
            p1, p2 = os.path.join(repo, rel), os.path.join(other, rel)
            if not (os.path.isfile(p1) and os.path.isfile(p2)):
                miss += 1
                print(f"  [MISS] {rel}")
            elif filecmp.cmp(p1, p2, shallow=False):
                same += 1
            else:
                diff += 1
                print(f"  [DIFF] {rel}")
        print(f"  Summary: {same} identical, {diff} different, {miss} missing")

    return 0


if __name__ == "__main__":
    sys.exit(main())
