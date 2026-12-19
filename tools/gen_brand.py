#!/usr/bin/env python3
"""Generate crisp, optically centered Stremio Origin brand PNG assets (zero external dependencies).
Uses 4x supersampled signed-distance-field (SDF) anti-aliasing to produce sharp, modern
medallion + orbital aperture + rounded play-prism marks across all webOS & in-app sizes:

  assets/logo.png          512x512 RGBA   Master emblem
  assets/splashicon.png    400x400 RGBA   In-app splash mark
  assets/icon.png          256x256 RGBA   Settings / About / Guide icon
  pkg/icon.png              80x80  RGBA   webOS launcher small tile
  pkg/largeIcon.png        130x130 RGBA   webOS launcher large tile
  pkg/imageForRecents.png  400x350 RGBA   webOS recents switcher mark
  pkg/bgImage.png         1920x1080 RGB   webOS launch backdrop with centered emblem
"""
import math
import os
import struct
import zlib

ROOT = os.path.abspath(os.path.join(os.path.dirname(__file__), ".."))


def write_png(path, w, h, data, rgba=True):
    def chunk(tag, payload):
        c = tag + payload
        return struct.pack(">I", len(payload)) + c + struct.pack(">I", zlib.crc32(c) & 0xFFFFFFFF)

    stride = w * (4 if rgba else 3)
    raw = bytearray()
    for y in range(h):
        raw.append(0)
        start = y * stride
        raw.extend(data[start : start + stride])
    ct = 6 if rgba else 2
    ihdr = struct.pack(">IIBBBBB", w, h, 8, ct, 0, 0, 0)
    out = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw), 6)) + chunk(b"IEND", b"")
    os.makedirs(os.path.dirname(path), exist_ok=True)
    with open(path, "wb") as f:
        f.write(out)
    print(f"wrote {os.path.relpath(path, ROOT)} ({w}x{h}, {'RGBA' if rgba else 'RGB'}, {len(out)//1024} KB)")


def clamp(x, lo=0.0, hi=1.0):
    return lo if x < lo else hi if x > hi else x


def lerp(a, b, t):
    return a + (b - a) * t


def smoothstep(edge0, edge1, x):
    t = clamp((x - edge0) / (edge1 - edge0))
    return t * t * (3.0 - 2.0 * t)


def sd_rounded_triangle(px, py, ax, ay, bx, by, cx, cy, r):
    """Exact distance to a rounded triangle (centered play prism)."""
    # Edges
    e0x, e0y = bx - ax, by - ay
    e1x, e1y = cx - bx, cy - by
    e2x, e2y = ax - cx, ay - cy
    v0x, v0y = px - ax, py - ay
    v1x, v1y = px - bx, py - by
    v2x, v2y = px - cx, py - cy

    def proj(vx, vy, ex, ey):
        t = clamp((vx * ex + vy * ey) / (ex * ex + ey * ey))
        return vx - ex * t, vy - ey * t

    p0x, p0y = proj(v0x, v0y, e0x, e0y)
    p1x, p1y = proj(v1x, v1y, e1x, e1y)
    p2x, p2y = proj(v2x, v2y, e2x, e2y)

    s = 1.0 if (e0x * e2y - e0y * e2x) >= 0 else -1.0
    d2 = min(p0x * p0x + p0y * p0y, p1x * p1x + p1y * p1y, p2x * p2x + p2y * p2y)
    c0 = s * (v0x * e0y - v0y * e0x)
    c1 = s * (v1x * e1y - v1y * e1x)
    c2 = s * (v2x * e2y - v2y * e2x)
    inside = min(c0, c1, c2)
    dist = math.sqrt(d2) * (-1.0 if inside >= 0.0 else 1.0)
    return dist - r


def blend(dst_r, dst_g, dst_b, dst_a, sr, sg, sb, sa):
    out_a = sa + dst_a * (1.0 - sa)
    if out_a <= 1e-6:
        return 0.0, 0.0, 0.0, 0.0
    out_r = (sr * sa + dst_r * dst_a * (1.0 - sa)) / out_a
    out_g = (sg * sa + dst_g * dst_a * (1.0 - sa)) / out_a
    out_b = (sb * sa + dst_b * dst_a * (1.0 - sa)) / out_a
    return out_r, out_g, out_b, out_a


