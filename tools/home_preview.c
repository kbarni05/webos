/* Fast desktop Home layout preview & automated 1920x1080 geometry verifier.
 * Zero external dependencies — compiles in <0.3s with zig cc / gcc / clang directly
 * against the real src/ui/flex.h, src/screens/home_layouts.h, and src/screens/home_tokens.c.
 *
 * Usage:
 *   home_preview --audit                Run bounds/overlap/RTL checks on all 5 layouts
 *   home_preview --html <out.html>      Generate interactive 1920x1080 HTML5 live preview */
#define SB_HOME_PREVIEW_ONLY 1
#include "screens/home_layouts.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CW 1920.0f
#define CH 1080.0f

static int g_fails = 0;

static void check(int cond, const char *ly, const char *msg) {
  if (!cond) {
    g_fails++;
    fprintf(stderr, "[FAIL] %s: %s\n", ly, msg);
  }
}

static int rects_overlap(FxRect a, FxRect b) {
  return a.x < b.x + b.w - 0.5f && a.x + a.w > b.x + 0.5f &&
         a.y < b.y + b.h - 0.5f && a.y + a.h > b.y + 0.5f;
}

static int inside_canvas(FxRect r) {
  return r.x >= -0.5f && r.y >= -0.5f && r.x + r.w <= CW + 0.5f && r.y + r.h <= CH + 0.5f;
}

