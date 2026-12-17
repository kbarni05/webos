#!/usr/bin/env python3
"""Update the Homebrew Channel gh-pages feed files for a new webOS release.

Usage (from the repo root, with a checked-out gh-pages worktree/clone):
  python tools/release_feed.py --feed ../ghp_v1212 --version 1.2.55 \
      --ipk-url https://github.com/kbarni05/webos/releases/download/v1.2.55/tv.stremioorigin.app_1.2.55_arm.ipk \
      --sha256 <ipk sha256> [--whatsnew assets/whatsnew.json]

Updates apps.json, api/apps.json, api/apps/tv.stremioorigin.app/manifest.json,
api/apps/tv.stremioorigin.app/releases/latest.json and (when --whatsnew is given) whatsnew.json.
"""
import argparse
import json
import os
import sys


def load(path):
    with open(path, encoding='utf-8-sig') as f:
        return json.load(f)


def dump(path, data):
    with open(path, 'w', encoding='utf-8', newline='\n') as f:
        json.dump(data, f, ensure_ascii=False, indent=2)
        f.write('\n')


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--feed', required=True)
    ap.add_argument('--version', required=True)
    ap.add_argument('--ipk-url', required=True)
    ap.add_argument('--sha256', required=True)
    ap.add_argument('--whatsnew')
    a = ap.parse_args()
    feed = a.feed
    if not os.path.isdir(feed):
        print('no such feed directory:', feed); sys.exit(1)
    targets = ['apps.json', 'api/apps.json', 'api/apps/tv.stremioorigin.app/manifest.json',
               'api/apps/tv.stremioorigin.app/releases/latest.json']
    for rel in targets:
        p = os.path.join(feed, rel)
        if not os.path.exists(p):
            print('skip (missing):', rel); continue
        d = load(p)
        def upd(node):
            if not isinstance(node, dict):
                return
            if 'version' in node:
                node['version'] = a.version
            if 'ipkUrl' in node:
                node['ipkUrl'] = a.ipk_url
            if isinstance(node.get('ipkHash'), dict):
                node['ipkHash']['sha256'] = a.sha256
            for k in ('manifest', 'package'):
                if isinstance(node.get(k), dict):
                    upd(node[k])
        upd(d)
        if isinstance(d.get('packages'), list):
            for pkg in d['packages']:
                upd(pkg)
        dump(p, d)
        print('updated', rel)
    if a.whatsnew:
        w = load(a.whatsnew)
        dump(os.path.join(feed, 'whatsnew.json'), w)
        print('updated whatsnew.json')
    if os.path.isdir(os.path.join(feed, '.git')):
        print('now: git add -A && git commit -m "Update Homebrew Channel feed to v%s" && git push' % a.version)


if __name__ == '__main__':
    main()
