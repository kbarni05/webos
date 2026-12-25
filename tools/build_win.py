#!/usr/bin/env python3
"""Build a self-contained native Windows x64 desktop build of Stremio Origin.

Compiles vendored third-party libraries (zlib, FreeType, HarfBuzz, FriBidi, cJSON,
qrcodegen, libwebp, libass, crypto) and the full app + Windows platform/libmpv GL
backend using Zig's clang/lld (`x86_64-windows-gnu`), producing:
  dist/windows/StremioOrigin/StremioOrigin.exe (+ SDL2.dll, libcurl-x64.dll, libmpv-2.dll, assets/)
"""
import concurrent.futures
import glob
import hashlib
import hmac
import json
import os
import shutil
import struct
import subprocess
import sys
import zipfile

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))
SCRATCH_TOOLS = r"C:\Users\kbarn\.t3\userdata\providers\antigravity\ac0a3dfd6dddb20962cecff6ee5fe65e19d3923be20e52c5ab52ff877f7e4c32\antigravity-acp\brain\47925e38-bf16-4ec7-9b44-812bad2ef1d1\scratch\buildtools"
ZIG = os.environ.get("ZIG") or os.path.join(SCRATCH_TOOLS, "zig", "zig-windows-x86_64-0.14.0", "zig.exe")
DEPS = os.environ.get("SB_WIN_DEPS") or os.path.join(SCRATCH_TOOLS, "win_deps")

SDL_DIR = os.path.join(DEPS, "sdl2", "x86_64-w64-mingw32")
CURL_DIR = os.path.join(DEPS, "curl")
MPV_DIR = os.path.join(DEPS, "mpv")
ZLIB_DIR = os.path.join(DEPS, "zlib")

B = os.path.join(ROOT, "build", "win")
TP = os.path.join(ROOT, "third_party")
OUT_DIR = os.path.join(ROOT, "dist", "windows", "StremioOrigin")

TARGET = ["-target", "x86_64-windows-gnu"]
OPT = ["-O2", "-fno-strict-aliasing", "-ffunction-sections", "-fdata-sections"]

os.makedirs(os.path.join(B, "tp", "ass"), exist_ok=True)
os.makedirs(os.path.join(B, "obj"), exist_ok=True)
os.makedirs(OUT_DIR, exist_ok=True)


def run(cmd):
    p = subprocess.run(cmd, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True)
    if p.returncode != 0:
        raise RuntimeError(f"Command failed ({p.returncode}): {' '.join(cmd)}\n{p.stdout}\n{p.stderr}")
    return p


def ensure_keys():
    # Reuse webos generated keys header if available (carries built-in TMDB/Trakt keys), else generate empty
    webos_k = os.path.join(ROOT, "build", "webos", "sbkeys.h")
    webos_x = os.path.join(ROOT, "build", "webos", "sbxk.h")
    out_k = os.path.join(B, "sbkeys.h")
    out_x = os.path.join(B, "sbxk.h")
    if os.path.isfile(webos_k):
        shutil.copy2(webos_k, out_k)
    elif not os.path.isfile(out_k):
        open(out_k, "w").write(
            "static const unsigned char SBK_TRAKT_CLIENT_ID[] = { 0 }, SBK_TRAKT_CLIENT_ID_PAD[32] = { 0 };\n"
            "#define SBK_TRAKT_CLIENT_ID_LEN 0\n"
            "static const unsigned char SBK_TMDB_API_KEY[] = { 0 }, SBK_TMDB_API_KEY_PAD[32] = { 0 };\n"
            "#define SBK_TMDB_API_KEY_LEN 0\n"
            "#define SB_CRASH_URL \"\"\n#define SB_RELEASE 0\n"
        )
    if os.path.isfile(webos_x):
        shutil.copy2(webos_x, out_x)
    elif not os.path.isfile(out_x):
        open(out_x, "w").write("#define SBX_GEN 0\n")


def needs_build(src, obj, hdr_mtime=0):
    if not os.path.isfile(obj):
        return True
    om = os.path.getmtime(obj)
    return os.path.getmtime(src) > om or hdr_mtime > om