static void audit_all(void) {
  int n = 0;
  const LayoutTokens *list = home_curated_list(&n);
  check(n == HL_CURATED_COUNT, "tokens", "curated count must equal HL_CURATED_COUNT");

  for (int i = 0; i < n; i++) {
    const LayoutTokens *t = &list[i];
    check(t->name && t->name[0], t->name, "missing name");
    check(t->storeVal && t->storeVal[0], t->name, "missing storeVal");
    check(home_layout_valid(t->id), t->name, "id not valid");
    check(t->posterW > 100 && t->posterH > 100, t->name, "poster size too small");
    check(t->wideW > 150 && t->wideH > 100, t->name, "wide size too small");
    check(t->sideMargin >= 36 && t->sideMargin <= 120, t->name, "sideMargin outside TV safe range");
    check(t->rowsTop >= 96 && t->rowsTop < CH - 200, t->name, "rowsTop outside viewport");
    check(t->scrimTopAlpha >= 0.5f, t->name, "top scrim too weak for bright backdrops");
    check(t->scrimLeftAlpha >= 0.85f, t->name, "left scrim too weak for bright backdrops");
    check(t->scaleMax >= 100 && t->scaleMax <= 130, t->name, "scaleMax out of range");

    if (t->id == LY_SPATIAL) {
      check(!t->usesLiquidGlass, t->name, "Spatial should use calm matte DS surfaces (no full-screen blur FBO)");
      SpatialGeom gl = home_spatial_geom(CW, CH, 0);
      SpatialGeom gr = home_spatial_geom(CW, CH, 1);
      check(inside_canvas(gl.mainPane) && inside_canvas(gl.side), t->name, "LTR panes outside canvas");
      check(inside_canvas(gl.featPanel) && inside_canvas(gl.cwPanel), t->name, "LTR companion panels outside canvas");
      check(inside_canvas(gl.hero) && inside_canvas(gl.shelfCards), t->name, "LTR main panels outside canvas");
      check(!rects_overlap(gl.mainPane, gl.side), t->name, "LTR main & companion overlap");
      check(!rects_overlap(gl.featPanel, gl.cwPanel), t->name, "LTR feat & CW overlap");
      check(!rects_overlap(gl.hero, gl.shelfCards), t->name, "LTR hero & shelf overlap");
      check(gl.mainPane.x < gl.side.x, t->name, "LTR main pane should be on the left");
      check(gr.mainPane.x > gr.side.x, t->name, "RTL main pane should mirror to the right");
      check(4.0f * gl.cardW + 3.0f * gl.cardGap <= gl.main.w + 0.5f, t->name, "4 Spatial shelf cards exceed main width");
      check(gl.shelfCards.y + gl.cardH <= CH, t->name, "Spatial shelf cards clipped at bottom");
      check(inside_canvas(gr.mainPane) && inside_canvas(gr.side), t->name, "RTL panes outside canvas");
      check(!rects_overlap(gr.mainPane, gr.side), t->name, "RTL main & companion overlap");
    }
    if (t->id == LY_MARQUEE) {
      SpotlightGeom sg = home_spotlight_geom(CW, CH);
      float ratio = t->posterW / t->posterH;
      check(ratio >= 0.64f && ratio <= 0.69f, t->name, "Spotlight poster ratio must be 2:3 (fit=0 stretches otherwise)");
      check(inside_canvas(sg.stage) && inside_canvas(sg.dock), t->name, "Spotlight stage/dock outside canvas");
      check(!rects_overlap(sg.stage, sg.dock), t->name, "Spotlight stage overlaps dock");
      check((float)sg.visCount * sg.cardW + (float)(sg.visCount - 1) * sg.cardGap <= sg.cards.w + 0.5f, t->name, "Spotlight dock cards exceed dock width");
    }
    if (t->id == LY_CINEMA) {
      SplitGeom gl = home_split_geom(CW, CH, 0);
      SplitGeom gr = home_split_geom(CW, CH, 1);
      /* Verify dynamic Home Size 115% strip top (ci_base(1.15) - 28 = 726.35) never overlaps art pane */
      SplitGeom g115 = home_split_geom_at(CW, CH, 726.35f, 0);
      check(inside_canvas(gl.info) && inside_canvas(gl.art) && inside_canvas(gl.strip), t->name, "Split panes outside canvas");
      check(!rects_overlap(gl.info, gl.art), t->name, "Split info overlaps art");
      check(!rects_overlap(gl.art, gl.strip), t->name, "Split art overlaps strip");
      check(!rects_overlap(g115.art, g115.strip), t->name, "Split 115% art overlaps strip");
      check(gl.info.x < gl.art.x && gr.info.x > gr.art.x, t->name, "Split RTL mirroring broken");
      check(gl.strip.y + gl.wideH <= CH, t->name, "Split strip exceeds canvas height");
    }
    if (t->id == LY_GALLERY) {
      ShowcaseGeom sg = home_showcase_geom(CW, CH);
      check(inside_canvas(sg.tabs) && inside_canvas(sg.stage) && inside_canvas(sg.caption), t->name, "Showcase regions outside canvas");
      check(!rects_overlap(sg.tabs, sg.stage), t->name, "Showcase tabs overlap stage");
      check(!rects_overlap(sg.stage, sg.caption), t->name, "Showcase stage overlaps caption");
      check(sg.caption.y + 150.0f <= CH, t->name, "Showcase caption lacks bottom breathing room");
    }
  }
  printf("home_preview audit: %d layouts checked, %d failed\n", n, g_fails);
}

