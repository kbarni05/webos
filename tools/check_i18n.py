#!/usr/bin/env python3
"""Check that every user-visible string (T/T1/T2 in src, plus the loading-line pools) has a Hungarian
translation, and that every assets/i18n/*.json file parses. Run from the repo root or in CI."""
import json
import os
import re
import sys

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


def decode_c_string(raw):
    """Decode the inside of a C string literal (escapes and literal UTF-8) to Python str."""
    out = bytearray()
    i, n = 0, len(raw)
    simple = {'n': 10, 'r': 13, 't': 9, '\\': 92, '"': 34, "'": 39, 'a': 7, 'b': 8, 'f': 12, 'v': 11, '?': 63}
    while i < n:
        c = raw[i]
        if c == '\\' and i + 1 < n:
            d = raw[i + 1]
            if d in simple:
                out.append(simple[d]); i += 2; continue
            if d == 'x' and i + 3 < n:
                try:
                    out.append(int(raw[i + 2:i + 4], 16)); i += 4; continue
                except ValueError:
                    pass
            if d in '01234567':
                j = i + 1
                while j < n and j < i + 4 and raw[j] in '01234567':
                    j += 1
                out.append(int(raw[i + 1:j], 8) & 255); i = j; continue
            if d == 'u' and i + 5 < n:
                cp = int(raw[i + 2:i + 6], 16); out += chr(cp).encode('utf-8'); i += 6; continue
            out += d.encode('utf-8'); i += 2; continue
        out += c.encode('utf-8'); i += 1
    return out.decode('utf-8', errors='replace')


def load_hu():
    hu = {}
    i18n_dir = os.path.join(ROOT, 'assets', 'i18n')
    bad = 0
    for fn in sorted(os.listdir(i18n_dir)):
        if not fn.endswith('.json'):
            continue
        p = os.path.join(i18n_dir, fn)
        try:
            with open(p, encoding='utf-8-sig') as f:
                d = json.load(f)
        except Exception as e:
            print('ERROR: invalid JSON', p, e)
            bad += 1
            continue
        if fn.startswith('hu'):
            if isinstance(d, dict):
                for k, v in d.items():
                    if isinstance(v, str):
                        hu[k] = v
    return hu, bad


def main():
    hu, bad = load_hu()
    keys = {}
    for dirpath, _, files in os.walk(os.path.join(ROOT, 'src')):
        for fn in files:
            if not fn.endswith(('.c', '.h')):
                continue
            p = os.path.join(dirpath, fn)
            src = open(p, encoding='utf-8', errors='ignore').read()
            for m in re.finditer(r'\bT[012]?\(\s*"((?:[^"\\]|\\.)*)"', src):
                k = decode_c_string(m.group(1))
                if k:
                    keys.setdefault(k, os.path.relpath(p, ROOT))
    # loading-line pools (their keys are translated in hu.wait.json, loaded above as a hu* file)
    pools = os.path.join(ROOT, 'src', 'core', 'waitlines_pools.h')
    if os.path.exists(pools):
        src = open(pools, encoding='utf-8', errors='ignore').read()
        for m in re.finditer(r'"((?:[^"\\]|\\.)*)"', src):
            k = decode_c_string(m.group(1))
            if k:
                keys.setdefault(k, 'src/core/waitlines_pools.h')
    missing = sorted(k for k in keys if k not in hu and any(ch.isalnum() for ch in k))
    print(f'i18n: {len(keys)} unique strings, {len(hu)} Hungarian entries, {len(missing)} missing')
    for k in missing:
        print(f'  MISSING [{keys[k]}]: {k!r}')
    if bad or missing:
        sys.exit(1)


if __name__ == '__main__':
    main()