def compile_jobs(jobs, label):
    if not jobs:
        return
    print(f"== {label} ({len(jobs)} units)", flush=True)
    errors = []
    with concurrent.futures.ThreadPoolExecutor(max_workers=os.cpu_count() or 8) as ex:
        futs = {ex.submit(run, cmd): src for src, cmd in jobs}
        for f in concurrent.futures.as_completed(futs):
            src = futs[f]
            try:
                f.result()
            except Exception as e:
                errors.append((src, str(e)))
    if errors:
        for src, err in errors[:8]:
            print(f"\n--- FAILED: {src} ---\n{err}", file=sys.stderr)
        print(f"\nTotal failed units: {len(errors)}", file=sys.stderr)
        sys.exit(1)


def build_third_party():
    libtp = os.path.join(B, "tp", "libtp.a")
    libass = os.path.join(B, "tp", "libass.a")
    libz = os.path.join(B, "tp", "libz.a")

    if not os.path.isfile(libz):
        zfiles = [
            "adler32.c", "compress.c", "crc32.c", "deflate.c", "gzclose.c", "gzlib.c",
            "gzread.c", "gzwrite.c", "infback.c", "inffast.c", "inflate.c", "inftrees.c",
            "trees.c", "uncompr.c", "zutil.c"
        ]
        jobs = []
        objs = []
        for zf in zfiles:
            src = os.path.join(ZLIB_DIR, zf)
            obj = os.path.join(B, "tp", "z_" + zf[:-2] + ".o")
            objs.append(obj)
            if needs_build(src, obj):
                jobs.append((src, [ZIG, "cc"] + TARGET + ["-w"] + OPT + ["-I" + ZLIB_DIR, "-c", src, "-o", obj]))
        compile_jobs(jobs, "zlib")
        run([ZIG, "ar", "rcs", libz] + objs)

    if not os.path.isfile(libtp):
        jobs = []
        objs = []
        ft_flags = ["-DFT2_BUILD_LIBRARY", "-DFT_CONFIG_MODULES_H=<ftmodule-sb.h>",
                    "-I" + os.path.join(TP, "config"), "-I" + os.path.join(TP, "freetype", "include")]
        ft_units = [
            "base/ftbase", "base/ftinit", "base/ftsystem", "base/ftdebug", "base/ftbitmap",
            "base/ftglyph", "base/ftmm", "base/ftbbox", "base/ftsynth", "base/ftstroke",
            "gzip/ftgzip", "truetype/truetype", "sfnt/sfnt", "smooth/smooth", "autofit/autofit",
            "psnames/psnames", "pshinter/pshinter", "cff/cff", "psaux/psaux"
        ]
        for u in ft_units:
            src = os.path.join(TP, "freetype", "src", u + ".c")
            obj = os.path.join(B, "tp", "ft_" + os.path.basename(u) + ".o")
            objs.append(obj)
            if needs_build(src, obj):
                jobs.append((src, [ZIG, "cc"] + TARGET + ["-w"] + OPT + ft_flags + ["-c", src, "-o", obj]))

        hb_src = os.path.join(TP, "harfbuzz", "src", "harfbuzz.cc")
        hb_obj = os.path.join(B, "tp", "harfbuzz.o")
        objs.append(hb_obj)
        if needs_build(hb_src, hb_obj):
            jobs.append((hb_src, [ZIG, "c++"] + TARGET + ["-w"] + OPT + [
                "-std=c++11", "-fno-exceptions", "-fno-rtti", "-DHAVE_FREETYPE=1",
                "-I" + os.path.join(TP, "freetype", "include"),
                "-I" + os.path.join(TP, "harfbuzz", "src"), "-c", hb_src, "-o", hb_obj
            ]))

        for src in sorted(glob.glob(os.path.join(TP, "fribidi", "lib", "fribidi*.c"))):
            obj = os.path.join(B, "tp", "fb_" + os.path.basename(src)[:-2] + ".o")
            objs.append(obj)
            if needs_build(src, obj):
                jobs.append((src, [ZIG, "cc"] + TARGET + ["-w"] + OPT + [
                    "-DHAVE_CONFIG_H", "-DFRIBIDI_LIB_STATIC",
                    "-I" + os.path.join(TP, "config", "fribidi"),
                    "-I" + os.path.join(TP, "fribidi", "lib"), "-c", src, "-o", obj
                ]))

        for sub, name in [("cjson", "cJSON.c"), ("qrcodegen", "qrcodegen.c")]:
            src = os.path.join(TP, sub, name)
            obj = os.path.join(B, "tp", name[:-2] + ".o")
            objs.append(obj)
            if needs_build(src, obj):
                jobs.append((src, [ZIG, "cc"] + TARGET + ["-w"] + OPT + ["-c", src, "-o", obj]))

        for pat in ["dec/*.c", "dsp/*.c", "utils/*.c"]:
            for src in sorted(glob.glob(os.path.join(TP, "webp", "src", pat))):
                bn = os.path.basename(src)
                if any(k in bn for k in ["enc", "writer", "quant_levels_utils", "_sse41", "_avx", "_msa", "_mips", "_neon"]):
                    continue
                obj = os.path.join(B, "tp", "webp_" + bn[:-2] + ".o")
                objs.append(obj)
                if needs_build(src, obj):
                    jobs.append((src, [ZIG, "cc"] + TARGET + ["-w"] + OPT + [
                        "-DWEBP_REDUCE_CSP", "-I" + os.path.join(TP, "webp"), "-c", src, "-o", obj
                    ]))

        compile_jobs(jobs, "third-party (win64)")
        run([ZIG, "ar", "rcs", libtp] + objs)

    if not os.path.isfile(libass):
        jobs = []
        objs = []
        ass_srcs = sorted(glob.glob(os.path.join(TP, "libass", "libass", "*.c")) +
                          glob.glob(os.path.join(TP, "libass", "libass", "c", "*.c")))
        for src in ass_srcs:
            obj = os.path.join(B, "tp", "ass", os.path.basename(src)[:-2] + ".o")
            objs.append(obj)
            if needs_build(src, obj):
                jobs.append((src, [ZIG, "cc"] + TARGET + ["-w"] + OPT + [
                    "-std=gnu11", "-DHAVE_CONFIG_H", "-DFRIBIDI_LIB_STATIC", "-include", os.path.join(ROOT, "src", "platform", "win", "compat", "winposix.h"),
                    "-I" + os.path.join(TP, "config", "libass"),
                    "-I" + os.path.join(TP, "libass", "libass"),
                    "-I" + os.path.join(TP, "freetype", "include"),
                    "-I" + os.path.join(TP, "harfbuzz", "src"),
                    "-I" + os.path.join(TP, "fribidi", "lib"),
                    "-I" + os.path.join(TP, "config", "fribidi"),
                    "-c", src, "-o", obj
                ]))
        ft1 = os.path.join(TP, "freetype", "src", "base", "fttype1.c")
        ft1o = os.path.join(B, "tp", "ass", "ft_fttype1.o")
        objs.append(ft1o)
        if needs_build(ft1, ft1o):
            jobs.append((ft1, [ZIG, "cc"] + TARGET + ["-w"] + OPT + [
                "-DFT2_BUILD_LIBRARY", "-DFT_CONFIG_MODULES_H=<ftmodule-sb.h>",
                "-I" + os.path.join(TP, "config"),
                "-I" + os.path.join(TP, "freetype", "include"), "-c", ft1, "-o", ft1o
            ]))
        compile_jobs(jobs, "libass (win64)")
        run([ZIG, "ar", "rcs", libass] + objs)

    return libtp, libass, libz