def sample_emblem(u, v):
    """Sample normalized emblem coords (u,v in [-1, 1], center at (0,0)).
    Design: crisp dark-violet-to-royal-indigo medallion, subtle orbital aperture arc
    evoking 'Origin', specular glass highlight, hairline inner rim, and optically
    centered rounded play prism with soft drop shadow."""
    r = math.hypot(u, v)
    aa = 0.008

    cr, cg, cb, ca = 0.0, 0.0, 0.0, 0.0

    # Soft ambient outer halo (subtle, stays inside canvas)
    if r < 0.99:
        halo = smoothstep(0.98, 0.78, r) * 0.24
        cr, cg, cb, ca = blend(cr, cg, cb, ca, 0.56, 0.38, 1.0, halo)

    # Outer precision medallion circle (R = 0.84)
    med_r = 0.84
    d_med = r - med_r
    med_cov = clamp(0.5 - d_med / (aa * 1.4))
    if med_cov > 0.0:
        # Diagonal rich gradient: electric violet (top-left) -> deep indigo (bottom-right)
        gt = clamp((u * 0.52 + v * 0.62 + 0.78) * 0.64)
        mr = lerp(0.53, 0.16, gt)
        mg = lerp(0.37, 0.08, gt)
        mb = lerp(0.98, 0.58, gt)

        # Subtle warm-lavender inner core glow behind play prism
        core = math.exp(-((u + 0.08) ** 2 + (v + 0.16) ** 2) * 2.8) * 0.26
        mr = clamp(mr + core * 0.55)
        mg = clamp(mg + core * 0.35)
        mb = clamp(mb + core * 0.90)

        # Top glass specular sheen (liquid glass feel)
        if v < 0.15:
            sheen = smoothstep(0.15, -0.82, v) * smoothstep(0.84, 0.18, abs(u) * 0.95) * 0.17
            mr = clamp(mr + sheen)
            mg = clamp(mg + sheen * 0.96)
            mb = clamp(mb + sheen)

        # Bottom crisp bounce light for 3D depth
        bounce = math.exp(-((u - 0.15) ** 2 + (v - 0.72) ** 2) * 5.2) * 0.14
        mr = clamp(mr + bounce * 0.60)
        mg = clamp(mg + bounce * 0.38)
        mb = clamp(mb + bounce * 1.00)

        # Crisp inner bevel hairline rim
        rim = math.exp(-((d_med + 0.018) / 0.016) ** 2) * 0.34
        rim_top = smoothstep(0.65, -0.75, v) * 0.55 + 0.45
        mr = clamp(mr + rim * rim_top)
        mg = clamp(mg + rim * rim_top)
        mb = clamp(mb + rim * rim_top)

        cr, cg, cb, ca = blend(cr, cg, cb, ca, mr, mg, mb, med_cov)

    # Signature "Origin" orbital aperture arc (subtle glowing crescent inside medallion edge)
    ang = math.atan2(v, u)  # -pi..pi
    arc_r = 0.675
    d_arc = abs(r - arc_r) - 0.019
    # Smooth open arc sweeping ~250 deg leaving an iconic horizon gap at lower-left/right
    ang_wrap = (ang + 2.35 + math.pi) % (2.0 * math.pi) - math.pi
    arc_fade = smoothstep(2.28, 1.85, abs(ang_wrap))
    arc_cov = clamp(0.5 - d_arc / (aa * 1.3)) * arc_fade * 0.72
    if arc_cov > 0.0:
        cr, cg, cb, ca = blend(cr, cg, cb, ca, 0.86, 0.80, 1.0, arc_cov)

    # Optically centered rounded play prism (shifted slightly +X for visual center of mass)
    ax, ay = -0.185, -0.345
    bx, by = -0.185, 0.345
    cx, cy = 0.385, 0.0
    pr = 0.068

    # Soft shadow under play prism
    d_sh = sd_rounded_triangle(u - 0.01, v - 0.045, ax, ay, bx, by, cx, cy, pr)
    sh_a = smoothstep(0.11, -0.02, d_sh) * 0.30 * med_cov
    if sh_a > 0.0:
        cr, cg, cb, ca = blend(cr, cg, cb, ca, 0.04, 0.02, 0.14, sh_a)

    # Crisp white-to-lavender play prism
    d_pl = sd_rounded_triangle(u, v, ax, ay, bx, by, cx, cy, pr)
    pl_cov = clamp(0.5 - d_pl / (aa * 1.15))
    if pl_cov > 0.0:
        pt = clamp((v + 0.35) / 0.72)
        pr_c = lerp(1.00, 0.93, pt)
        pg_c = lerp(1.00, 0.91, pt)
        pb_c = lerp(1.00, 0.99, pt)
        cr, cg, cb, ca = blend(cr, cg, cb, ca, pr_c, pg_c, pb_c, pl_cov)

    return cr, cg, cb, ca