static void write_html(const char *path) {
  FILE *f = fopen(path, "w");
  if (!f) { fprintf(stderr, "cannot open %s\n", path); g_fails++; return; }
  int n = 0;
  const LayoutTokens *list = home_curated_list(&n);
  SpatialGeom spg = home_spatial_geom(CW, CH, 0);
  SpotlightGeom slg = home_spotlight_geom(CW, CH);
  SplitGeom splt = home_split_geom(CW, CH, 0);
  ShowcaseGeom shw = home_showcase_geom(CW, CH);

  fprintf(f,
    "<!doctype html><html lang='en'><head><meta charset='utf-8'/>"
    "<title>Stremio Origin — Neutral DS + Clay v0.14 Layouts</title>"
    "<style>"
    "*{box-sizing:border-box;margin:0;padding:0;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Inter,sans-serif}"
    "body{background:#09090b;color:#f4f4f5;display:flex;flex-direction:column;align-items:center;padding:18px;gap:14px}"
    ".bar{display:flex;gap:8px;flex-wrap:wrap;align-items:center;background:#121216;padding:10px 14px;border-radius:12px;border:1px solid #ffffff16}"
    ".bar button,.bar select{background:#1a1a20;color:#f4f4f5;border:1px solid #ffffff1a;border-radius:999px;padding:7px 14px;font-weight:600;cursor:pointer;font-size:13px}"
    ".bar button.on{background:#f4f4f5;color:#09090b;border-color:#f4f4f5}"
    ".grid5{display:grid;grid-template-columns:repeat(auto-fit,minmax(420px,1fr));gap:16px;width:min(96vw,1440px)}"
    ".mini{background:#121216;border:1px solid #ffffff16;border-radius:12px;padding:10px}"
    ".mini h3{font-size:14px;font-weight:600;margin-bottom:8px;color:#f4f4f5;display:flex;justify-content:space-between}"
    ".wrap{width:100%%;aspect-ratio:16/9;position:relative;border-radius:10px;overflow:hidden;border:1px solid #ffffff16}"
    ".wrap-lg{width:min(96vw,1280px)}"
    ".stage{width:1920px;height:1080px;transform-origin:top left;position:relative;overflow:hidden;background:#09090b}"
    ".bg-dark{background:linear-gradient(125deg,#1d232b 0%%,#14161a 48%%,#09090b 100%%)}"
    ".bg-bright{background:linear-gradient(135deg,#e4e8ee 0%%,#cfd6df 52%%,#bdc6d2 100%%)}"
    ".topnav{position:absolute;top:24px;left:48px;right:48px;display:flex;justify-content:space-between;align-items:center;z-index:20}"
    ".pill{background:rgba(18,18,22,.82);border:1px solid rgba(255,255,255,.12);border-radius:999px;padding:12px 26px;font-size:21px;font-weight:600;color:#e4e4e7}"
    ".pill.act{background:#f4f4f5;color:#09090b;border-color:#f4f4f5}"
    ".panel{background:rgba(18,18,22,.94);border:1px solid rgba(255,255,255,.10)}"
    ".card{position:absolute;background:linear-gradient(160deg,#272a30,#141519);border:1px solid rgba(255,255,255,.08);overflow:hidden}"
    ".card .scrim{position:absolute;inset:0;background:linear-gradient(to top,rgba(9,9,11,.90) 0%%,rgba(9,9,11,.25) 45%%,transparent 100%%)}"
    ".cta{display:inline-flex;align-items:center;gap:10px;border-radius:999px;padding:13px 26px;font-size:20px;font-weight:600}"
    ".cta-sec{background:#1c1c21;color:#f4f4f5;border:1px solid rgba(255,255,255,.18)}"
    "</style></head><body>"
    "<div class='bar' id='controls'></div>"
    "<div id='view'></div>"
    "<script>\n"
  );
  fprintf(f, "const TOKENS = [\n");
  for (int i = 0; i < n; i++) {
    const LayoutTokens *t = &list[i];
    fprintf(f,
      "  {id:%d,name:'%s',val:'%s',rowsTop:%.1f,sideMargin:%.1f,cardGap:%.1f,posterW:%.1f,posterH:%.1f,wideW:%.1f,wideH:%.1f,cardRadius:%.1f,heroRadius:%.1f,panelRadius:%.1f,titlePx:%.1f,pageBg:'#%06x'},\n",
      t->id, t->name, t->storeVal, t->rowsTop, t->sideMargin, t->cardGap, t->posterW, t->posterH, t->wideW, t->wideH, t->cardRadius, t->heroRadius, t->panelRadius, t->titlePx, t->pageBg);
  }
  fprintf(f, "];\n");
  fprintf(f,
    "const SP={mp:{x:%.1f,y:%.1f,w:%.1f,h:%.1f},hero:{x:%.1f,y:%.1f,w:%.1f,h:%.1f},sh:{y:%.1f},sc:{x:%.1f,y:%.1f,w:%.1f,h:%.1f},sd:{x:%.1f,w:%.1f},ft:{y:%.1f,h:%.1f},cw:{y:%.1f,h:%.1f}};\n"
    "const SL={dock:{x:%.1f,y:%.1f,w:%.1f,h:%.1f},hdr:{y:%.1f},cards:{x:%.1f,y:%.1f,w:%.1f,h:%.1f},cw:%.1f,ch:%.1f,gap:%.1f};\n"
    "const PT={info:{x:%.1f,y:%.1f,w:%.1f,h:%.1f},art:{x:%.1f,y:%.1f,w:%.1f,h:%.1f},hdr:{y:%.1f},strip:{x:%.1f,y:%.1f,w:%.1f,h:%.1f},ww:%.1f,wh:%.1f,gap:%.1f};\n"
    "const SH={tabs:{y:%.1f},cy:%.1f,cw:%.1f,ch:%.1f,cap:{y:%.1f}};\n",
    spg.mainPane.x, spg.mainPane.y, spg.mainPane.w, spg.mainPane.h, spg.hero.x, spg.hero.y, spg.hero.w, spg.hero.h, spg.shelfHeader.y, spg.shelfCards.x, spg.shelfCards.y, spg.cardW, spg.cardH, spg.side.x, spg.side.w, spg.featPanel.y, spg.featPanel.h, spg.cwPanel.y, spg.cwPanel.h,
    slg.dock.x, slg.dock.y, slg.dock.w, slg.dock.h, slg.header.y, slg.cards.x, slg.cards.y, slg.cards.w, slg.cards.h, slg.cardW, slg.cardH, slg.cardGap,
    splt.info.x, splt.info.y, splt.info.w, splt.info.h, splt.art.x, splt.art.y, splt.art.w, splt.art.h, splt.stripHeader.y, splt.strip.x, splt.strip.y, splt.strip.w, splt.strip.h, splt.wideW, splt.wideH, splt.gap,
    shw.tabs.y, shw.centerY, shw.centerW, shw.centerH, shw.caption.y
  );
  fprintf(f,
    "let mode='all',cur=0,rtl=false,bright=false,acc='#7c6cff';\n"
    "const T=['Across the Horizon','Glass Citadel','Night Runner','Echoes of Dawn','Solstice','Velvet Signal'];\n"
    "function buildBar(){\n"
    "  const b=document.getElementById('controls'); b.innerHTML='';\n"
    "  const a=document.createElement('button');a.textContent='Compare All 5';if(mode==='all')a.className='on';a.onclick=()=>{mode='all';render();};b.appendChild(a);\n"
    "  TOKENS.forEach((t,i)=>{const bt=document.createElement('button');bt.textContent=t.name;if(mode==='one'&&i===cur)bt.className='on';bt.onclick=()=>{mode='one';cur=i;render();};b.appendChild(bt);});\n"
    "  const r=document.createElement('button');r.textContent=rtl?'RTL: ON':'RTL: OFF';if(rtl)r.className='on';r.onclick=()=>{rtl=!rtl;render();};b.appendChild(r);\n"
    "  const br=document.createElement('button');br.textContent=bright?'Bright BG':'Dark BG';if(bright)br.className='on';br.onclick=()=>{bright=!bright;render();};b.appendChild(br);\n"
    "  const s=document.createElement('select');[['#7c6cff','Indigo'],['#10b981','Emerald'],['#f59e0b','Amber'],['#f43f5e','Rose'],['#38bdf8','Sky']].forEach(([c,n])=>{const o=document.createElement('option');o.value=c;o.textContent=n;if(c===acc)o.selected=true;s.appendChild(o);});s.onchange=()=>{acc=s.value;render();};b.appendChild(s);\n"
    "}\n"
    "function stageHTML(t){\n"
    "  let h=`<div style='position:absolute;inset:0;background:linear-gradient(to bottom,rgba(9,9,11,.74) 0px,transparent 175px)'></div>`;\n"
    "  h+=`<div class='topnav'><div class='pill'>Search</div><div style='display:flex;gap:10px'><div class='pill'>Discover</div><div class='pill act'>Home</div><div class='pill'>Library</div></div><div class='pill'>23:10</div></div>`;\n"
    "  if(t.id===4){\n"
    "    const mx=rtl?1920-SP.mp.x-SP.mp.w:SP.mp.x, sx=rtl?1920-SP.sd.x-SP.sd.w:SP.sd.x, hx=rtl?1920-SP.hero.x-SP.hero.w:SP.hero.x;\n"
    "    h+=`<div class='panel' style='position:absolute;left:${mx}px;top:${SP.mp.y}px;width:${SP.mp.w}px;height:${SP.mp.h}px;border-radius:18px'></div>`;\n"
    "    h+=`<div style='position:absolute;left:${hx}px;top:${SP.hero.y}px;width:${SP.hero.w}px;height:${SP.hero.h}px;border-radius:14px;background:linear-gradient(125deg,#181a20 0%%,#2e3642 100%%);border:1px solid #ffffff16;overflow:hidden'>`;\n"
    "    h+=`<div style='position:absolute;left:36px;top:30px;font-size:15px;font-weight:600;letter-spacing:1px;color:#a1a1aa'>TRENDING NOW</div>`;\n"
    "    h+=`<div style='position:absolute;left:36px;top:150px;font-size:48px;font-weight:700;letter-spacing:-1px'>Across the Horizon</div>`;\n"
    "    h+=`<div style='position:absolute;left:36px;top:216px;width:620px;font-size:20px;color:#d4d4d8;line-height:1.45'>Clay v0.14 matte obsidian layout with quiet typography and artwork-first cards.</div>`;\n"
    "    h+=`<div style='position:absolute;left:36px;bottom:32px;display:flex;gap:12px;align-items:center'><div class='cta' style='background:#f4f4f5;color:#09090b'>&#9654; Watch</div><div class='cta cta-sec'>Details</div><div style='width:48px;height:48px;border-radius:50%%;background:#1c1c21;border:1px solid #ffffff26;display:grid;place-items:center;font-weight:800'>&middot;&middot;&middot;</div></div></div>`;\n"
    "    h+=`<div style='position:absolute;left:${rtl?1920-SP.sc.x-1270:SP.sc.x}px;top:${SP.sh.y}px;font-size:24px;font-weight:600'>Recommended</div>`;\n"
    "    for(let i=0;i<4;i++){const rx=SP.sc.x+i*(SP.sc.w+20), x=rtl?1920-rx-SP.sc.w:rx;const ah=SP.sc.h-54;h+=`<div style='position:absolute;left:${x}px;top:${SP.sc.y}px;width:${SP.sc.w}px;height:${SP.sc.h}px'><div class='card' style='left:0;top:0;width:${SP.sc.w}px;height:${ah}px;border-radius:14px;border:${i===0?'2.5px solid #f4f4f5':'1px solid #ffffff12'}'></div><div style='position:absolute;left:0;top:${ah+10}px;font-size:17px;font-weight:600;color:${i===0?'#f4f4f5':'#a1a1aa'}'>${T[i]}</div><div style='position:absolute;left:0;top:${ah+33}px;font-size:14px;color:#71717a'>2025 &middot; 2h 14m</div></div>`;}\n"
    "    h+=`<div class='panel' style='position:absolute;left:${sx}px;top:${SP.ft.y}px;width:${SP.sd.w}px;height:${SP.ft.h}px;border-radius:18px;padding:20px'><div style='font-size:20px;font-weight:600;margin-bottom:14px'>Trending Now</div>`;\n"
    "    for(let i=0;i<2;i++) h+=`<div style='position:relative;height:158px;border-radius:12px;background:linear-gradient(135deg,#2a2e36,#16181c);margin-bottom:14px;border:1px solid #ffffff12'><div style='position:absolute;left:14px;bottom:14px;font-weight:600;font-size:17px'>${T[i+1]}</div></div>`;\n"
    "    h+=`</div><div class='panel' style='position:absolute;left:${sx}px;top:${SP.cw.y}px;width:${SP.sd.w}px;height:${SP.cw.h}px;border-radius:18px;padding:18px 16px;overflow:hidden'><div style='font-size:20px;font-weight:600;margin-bottom:10px;padding-left:6px'>Continue Watching</div>`;\n"
    "    for(let i=0;i<5;i++) h+=`<div style='display:flex;align-items:center;gap:12px;height:74px;padding:0 10px;border-radius:12px;background:${i===0?'#222229':'transparent'};margin-bottom:8px;border:${i===0?'1.5px solid #f4f4f5':'1px solid transparent'}'><div style='width:42px;height:62px;border-radius:8px;background:#27272a'></div><div style='flex:1'><div style='font-weight:600;font-size:17px'>${T[i]}</div><div style='font-size:14px;color:#a1a1aa'>S1 E${i+2} &middot; 22m left</div><div style='height:3px;border-radius:2px;background:#ffffff24;margin-top:6px'><div style='width:${30+i*14}%%;height:3px;border-radius:2px;background:#f4f4f5'></div></div></div></div>`;\n"
    "    h+=`</div>`;\n"
    "  } else if(t.id===5){\n"
    "    h+=`<div style='position:absolute;inset:0;background:linear-gradient(to bottom,rgba(9,9,11,.78) 0%%,rgba(9,9,11,.96) 72%%,#09090b 100%%)'></div>`;\n"
    "    h+=`<div style='position:absolute;left:260px;right:260px;top:175px;text-align:center'>`;\n"
    "    h+=`<div style='font-size:15px;font-weight:600;letter-spacing:1.4px;color:#71717a;margin-bottom:16px'>FEATURED &middot; COMPACT</div>`;\n"
    "    h+=`<div style='font-size:68px;font-weight:700;letter-spacing:-1.4px'>Across the Horizon</div>`;\n"
    "    h+=`<div style='font-size:22px;color:#a1a1aa;margin:14px 0 18px'>2025 &middot; 2h 14m &middot; IMDb 8.4</div>`;\n"
    "    h+=`<div style='max-width:780px;margin:0 auto 24px;font-size:21px;color:#d4d4d8;line-height:1.45'>Centered matte stage above an open divider and a clean 7-poster 2:3 dock.</div>`;\n"
    "    h+=`<div style='display:inline-flex;gap:14px'><div class='cta' style='background:#f4f4f5;color:#09090b'>&#9654; Play</div><div class='cta cta-sec'>Details</div></div></div>`;\n"
    "    h+=`<div style='position:absolute;left:${SL.dock.x}px;top:${SL.dock.y}px;width:${SL.dock.w}px;border-top:1px solid #ffffff16;padding-top:18px'>`;\n"
    "    h+=`<div style='display:flex;justify-content:space-between;font-size:24px;font-weight:600;margin-bottom:16px'><span>Popular Movies</span><span style='font-size:16px;color:#71717a'>1 / 20</span></div>`;\n"
    "    const vis=7, cw=SL.cw, ch=309, sw=vis*cw+(vis-1)*SL.gap, sx=(SL.dock.w-sw)/2;\n"
    "    for(let i=0;i<vis;i++){const x=sx+i*(cw+SL.gap);h+=`<div class='card' style='left:${x}px;top:62px;width:${cw}px;height:${ch}px;border-radius:12px;border:${i===3?'2.5px solid #f4f4f5':'1px solid #ffffff12'}'><div class='scrim'></div><div style='position:absolute;left:10px;top:10px;background:#09090bd8;padding:3px 9px;border-radius:6px;font-size:14px;font-weight:600;color:#e4e4e7'>${i+1}</div><div style='position:absolute;left:14px;bottom:14px;font-size:17px;font-weight:600'>${T[i%%6]}</div></div>`;}\n"
    "    h+=`</div>`;\n"
    "  } else if(t.id===1){\n"
    "    h+=`<div style='position:absolute;inset:0;background:#09090b'></div>`;\n"
    "    const ix=rtl?1920-PT.info.x-PT.info.w:PT.info.x, ax=rtl?1920-PT.art.x-PT.art.w:PT.art.x;\n"
    "    h+=`<div style='position:absolute;left:${ix}px;top:${PT.info.y}px;width:${PT.info.w}px;height:${PT.info.h}px;padding:34px 20px'>`;\n"
    "    h+=`<div style='font-size:15px;font-weight:600;letter-spacing:1.2px;color:#71717a;margin-bottom:18px'>FEATURED</div>`;\n"
    "    h+=`<div style='font-size:58px;font-weight:700;line-height:1.05;margin-bottom:16px'>Across the Horizon</div>`;\n"
    "    h+=`<div style='font-size:21px;color:#a1a1aa;padding-bottom:18px;border-bottom:1px solid #ffffff16;margin-bottom:18px'>2025 &middot; 2h 14m &middot; IMDb 8.4</div>`;\n"
    "    h+=`<div style='font-size:21px;color:#d4d4d8;line-height:1.5'>Borderless editorial column on pure obsidian with unobstructed artwork right.</div>`;\n"
    "    h+=`<div style='position:absolute;bottom:34px;display:flex;gap:14px'><div class='cta' style='background:#f4f4f5;color:#09090b'>&#9654; Play</div><div class='cta cta-sec'>Details</div></div></div>`;\n"
    "    h+=`<div style='position:absolute;left:${ax}px;top:${PT.art.y}px;width:${PT.art.w}px;height:${PT.art.h}px;border-radius:16px;background:linear-gradient(135deg,#2c3542 0%%,#1b2028 50%%,#121418 100%%);border:1px solid #ffffff24'><div style='position:absolute;left:24px;bottom:20px;font-size:16px;color:#a1a1aa'>Unobstructed Artwork / Trailer Viewport</div></div>`;\n"
    "    h+=`<div style='position:absolute;left:48px;top:${PT.hdr.y}px;font-size:24px;font-weight:600'>Popular Movies</div>`;\n"
    "    for(let i=0;i<5;i++){const x=48+i*(PT.ww+PT.gap);h+=`<div class='card' style='left:${x}px;top:${PT.strip.y}px;width:${PT.ww}px;height:${PT.wh}px;border-radius:12px;border:${i===0?'2.5px solid #f4f4f5':'1px solid #ffffff12'}'><div class='scrim'></div><div style='position:absolute;left:16px;bottom:14px;font-size:20px;font-weight:600'>${T[i]}</div></div>`;}\n"
    "  } else if(t.id===6){\n"
    "    h+=`<div style='position:absolute;inset:0;background:#09090b'></div>`;\n"
    "    h+=`<div style='position:absolute;left:0;right:0;top:${SH.tabs.y}px;display:flex;justify-content:center;gap:8px'>`;\n"
    "    ['Continue Watching','Popular','Trending','Upcoming','Sci-Fi'].forEach((lb,i)=>{h+=`<div style='padding:10px 20px;border-radius:999px;font-size:18px;font-weight:600;background:${i===1?'#222229':'#121216'};color:${i===1?'#f4f4f5':'#a1a1aa'};border:1px solid ${i===1?'#ffffff33':'#ffffff14'}'>${lb}</div>`;});\n"
    "    h+=`</div>`;\n"
    "    for(let dist=3;dist>=0;dist--){for(const side of (dist===0?[0]:[-1,1])){const d=side*dist,ad=Math.abs(d),sc=ad===0?1:ad===1?0.80:ad===2?0.65:0.52,op=ad===0?1:ad===1?0.78:ad===2?0.50:0.26;const cw=SH.cw*sc,ch=SH.ch*sc,cx=960+d*315,x=cx-cw/2,y=SH.cy+(SH.ch-ch)/2;h+=`<div class='card' style='left:${x}px;top:${y}px;width:${cw}px;height:${ch}px;border-radius:${16*sc}px;opacity:${op};border:${dist===0?'2.5px solid #f4f4f5':'1px solid #ffffff14'}'><div class='scrim'></div></div>`;}}\n"
    "    h+=`<div style='position:absolute;left:340px;right:340px;top:${SH.cap.y}px;text-align:center'>`;\n"
    "    h+=`<div style='font-size:40px;font-weight:700'>Across the Horizon</div><div style='font-size:20px;color:#a1a1aa;margin:8px 0 18px'>2025 &middot; 2h 14m &middot; IMDb 8.4</div>`;\n"
    "    h+=`<div style='display:inline-flex;gap:14px'><div class='cta' style='background:#f4f4f5;color:#09090b'>&#9654; Play</div><div class='cta cta-sec'>Details</div></div></div>`;\n"
    "  } else {\n"
    "    h+=`<div style='position:absolute;inset:0;background:linear-gradient(${rtl?'to left':'to right'},rgba(9,9,11,.90) 0%%,transparent 1120px)'></div>`;\n"
    "    h+=`<div style='position:absolute;inset:0;background:linear-gradient(to bottom,transparent 420px,#09090b 100%%)'></div>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:48px;top:175px;max-width:760px'><div style='font-size:16px;font-weight:600;letter-spacing:1px;color:#a1a1aa;margin-bottom:12px'>GOOD EVENING</div><div style='font-size:66px;font-weight:700;letter-spacing:-1.2px'>Across the Horizon</div><div style='font-size:22px;color:#a1a1aa;margin:14px 0 22px'>2025 &middot; 2h 14m &middot; IMDb 8.4</div><div class='cta' style='background:#f4f4f5;color:#09090b'>&#9654; Play</div></div>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:48px;top:486px;font-size:25px;font-weight:600'>Popular Movies</div>`;\n"
    "    for(let i=0;i<6;i++){const rx=48+i*328,x=rtl?1920-rx-300:rx;h+=`<div class='card' style='left:${x}px;top:548px;width:300px;height:450px;border-radius:12px;border:${i===0?'2.5px solid #f4f4f5':'1px solid #ffffff12'}'><div class='scrim'></div><div style='position:absolute;left:16px;bottom:16px;font-size:19px;font-weight:600'>${T[i]}</div></div>`;}\n"
    "  }\n"
    "  return h;\n"
    "}\n"
    "function render(){\n"
    "  buildBar();\n"
    "  const v=document.getElementById('view');\n"
    "  if(mode==='all'){\n"
    "    v.className='grid5';\n"
    "    v.innerHTML=TOKENS.map((t,i)=>`<div class='mini'><h3><span>${i+1}. ${t.name}</span><span style='opacity:.55;font-size:12px'>homeStyle=${t.val}</span></h3><div class='wrap'><div class='stage ${bright?'bg-bright':'bg-dark'}' data-i='${i}' dir='${rtl?'rtl':'ltr'}'>${stageHTML(t)}</div></div></div>`).join('');\n"
    "  } else {\n"
    "    v.className='';\n"
    "    const t=TOKENS[cur];\n"
    "    v.innerHTML=`<div class='wrap wrap-lg'><div class='stage ${bright?'bg-bright':'bg-dark'}' dir='${rtl?'rtl':'ltr'}'>${stageHTML(t)}</div></div>`;\n"
    "  }\n"
    "  v.querySelectorAll('.stage').forEach(st=>{const p=st.parentElement;st.style.transform=`scale(${p.clientWidth/1920})`;});\n"
    "}\n"
    "window.addEventListener('resize',()=>render());\nrender();\n"
    "</script></body></html>"
  );
  fclose(f);
  printf("home_preview html: wrote %s\n", path);
}

int main(int argc, char **argv) {
  int doAudit = 1;
  const char *htmlPath = NULL;
  for (int i = 1; i < argc; i++) {
    if (!strcmp(argv[i], "--audit")) doAudit = 1;
    else if (!strcmp(argv[i], "--html") && i + 1 < argc) htmlPath = argv[++i];
  }
  if (doAudit) audit_all();
  if (htmlPath) write_html(htmlPath);
  return g_fails ? 1 : 0;
}
