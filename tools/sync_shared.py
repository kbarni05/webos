#!/usr/bin/env python3
"""Compare (or copy) the shared C sources between the LG webOS and Android Phone forks.

The two forks share many files under src/core, src/ui and src/screens; both are developed side by side.
This helper reports which files are identical / different, and can copy chosen files from one fork to the other.

Usage:
  python tools/sync_shared.py --webos ../webos --android ../android-phone          # report
  python tools/sync_shared.py --webos ../webos --android ../android-phone --copy src/core/credits.c
  ... --from android   # copy from the Android fork to the webOS fork (default: webos -> android)

Paths passed to --copy are relative to the repo root (e.g. src/ui/widgets.c).
"""
import argparse
import filecmp
import os
import shutil
import sys

DIRS = ['src/core', 'src/ui', 'src/screens']


def files_in(root, rel):
    p = os.path.join(root, rel)
    if not os.path.isdir(p):
        return []
    return sorted(f for f in os.listdir(p) if f.endswith(('.c', '.h')) and os.path.isfile(os.path.join(p, f)))


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--webos', required=True)
    ap.add_argument('--android', required=True)
    ap.add_argument('--copy', nargs='*', default=[])
    ap.add_argument('--from', dest='src', choices=['webos', 'android'], default='webos')
    a = ap.parse_args()
    src, dst = (a.webos, a.android) if a.src == 'webos' else (a.android, a.webos)
    if a.copy:
        for rel in a.copy:
            rel = rel.replace('\\', '/')
            s, d = os.path.join(src, rel), os.path.join(dst, rel)
            if not os.path.isfile(s):
                print('missing source:', s); sys.exit(1)
            os.makedirs(os.path.dirname(d), exist_ok=True)
            shutil.copyfile(s, d)
            print('copied', rel, '->', 'android' if a.src == 'webos' else 'webos')
        return
    same = diff = only = 0
    diffs = []
    for rel in DIRS:
        wf, af = files_in(a.webos, rel), files_in(a.android, rel)
        for f in sorted(set(wf) | set(af)):
            w, d = os.path.join(a.webos, rel, f), os.path.join(a.android, rel, f)
            if not (os.path.exists(w) and os.path.exists(d)):
                only += 1; continue
            if filecmp.cmp(w, d, shallow=False):
                same += 1
            else:
                diff += 1; diffs.append(f'{rel}/{f}')
    print(f'shared sources: {same} identical, {diff} different, {only} present on one side only')
    for p in diffs:
        print('  differs:', p)
    print('Use --copy <path...> to update a differing file from the other fork (review the diff first).')


if __name__ == '__main__':
    main()