def render_icon(w, h, scale=0.98, y_off=0.0, ss=2):
    out = bytearray(w * h * 4)
    min_dim = min(w, h)
    inv_ss = 1.0 / (ss * ss)
    idx = 0
    for y in range(h):
        for x in range(w):
            sr = sg = sb = sa = 0.0
            for sy in range(ss):
                py = y + (sy + 0.5) / ss
                v = ((py - h * 0.5) / (min_dim * 0.5)) / scale - y_off
                for sx in range(ss):
                    px = x + (sx + 0.5) / ss
                    u = ((px - w * 0.5) / (min_dim * 0.5)) / scale
                    r, g, b, a = sample_emblem(u, v)
                    # Premultiplied accumulation for clean alpha AA
                    sr += r * a
                    sg += g * a
                    sb += b * a
                    sa += a
            sr *= inv_ss
            sg *= inv_ss
            sb *= inv_ss
            sa *= inv_ss
            if sa > 1e-6:
                r = clamp(sr / sa)
                g = clamp(sg / sa)
                b = clamp(sb / sa)
            else:
                r = g = b = 0.0
            out[idx] = int(r * 255.0 + 0.5)
            out[idx + 1] = int(g * 255.0 + 0.5)
            out[idx + 2] = int(b * 255.0 + 0.5)
            out[idx + 3] = int(clamp(sa) * 255.0 + 0.5)
            idx += 4
    return out


def render_bg_image(w=1920, h=1080):
    """Render sleek obsidian-violet 1920x1080 launcher backdrop with centered emblem."""
    out = bytearray(w * h * 3)
    em_sz = 460
    em_buf = render_icon(em_sz, em_sz, scale=0.98, y_off=0.0, ss=2)
    ex0 = (w - em_sz) // 2
    ey0 = (h - em_sz) // 2 - 20

    # Fast analytical gradient + corner glows matching assets/splashbg.jpg & splash.c
    for y in range(h):
        ny = y / float(h)
        row_i = y * w * 3
        for x in range(w):
            nx = x / float(w)
            # Base dark obsidian
            r, g, b = 0.047, 0.043, 0.067
            # Top-left soft violet glow
            d1 = (nx - 0.14) ** 2 * 2.2 + (ny - 0.12) ** 2 * 1.9
            g1 = math.exp(-d1 * 3.2) * 0.42
            # Bottom-right indigo glow
            d2 = (nx - 0.88) ** 2 * 2.4 + (ny - 0.86) ** 2 * 2.1
            g2 = math.exp(-d2 * 3.0) * 0.36
            # Center soft halo behind emblem
            dc = (nx - 0.5) ** 2 * 4.5 + (ny - 0.48) ** 2 * 2.6
            gc = math.exp(-dc * 5.2) * 0.22
            r += g1 * 0.45 + g2 * 0.34 + gc * 0.48
            g += g1 * 0.24 + g2 * 0.16 + gc * 0.30
            b += g1 * 0.90 + g2 * 0.84 + gc * 0.95

            if ex0 <= x < ex0 + em_sz and ey0 <= y < ey0 + em_sz:
                ei = ((y - ey0) * em_sz + (x - ex0)) * 4
                ea = em_buf[ei + 3] / 255.0
                if ea > 0.0:
                    er = em_buf[ei] / 255.0
                    eg = em_buf[ei + 1] / 255.0
                    eb = em_buf[ei + 2] / 255.0
                    r = er * ea + r * (1.0 - ea)
                    g = eg * ea + g * (1.0 - ea)
                    b = eb * ea + b * (1.0 - ea)

            pi = row_i + x * 3
            out[pi] = int(clamp(r) * 255.0 + 0.5)
            out[pi + 1] = int(clamp(g) * 255.0 + 0.5)
            out[pi + 2] = int(clamp(b) * 255.0 + 0.5)
    return out


def main():
    write_png(os.path.join(ROOT, "assets", "logo.png"), 512, 512, render_icon(512, 512, scale=0.98, ss=2))
    write_png(os.path.join(ROOT, "assets", "splashicon.png"), 400, 400, render_icon(400, 400, scale=0.98, ss=2))
    write_png(os.path.join(ROOT, "assets", "icon.png"), 256, 256, render_icon(256, 256, scale=0.98, ss=3))
    write_png(os.path.join(ROOT, "pkg", "icon.png"), 80, 80, render_icon(80, 80, scale=0.96, ss=4))
    write_png(os.path.join(ROOT, "pkg", "largeIcon.png"), 130, 130, render_icon(130, 130, scale=0.96, ss=4))
    write_png(os.path.join(ROOT, "pkg", "imageForRecents.png"), 400, 350, render_icon(400, 350, scale=0.90, ss=2))
    write_png(os.path.join(ROOT, "pkg", "bgImage.png"), 1920, 1080, render_bg_image(1920, 1080), rgba=False)


if __name__ == "__main__":
    main()