def build_app(libtp, libass, libz):
    hdr_mtime = max(
        [os.path.getmtime(p) for p in glob.glob(os.path.join(ROOT, "src", "**", "*.h"), recursive=True)] +
        [os.path.getmtime(os.path.join(B, "sbkeys.h")), os.path.getmtime(os.path.join(B, "sbxk.h"))]
    )

    compat_inc = os.path.join(ROOT, "src", "platform", "win", "compat")
    cflags = TARGET + OPT + [
        "-std=c11", "-D_GNU_SOURCE", "-DSB_WIN=1", "-DFRIBIDI_LIB_STATIC",
        "-DSB_APP_ID=\"tv.stremioorigin.app\"",
        "-Wall", "-Wextra", "-Wno-unused-parameter", "-Wno-missing-field-initializers",
        "-Wno-format", "-Wno-sign-compare",
        "-include", os.path.join(compat_inc, "winposix.h"),
        "-I" + compat_inc,
        "-I" + os.path.join(ROOT, "src"),
        "-I" + B,
        "-I" + os.path.join(SDL_DIR, "include"),
        "-I" + os.path.join(SDL_DIR, "include", "SDL2"),
        "-I" + os.path.join(CURL_DIR, "include"),
        "-I" + os.path.join(MPV_DIR, "include"),
        "-I" + ZLIB_DIR,
        "-I" + os.path.join(TP, "freetype", "include"),
        "-I" + os.path.join(TP, "harfbuzz", "src"),
        "-I" + os.path.join(TP, "fribidi", "lib"),
        "-I" + os.path.join(TP, "config", "fribidi"),
        "-I" + os.path.join(TP, "cjson"),
        "-I" + os.path.join(TP, "stb"),
        "-I" + os.path.join(TP, "qrcodegen"),
        "-I" + os.path.join(TP, "webp"),
        "-I" + os.path.join(TP, "crypto"),
        "-I" + os.path.join(TP, "libass"),
    ]

    jobs = []
    objs = []

    for src in sorted(glob.glob(os.path.join(TP, "crypto", "*.c"))):
        obj = os.path.join(B, "tp", "crypto_" + os.path.basename(src)[:-2] + ".o")
        objs.append(obj)
        if needs_build(src, obj):
            jobs.append((src, [ZIG, "cc"] + TARGET + ["-w"] + OPT + ["-I" + os.path.join(TP, "crypto"), "-c", src, "-o", obj]))

    app_srcs = (
        sorted(glob.glob(os.path.join(ROOT, "src", "core", "*.c"))) +
        sorted(glob.glob(os.path.join(ROOT, "src", "ui", "*.c"))) +
        sorted(glob.glob(os.path.join(ROOT, "src", "screens", "*.c"))) +
        sorted(glob.glob(os.path.join(ROOT, "src", "platform", "win", "*.c"))) +
        [os.path.join(ROOT, "src", "main.c")]
    )
    for src in app_srcs:
        rel = os.path.relpath(src, os.path.join(ROOT, "src")).replace("\\", "_").replace("/", "_")
        obj = os.path.join(B, "obj", rel + ".o")
        objs.append(obj)
        if needs_build(src, obj, hdr_mtime):
            jobs.append((src, [ZIG, "cc"] + cflags + ["-c", src, "-o", obj]))

    compile_jobs(jobs, "app (win64)")

    exe = os.path.join(OUT_DIR, "StremioOrigin.exe")

    # Build native Windows .ico + VERSIONINFO resource via zig rc
    res_obj = None
    icon_png = os.path.join(ROOT, "assets", "icon.png")
    if os.path.isfile(icon_png):
        png_data = open(icon_png, "rb").read()
        w, h = struct.unpack(">II", png_data[16:24])
        ico_path = os.path.join(B, "app.ico")
        ico_hdr = struct.pack("<HHH", 0, 1, 1)
        ico_ent = struct.pack("<BBBBHHII", w if w < 256 else 0, h if h < 256 else 0, 0, 0, 1, 32, len(png_data), 22)
        with open(ico_path, "wb") as f:
            f.write(ico_hdr + ico_ent + png_data)
        ver = "1.2.75"
        wn = os.path.join(ROOT, "assets", "whatsnew.json")
        if os.path.isfile(wn):
            try:
                ver = json.load(open(wn, encoding="utf-8")).get("version", ver)
            except Exception:
                pass
        vparts = [int(p) for p in ver.split(".")[:3] if p.isdigit()]
        while len(vparts) < 4:
            vparts.append(0)
        rc_path = os.path.join(B, "app.rc")
        res_path = os.path.join(B, "app.res")
        with open(rc_path, "w", encoding="utf-8") as f:
            f.write(f'''IDI_ICON1 ICON "app.ico"
1 VERSIONINFO
FILEVERSION {vparts[0]},{vparts[1]},{vparts[2]},{vparts[3]}
PRODUCTVERSION {vparts[0]},{vparts[1]},{vparts[2]},{vparts[3]}
BEGIN
  BLOCK "StringFileInfo"
  BEGIN
    BLOCK "040904B0"
    BEGIN
      VALUE "CompanyName", "Stremio Origin"
      VALUE "FileDescription", "Stremio Origin for Windows"
      VALUE "FileVersion", "{ver}"
      VALUE "InternalName", "StremioOrigin"
      VALUE "OriginalFilename", "StremioOrigin.exe"
      VALUE "ProductName", "Stremio Origin"
      VALUE "ProductVersion", "{ver}"
    END
  END
  BLOCK "VarFileInfo"
  BEGIN
    VALUE "Translation", 0x0409, 1200
  END
END
''')
        run([ZIG, "rc", rc_path, res_path])
        res_obj = res_path

    print("== link StremioOrigin.exe", flush=True)
    sdl_lib = os.path.join(SDL_DIR, "lib", "libSDL2.dll.a")
    link_cmd = (
        [ZIG, "c++"] + TARGET + OPT + ["-Wl,--gc-sections", "-Wl,--subsystem,windows", "-o", exe] +
        objs + ([res_obj] if res_obj else []) + [libass, libtp, libz, sdl_lib,
                "-lopengl32", "-lws2_32", "-liphlpapi", "-lpsapi", "-lbcrypt",
                "-lgdi32", "-luser32", "-lshell32", "-lole32", "-ladvapi32", "-lwinmm", "-lm"]
    )
    run(link_cmd)

    # Keep portable folder clean: move debug PDB to build/win/ and drop stray import .lib
    pdb = os.path.join(OUT_DIR, "StremioOrigin.pdb")
    if os.path.isfile(pdb):
        dst_pdb = os.path.join(B, "StremioOrigin.pdb")
        if os.path.exists(dst_pdb):
            os.remove(dst_pdb)
        shutil.move(pdb, dst_pdb)
    for stray in glob.glob(os.path.join(OUT_DIR, "*.lib")):
        os.remove(stray)

    # Copy runtime DLLs & assets into self-contained portable folder
    dlls = [
        os.path.join(SDL_DIR, "bin", "SDL2.dll"),
        os.path.join(CURL_DIR, "bin", "libcurl-x64.dll"),
        os.path.join(MPV_DIR, "libmpv-2.dll"),
    ]
    for d in dlls:
        if os.path.isfile(d):
            shutil.copy2(d, os.path.join(OUT_DIR, os.path.basename(d)))
        else:
            print(f"WARNING: missing runtime DLL {d}", file=sys.stderr)

    dst_assets = os.path.join(OUT_DIR, "assets")
    if os.path.exists(dst_assets):
        shutil.rmtree(dst_assets)
    shutil.copytree(os.path.join(ROOT, "assets"), dst_assets)

    sz = os.path.getsize(exe) / (1024 * 1024)
    print(f"== built {exe} ({sz:.2f} MB)")

    zip_path = os.path.join(ROOT, "dist", "windows", "StremioOrigin-windows-x64.zip")
    print(f"== package {os.path.basename(zip_path)}", flush=True)
    with zipfile.ZipFile(zip_path, "w", compression=zipfile.ZIP_DEFLATED, compresslevel=6) as zf:
        for dp, _, fns in os.walk(OUT_DIR):
            for fn in sorted(fns):
                full = os.path.join(dp, fn)
                arc = os.path.join("StremioOrigin", os.path.relpath(full, OUT_DIR))
                zf.write(full, arc)
    zsz = os.path.getsize(zip_path) / (1024 * 1024)
    print(f"== packaged {zip_path} ({zsz:.2f} MB)")


def main():
    ensure_keys()
    libtp, libass, libz = build_third_party()
    build_app(libtp, libass, libz)


if __name__ == "__main__":
    main()
