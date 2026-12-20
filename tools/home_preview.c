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
      check(t->usesLiquidGlass, t->name, "Spatial must enable real liquid glass FBO");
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
    "<title>Stremio Origin — 5 Distinct Home Layouts</title>"
    "<style>"
    "*{box-sizing:border-box;margin:0;padding:0;font-family:-apple-system,BlinkMacSystemFont,'Segoe UI',Inter,sans-serif}"
    "body{background:#07090f;color:#eef1f7;display:flex;flex-direction:column;align-items:center;padding:18px;gap:14px}"
    ".bar{display:flex;gap:8px;flex-wrap:wrap;align-items:center;background:#12151f;padding:10px 14px;border-radius:14px;border:1px solid #ffffff1c}"
    ".bar button,.bar select{background:#1d2231;color:#eef1f7;border:1px solid #ffffff22;border-radius:999px;padding:7px 14px;font-weight:700;cursor:pointer;font-size:13px}"
    ".bar button.on{background:#eef1f7;color:#0e1018}"
    ".grid5{display:grid;grid-template-columns:repeat(auto-fit,minmax(420px,1fr));gap:16px;width:min(96vw,1440px)}"
    ".mini{background:#0e1119;border:1px solid #ffffff1f;border-radius:14px;padding:10px}"
    ".mini h3{font-size:14px;margin-bottom:8px;color:#dce2f0;display:flex;justify-content:space-between}"
    ".wrap{width:100%%;aspect-ratio:16/9;position:relative;border-radius:12px;overflow:hidden;border:1px solid #ffffff20;box-shadow:0 20px 48px #000a}"
    ".wrap-lg{width:min(96vw,1280px)}"
    ".stage{width:1920px;height:1080px;transform-origin:top left;position:relative;overflow:hidden;background:#0b0d14}"
    ".bg-dark{background:radial-gradient(circle at 72%% 28%%,#35518c 0%%,#182033 42%%,#0b0d14 100%%)}"
    ".bg-bright{background:linear-gradient(135deg,#f8fbff 0%%,#e6eff8 52%%,#d8e4f5 100%%)}"
    ".topnav{position:absolute;top:24px;left:48px;right:48px;display:flex;justify-content:space-between;align-items:center;z-index:20}"
    ".pill{backdrop-filter:blur(18px);background:rgba(18,22,34,.62);border:1px solid rgba(255,255,255,.22);border-radius:999px;padding:12px 26px;font-size:23px;font-weight:700;color:#fff}"
    ".pill.act{background:rgba(255,255,255,.26)}"
    ".glass{backdrop-filter:blur(24px);background:rgba(14,18,28,.58);border:1.5px solid rgba(255,255,255,.22);box-shadow:0 14px 40px rgba(0,0,0,.48),inset 0 1px 0 rgba(255,255,255,.28)}"
    ".card{position:absolute;background:linear-gradient(155deg,#33405c,#161c2a);border:1px solid rgba(255,255,255,.16);overflow:hidden}"
    ".card .scrim{position:absolute;inset:0;background:linear-gradient(to top,rgba(0,0,0,.92) 0%%,rgba(0,0,0,.42) 50%%,transparent 100%%)}"
    ".playbtn{position:absolute;border-radius:50%%;background:#fff;color:#0e1018;display:grid;place-items:center;font-weight:900;box-shadow:0 6px 18px #0008}"
    ".cta{display:inline-flex;align-items:center;gap:10px;border-radius:999px;padding:14px 28px;font-size:22px;font-weight:700}"
    ".cta-sec{background:rgba(20,24,34,.75);color:#fff;border:1.4px solid rgba(255,255,255,.35)}"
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
    "  let h=`<div style='position:absolute;inset:0;background:linear-gradient(to bottom,rgba(10,12,20,.68) 0px,transparent 175px)'></div>`;\n"
    "  h+=`<div class='topnav'><div class='pill'>Search</div><div style='display:flex;gap:12px'><div class='pill'>Discover</div><div class='pill act'>Home</div><div class='pill'>Library</div></div><div class='pill'>23:10</div></div>`;\n"
    "  if(t.id===4){\n"
    "    const mx=rtl?1920-SP.mp.x-SP.mp.w:SP.mp.x, sx=rtl?1920-SP.sd.x-SP.sd.w:SP.sd.x, hx=rtl?1920-SP.hero.x-SP.hero.w:SP.hero.x;\n"
    "    h+=`<div class='glass' style='position:absolute;left:${mx}px;top:${SP.mp.y}px;width:${SP.mp.w}px;height:${SP.mp.h}px;border-radius:32px'></div>`;\n"
    "    h+=`<div style='position:absolute;left:${hx}px;top:${SP.hero.y}px;width:${SP.hero.w}px;height:${SP.hero.h}px;border-radius:28px;background:linear-gradient(120deg,#12151f 22%%,#36528c 100%%);border:1.5px solid #fff3;overflow:hidden'>`;\n"
    "    h+=`<div style='position:absolute;left:40px;top:28px;padding:7px 18px;border-radius:999px;background:#fff2;border:1px solid #fff4;font-weight:700'>&#9679; Trending now</div>`;\n"
    "    h+=`<div style='position:absolute;left:40px;top:164px;font-size:52px;font-weight:800'>Across the Horizon</div>`;\n"
    "    h+=`<div style='position:absolute;left:40px;top:234px;width:620px;font-size:20px;opacity:.82'>Reference-aligned main frosted glass pane with inset hero, Watch + Details + ... pills, and 4 rich play-orb cards.</div>`;\n"
    "    h+=`<div style='position:absolute;left:40px;bottom:34px;display:flex;gap:12px;align-items:center'><div class='cta' style='background:#fff;color:#0e1018'>&#9654; Watch</div><div class='cta cta-sec'>Details</div><div style='width:54px;height:54px;border-radius:50%%;background:#161822b8;border:1.3px solid #fff6;display:grid;place-items:center;font-weight:900'>&middot;&middot;&middot;</div></div></div>`;\n"
    "    h+=`<div style='position:absolute;left:${rtl?1920-SP.sc.x-1270:SP.sc.x}px;top:${SP.sh.y}px;font-size:25px;font-weight:800'>Recommended</div>`;\n"
    "    for(let i=0;i<4;i++){const rx=SP.sc.x+i*(SP.sc.w+20), x=rtl?1920-rx-SP.sc.w:rx;h+=`<div class='card' style='left:${x}px;top:${SP.sc.y}px;width:${SP.sc.w}px;height:${SP.sc.h}px;border-radius:24px'><div class='scrim'></div><div style='position:absolute;left:18px;bottom:56px;font-size:21px;font-weight:800'>${T[i]}</div><div style='position:absolute;left:18px;bottom:24px;font-size:14px;opacity:.75'>Sci-Fi &middot; 2025</div><div class='playbtn' style='width:46px;height:46px;right:14px;bottom:16px'>&#9654;</div></div>`;}\n"
    "    h+=`<div class='glass' style='position:absolute;left:${sx}px;top:${SP.ft.y}px;width:${SP.sd.w}px;height:${SP.ft.h}px;border-radius:30px;padding:20px'><div style='font-size:22px;font-weight:700;margin-bottom:14px'>&#9733; Trending Now</div>`;\n"
    "    for(let i=0;i<2;i++) h+=`<div style='position:relative;height:158px;border-radius:20px;background:linear-gradient(135deg,#354666,#171e2f);margin-bottom:14px;border:1px solid #fff2'><div style='position:absolute;left:16px;bottom:18px;font-weight:700;font-size:19px'>${T[i+1]}</div><div class='playbtn' style='width:40px;height:40px;right:14px;bottom:14px;font-size:14px'>&#9654;</div></div>`;\n"
    "    h+=`</div><div class='glass' style='position:absolute;left:${sx}px;top:${SP.cw.y}px;width:${SP.sd.w}px;height:${SP.cw.h}px;border-radius:30px;padding:20px'><div style='font-size:22px;font-weight:700;margin-bottom:14px'>Continue Watching</div>`;\n"
    "    for(let i=0;i<5;i++) h+=`<div style='display:flex;align-items:center;gap:12px;height:74px;padding:0 10px;border-radius:18px;background:${i===0?'#ffffff22':'#ffffff0d'};margin-bottom:8px'><div style='width:50px;height:58px;border-radius:11px;background:#2f3c59'></div><div style='flex:1'><div style='font-weight:700;font-size:17px'>${T[i]}</div><div style='font-size:13px;opacity:.68'>S1 E${i+2} &middot; 22m left</div><div style='height:4px;border-radius:2px;background:#fff3;margin-top:5px'><div style='width:${30+i*14}%%;height:4px;border-radius:2px;background:${acc}'></div></div></div><div style='width:36px;height:36px;border-radius:50%%;background:#fffd;color:#111;display:grid;place-items:center;font-size:13px;font-weight:900'>&#9654;</div></div>`;\n"
    "    h+=`</div>`;\n"
    "  } else if(t.id===5){\n"
    "    h+=`<div style='position:absolute;inset:0;background:radial-gradient(circle at 50%% 25%%,${acc}55 0%%,#09090fd8 62%%,#09090f 100%%)'></div>`;\n"
    "    h+=`<div style='position:absolute;left:260px;right:260px;top:175px;text-align:center'>`;\n"
    "    h+=`<div style='display:inline-flex;align-items:center;gap:10px;padding:7px 20px;border-radius:999px;background:#0e0f16b8;border:1px solid ${acc};font-size:15px;font-weight:800;margin-bottom:18px'><span style='width:9px;height:9px;border-radius:50%%;background:${acc}'></span>FEATURED &middot; SPOTLIGHT</div>`;\n"
    "    h+=`<div style='font-size:78px;font-weight:800;letter-spacing:-1.6px'>Across the Horizon</div>`;\n"
    "    h+=`<div style='font-size:24px;opacity:.85;margin:14px 0 18px'>2025 &middot; 2h 14m &middot; IMDb 8.4</div>`;\n"
    "    h+=`<div style='max-width:840px;margin:0 auto 24px;font-size:23px;opacity:.88;line-height:1.4'>Symmetrical centered theatrical stage with a glowing accent spotlight and a single floating showcase dock below.</div>`;\n"
    "    h+=`<div style='display:inline-flex;gap:14px'><div class='cta' style='background:#fff;color:#0e1018'>&#9654; Play</div><div class='cta cta-sec'>Details</div></div></div>`;\n"
    "    h+=`<div class='glass' style='position:absolute;left:${SL.dock.x}px;top:${SL.dock.y}px;width:${SL.dock.w}px;height:${SL.dock.h}px;border-radius:30px'>`;\n"
    "    h+=`<div style='text-align:center;font-size:26px;font-weight:800;margin-top:18px'><span style='background:${acc};padding:4px 12px;border-radius:999px;font-size:14px;margin-right:10px'>TOP 10</span>Popular Movies</div>`;\n"
    "    const vis=7, cw=SL.cw, ch=306, sw=vis*cw+(vis-1)*SL.gap, sx=(SL.dock.w-sw)/2;\n"
    "    for(let i=0;i<vis;i++){const x=sx+i*(cw+SL.gap);h+=`<div class='card' style='left:${x}px;top:76px;width:${cw}px;height:${ch}px;border-radius:14px;border:${i===3?'4px solid #fff':'1px solid #fff2'}'><div class='scrim'></div><div style='position:absolute;left:12px;top:12px;background:${acc};padding:4px 12px;border-radius:999px;font-size:15px;font-weight:900'>#${i+1}</div><div style='position:absolute;left:16px;bottom:18px;font-size:18px;font-weight:700'>${T[i%%6]}</div></div>`;}\n"
    "    h+=`</div>`;\n"
    "  } else if(t.id===1){\n"
    "    h+=`<div style='position:absolute;inset:0;background:#0b0c12d8'></div>`;\n"
    "    const ix=rtl?1920-PT.info.x-PT.info.w:PT.info.x, ax=rtl?1920-PT.art.x-PT.art.w:PT.art.x;\n"
    "    h+=`<div class='glass' style='position:absolute;left:${ix}px;top:${PT.info.y}px;width:${PT.info.w}px;height:${PT.info.h}px;border-radius:28px;background:#0e1018e6;padding:38px'>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:0;top:42px;width:4px;height:110px;background:${acc};border-radius:2px'></div>`;\n"
    "    h+=`<div style='display:inline-block;padding:6px 16px;border-radius:999px;background:${acc}38;border:1px solid ${acc};font-size:14px;font-weight:800;margin-bottom:20px'>FEATURED</div>`;\n"
    "    h+=`<div style='font-size:62px;font-weight:800;line-height:1.05;margin-bottom:18px'>Across the Horizon</div>`;\n"
    "    h+=`<div style='font-size:23px;opacity:.86;padding-bottom:18px;border-bottom:1px solid #fff2;margin-bottom:18px'>2025 &middot; 2h 14m &middot; IMDb 8.4</div>`;\n"
    "    h+=`<div style='font-size:22px;opacity:.84;line-height:1.48'>Dual-pane magazine split: calm frosted editorial text left, unobstructed artwork and background trailer right — zero muddy scrims over faces.</div>`;\n"
    "    h+=`<div style='position:absolute;bottom:34px;display:flex;gap:14px'><div class='cta' style='background:#fff;color:#0e1018'>&#9654; Play</div><div class='cta cta-sec'>Details</div></div></div>`;\n"
    "    h+=`<div style='position:absolute;left:${ax}px;top:${PT.art.y}px;width:${PT.art.w}px;height:${PT.art.h}px;border-radius:28px;background:linear-gradient(135deg,#2e58a8 0%%,#1e2a4a 45%%,#162038 100%%);border:1.4px solid #fff4;box-shadow:0 18px 46px #000a'><div style='position:absolute;left:28px;bottom:24px;font-size:18px;font-weight:600;opacity:.85'>Unobstructed Artwork / Trailer Viewport</div></div>`;\n"
    "    h+=`<div style='position:absolute;left:48px;top:${PT.hdr.y}px;font-size:28px;font-weight:800'>Popular Movies</div>`;\n"
    "    for(let i=0;i<5;i++){const x=48+i*(PT.ww+PT.gap);h+=`<div class='card' style='left:${x}px;top:${PT.strip.y}px;width:${PT.ww}px;height:${PT.wh}px;border-radius:16px;border:${i===0?'4px solid #fff':'1px solid #fff2'}'><div class='scrim'></div><div style='position:absolute;left:16px;bottom:14px;font-size:22px;font-weight:800'>${T[i]}</div></div>`;}\n"
    "  } else if(t.id===6){\n"
    "    h+=`<div style='position:absolute;inset:0;background:radial-gradient(circle at 50%% 46%%,${acc}5c 0%%,#090b13e8 60%%,#090b13 100%%)'></div>`;\n"
    "    h+=`<div style='position:absolute;left:0;right:0;top:${SH.tabs.y}px;display:flex;justify-content:center;gap:12px'>`;\n"
    "    ['Continue Watching','Popular','Trending','Upcoming','Sci-Fi'].forEach((lb,i)=>{h+=`<div style='padding:10px 22px;border-radius:999px;font-size:18px;font-weight:700;background:${i===1?acc:'#141826cc'};border:1px solid ${i===1?'#fff9':'#fff3'}'>${lb}</div>`;});\n"
    "    h+=`</div>`;\n"
    "    for(let dist=3;dist>=0;dist--){for(const side of (dist===0?[0]:[-1,1])){const d=side*dist,ad=Math.abs(d),sc=ad===0?1:ad===1?0.80:ad===2?0.65:0.52,op=ad===0?1:ad===1?0.78:ad===2?0.52:0.28;const cw=SH.cw*sc,ch=SH.ch*sc,cx=960+d*315,x=cx-cw/2,y=SH.cy+(SH.ch-ch)/2;h+=`<div class='card' style='left:${x}px;top:${y}px;width:${cw}px;height:${ch}px;border-radius:${26*sc}px;opacity:${op};box-shadow:0 22px 50px #000b;border:${dist===0?'4px solid '+acc:'1px solid #fff3'}'><div class='scrim'></div></div>`;}}\n"
    "    h+=`<div style='position:absolute;left:340px;right:340px;top:${SH.cap.y}px;text-align:center'>`;\n"
    "    h+=`<div style='font-size:44px;font-weight:800'>Across the Horizon</div><div style='font-size:22px;opacity:.82;margin:8px 0 18px'>2025 &middot; 2h 14m &middot; IMDb 8.4</div>`;\n"
    "    h+=`<div style='display:inline-flex;gap:14px'><div class='cta' style='background:${acc};color:#fff'>&#9654; Play</div><div class='cta cta-sec'>Details</div></div></div>`;\n"
    "  } else {\n"
    "    h+=`<div style='position:absolute;inset:0;background:linear-gradient(${rtl?'to left':'to right'},rgba(10,12,20,.90) 0%%,transparent 1120px)'></div>`;\n"
    "    h+=`<div style='position:absolute;inset:0;background:linear-gradient(to bottom,transparent 430px,#0c0b11 100%%)'></div>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:48px;top:175px;max-width:780px'><div style='font-size:74px;font-weight:800'>Across the Horizon</div><div style='font-size:25px;opacity:.86;margin:14px 0 22px'>2025 &middot; 2h 14m &middot; IMDb 8.4</div><div class='cta' style='background:#fff;color:#0e1018'>&#9654; Play</div></div>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:48px;top:478px;font-size:31px;font-weight:800'>Popular Movies</div>`;\n"
    "    for(let i=0;i<6;i++){const rx=48+i*328,x=rtl?1920-rx-300:rx;h+=`<div class='card' style='left:${x}px;top:548px;width:300px;height:450px;border-radius:14px'><div class='scrim'></div><div style='position:absolute;left:16px;bottom:18px;font-size:22px;font-weight:700'>${T[i]}</div></div>`;}\n"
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
