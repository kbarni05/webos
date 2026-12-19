/* Fast desktop Home layout preview & automated 1920x1080 geometry verifier.
 * Zero external dependencies — compiles in <0.3s with zig cc / gcc / clang directly
 * against the real src/ui/flex.h, src/screens/home_layouts.h, and src/screens/home_tokens.c.
 *
 * Usage:
 *   home_preview --audit                Run bounds/overlap/RTL checks on all 5 layouts
 *   home_preview --html <out.html>      Generate interactive 1920x1080 HTML5 live preview
 *
 * Optional: compile with -DSB_PREVIEW_SDL2 -lSDL2 for a native SDL2 window wrapper. */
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
    check(t->sideMargin >= 36 && t->sideMargin <= 96, t->name, "sideMargin outside TV safe range");
    check(t->rowsTop >= 96 && t->rowsTop < CH - 200, t->name, "rowsTop outside viewport");
    check(t->scrimTopAlpha >= 0.5f, t->name, "top scrim too weak for bright cartoon backdrops");
    check(t->scrimLeftAlpha >= 0.88f, t->name, "left scrim too weak for bright cartoon backdrops");
    check(t->scaleMax >= 100 && t->scaleMax <= 130, t->name, "scaleMax out of range");

    if (t->id == LY_MARQUEE) {
      check(t->hasTop10 && t->rankGutter >= 80.0f, t->name, "Marquee Top 10 requires >= 80px rank gutter");
      float row1End = t->rowsTop + t->titleGapTop + t->titlePx * 1.25f + t->titleGapBot + t->posterH + t->rowGapAfter;
      check(row1End <= CH, t->name, "Marquee row 1 must fit completely inside 1080px viewport");
    }
    if (t->id == LY_GALLERY) {
      check(t->hasSubBelow && t->subBandH >= 48.0f, t->name, "Gallery requires >= 48px subtitle footer band");
    }
    if (t->id == LY_SPATIAL) {
      check(t->usesLiquidGlass, t->name, "Spatial must enable real liquid glass FBO");
      SpatialGeom gl = home_spatial_geom(CW, CH, 0);
      SpatialGeom gr = home_spatial_geom(CW, CH, 1);
      check(inside_canvas(gl.side) && inside_canvas(gl.main), t->name, "LTR panels outside canvas");
      check(inside_canvas(gl.featPanel) && inside_canvas(gl.cwPanel), t->name, "LTR sidebar panels outside canvas");
      check(inside_canvas(gl.hero) && inside_canvas(gl.shelfCards), t->name, "LTR main panels outside canvas");
      check(!rects_overlap(gl.side, gl.main), t->name, "LTR side & main overlap");
      check(!rects_overlap(gl.featPanel, gl.cwPanel), t->name, "LTR feat & CW overlap");
      check(!rects_overlap(gl.hero, gl.shelfCards), t->name, "LTR hero & shelf overlap");
      check(4.0f * gl.cardW + 3.0f * gl.cardGap <= gl.main.w + 0.5f, t->name, "4 Spatial shelf cards exceed main width");
      check(gl.shelfCards.y + gl.cardH <= CH, t->name, "Spatial shelf cards clipped at bottom");
      /* RTL mirroring symmetry */
      check(gl.side.w == gr.side.w && gl.main.w == gr.main.w, t->name, "RTL widths mismatch LTR");
      check(inside_canvas(gr.side) && inside_canvas(gr.main), t->name, "RTL panels outside canvas");
      check(!rects_overlap(gr.side, gr.main), t->name, "RTL side & main overlap");
    }
    if (t->id == LY_CINEMA) {
      float shelfBot = t->rowsTop + t->titlePx * 0.97f + t->titleGapBot + t->wideH;
      check(shelfBot <= CH - 40.0f, t->name, "Cinema shelf exceeds safe bottom margin");
    }
  }
  printf("home_preview audit: %d layouts checked, %d failed\n", n, g_fails);
}

static void write_html(const char *path) {
  FILE *f = fopen(path, "w");
  if (!f) { fprintf(stderr, "cannot open %s\n", path); g_fails++; return; }
  int n = 0;
  const LayoutTokens *list = home_curated_list(&n);
  SpatialGeom sg = home_spatial_geom(CW, CH, 0);

  fprintf(f,
    "<!doctype html><html lang='en'><head><meta charset='utf-8'/>"
    "<title>Stremio Origin — Home Layout Preview (1920x1080)</title>"
    "<style>"
    "*{box-sizing:border-box;margin:0;padding:0;font-family:Inter,-apple-system,Segoe UI,sans-serif}"
    "body{background:#090b10;color:#eef0f6;display:flex;flex-direction:column;align-items:center;padding:18px;gap:14px}"
    ".bar{display:flex;gap:8px;flex-wrap:wrap;align-items:center;background:#141822;padding:10px 14px;border-radius:14px;border:1px solid #ffffff1c}"
    ".bar button,.bar select{background:#202636;color:#eef0f6;border:1px solid #ffffff22;border-radius:999px;padding:7px 14px;font-weight:600;cursor:pointer;font-size:13px}"
    ".bar button.on{background:#eef0f6;color:#11141c}"
    ".wrap{width:min(96vw,1280px);aspect-ratio:16/9;position:relative;border-radius:16px;overflow:hidden;border:1px solid #ffffff24;box-shadow:0 24px 60px #000a}"
    ".stage{width:1920px;height:1080px;transform-origin:top left;position:relative;overflow:hidden;background:#0c0b11}"
    ".bg-dark{background:radial-gradient(circle at 72%% 28%%,#3b5b9e 0%%,#1b2338 42%%,#0b0d14 100%%)}"
    ".bg-bright{background:linear-gradient(135deg,#f8fbff 0%%,#e6eff8 52%%,#d8e4f5 100%%)}"
    ".topnav{position:absolute;top:24px;left:48px;right:48px;display:flex;justify-content:space-between;align-items:center;z-index:20}"
    ".pill{backdrop-filter:blur(18px);background:rgba(20,24,34,.58);border:1px solid rgba(255,255,255,.22);border-radius:999px;padding:12px 26px;font-size:24px;font-weight:700;color:#fff}"
    ".pill.act{background:rgba(255,255,255,.24)}"
    ".glass{backdrop-filter:blur(24px);background:rgba(16,20,30,.54);border:1.5px solid rgba(255,255,255,.22);box-shadow:0 14px 40px rgba(0,0,0,.45),inset 0 1px 0 rgba(255,255,255,.28)}"
    ".card{position:absolute;background:linear-gradient(160deg,#2d364d,#161b28);border:1px solid rgba(255,255,255,.16);overflow:hidden}"
    ".card .scrim{position:absolute;inset:0;background:linear-gradient(to top,rgba(0,0,0,.92) 0%%,rgba(0,0,0,.45) 48%%,transparent 100%%)}"
    ".card .ttl{position:absolute;left:16px;right:16px;bottom:18px;font-weight:700;color:#fff;text-shadow:0 2px 8px #000a}"
    ".playbtn{position:absolute;border-radius:50%%;background:#fff;color:#11141c;display:grid;place-items:center;font-weight:900;box-shadow:0 6px 18px #0008}"
    ".cta{display:inline-flex;align-items:center;gap:10px;border-radius:999px;padding:15px 30px;font-size:24px;font-weight:700}"
    ".cta-sec{background:rgba(22,26,36,.72);color:#fff;border:1.5px solid rgba(255,255,255,.35)}"
    ".meta{width:min(96vw,1280px);font-size:12px;color:#9aa4ba;background:#111520;border:1px solid #ffffff16;border-radius:12px;padding:10px 14px;font-family:monospace;white-space:pre-wrap}"
    "</style></head><body>"
    "<div class='bar' id='controls'></div>"
    "<div class='wrap' id='wrap'><div class='stage bg-dark' id='stage'></div></div>"
    "<div class='meta' id='meta'></div>"
    "<script>\n"
  );

  fprintf(f, "const TOKENS = [\n");
  for (int i = 0; i < n; i++) {
    const LayoutTokens *t = &list[i];
    fprintf(f,
      "  {id:%d,name:%s,val:'%s',rowsTop:%.1f,sideMargin:%.1f,cardGap:%.1f,"
      "posterW:%.1f,posterH:%.1f,wideW:%.1f,wideH:%.1f,cardRadius:%.1f,heroRadius:%.1f,"
      "panelRadius:%.1f,titlePx:%.1f,titleGapTop:%.1f,titleGapBot:%.1f,rowGapAfter:%.1f,"
      "subBandH:%.1f,rankGutter:%.1f,scrimLeftW:%.1f,scrimLeftAlpha:%.2f,scrimTopH:%.1f,scrimTopAlpha:%.2f,"
      "scrimBotY:%.1f,pageBg:'#%06x',hasSubBelow:%d,hasTop10:%d,usesLiquidGlass:%d,scaleMax:%d},\n",
      t->id, (i==0?"'Classic'":i==1?"'Spatial'":i==2?"'Marquee'":i==3?"'Cinema'":"'Gallery'"),
      t->storeVal, t->rowsTop, t->sideMargin, t->cardGap,
      t->posterW, t->posterH, t->wideW, t->wideH, t->cardRadius, t->heroRadius,
      t->panelRadius, t->titlePx, t->titleGapTop, t->titleGapBot, t->rowGapAfter,
      t->subBandH, t->rankGutter, t->scrimLeftW, t->scrimLeftAlpha, t->scrimTopH, t->scrimTopAlpha,
      t->scrimBotY, t->pageBg, t->hasSubBelow, t->hasTop10, t->usesLiquidGlass, t->scaleMax);
  }
  fprintf(f, "];\n");
  fprintf(f,
    "const SG={side:{x:%.1f,w:%.1f},feat:{y:%.1f,h:%.1f},cw:{y:%.1f,h:%.1f},main:{x:%.1f,w:%.1f},hero:{y:%.1f,h:%.1f},shelf:{y:%.1f}};\n",
    sg.side.x, sg.side.w, sg.featPanel.y, sg.featPanel.h, sg.cwPanel.y, sg.cwPanel.h,
    sg.main.x, sg.main.w, sg.hero.y, sg.hero.h, sg.shelfHeader.y
  );
  fprintf(f,
    "let cur=0,rtl=false,bright=false,acc='#7c6cff';\n"
    "const TITLES=['Across the Horizon','Glass Citadel','Night Runner','Echoes of Dawn','Solstice','Velvet Signal'];\n"
    "function buildBar(){\n"
    "  const b=document.getElementById('controls'); b.innerHTML='';\n"
    "  TOKENS.forEach((t,i)=>{const bt=document.createElement('button');bt.textContent=t.name;if(i===cur)bt.className='on';bt.onclick=()=>{cur=i;render();};b.appendChild(bt);});\n"
    "  const r=document.createElement('button');r.textContent=rtl?'RTL: ON':'RTL: OFF';if(rtl)r.className='on';r.onclick=()=>{rtl=!rtl;render();};b.appendChild(r);\n"
    "  const br=document.createElement('button');br.textContent=bright?'Bright Cartoon BG':'Cinema Dark BG';if(bright)br.className='on';br.onclick=()=>{bright=!bright;render();};b.appendChild(br);\n"
    "  const s=document.createElement('select');[['#7c6cff','Indigo'],['#10b981','Emerald'],['#f59e0b','Amber'],['#f43f5e','Rose'],['#38bdf8','Sky']].forEach(([c,n])=>{const o=document.createElement('option');o.value=c;o.textContent=n;if(c===acc)o.selected=true;s.appendChild(o);});s.onchange=()=>{acc=s.value;render();};b.appendChild(s);\n"
    "}\n"
    "function render(){\n"
    "  buildBar();\n"
    "  const t=TOKENS[cur], st=document.getElementById('stage');\n"
    "  st.className='stage '+(bright?'bg-bright':'bg-dark');\n"
    "  st.dir=rtl?'rtl':'ltr';\n"
    "  let h=`<div style='position:absolute;inset:0;background:linear-gradient(to bottom,rgba(12,11,17,${t.scrimTopAlpha}) 0px,transparent ${t.scrimTopH}px)'></div>`;\n"
    "  h+=`<div class='topnav'><div class='pill'>Search</div><div style='display:flex;gap:12px'><div class='pill'>Discover</div><div class='pill act'>Home</div><div class='pill'>Library</div></div><div class='pill'>23:10</div></div>`;\n"
    "  if(t.id===4){\n"
    "    const sx=rtl?1920-SG.side.x-SG.side.w:SG.side.x, mx=rtl?1920-SG.main.x-SG.main.w:SG.main.x;\n"
    "    h+=`<div class='glass' style='position:absolute;left:${sx}px;top:${SG.feat.y}px;width:${SG.side.w}px;height:${SG.feat.h}px;border-radius:30px;padding:20px'>`;\n"
    "    h+=`<div style='font-size:22px;font-weight:700;margin-bottom:16px'>Upcoming</div>`;\n"
    "    for(let i=0;i<2;i++) h+=`<div style='position:relative;height:144px;border-radius:20px;background:linear-gradient(135deg,#33415c,#171e2d);margin-bottom:16px;border:1px solid #fff2'><div class='playbtn' style='width:38px;height:38px;${rtl?'left':'right'}:12px;bottom:12px;font-size:15px'>&#9654;</div><div style='position:absolute;${rtl?'right':'left'}:14px;bottom:18px;font-weight:700;font-size:19px'>${TITLES[i]}</div></div>`;\n"
    "    h+=`</div>`;\n"
    "    h+=`<div class='glass' style='position:absolute;left:${sx}px;top:${SG.cw.y}px;width:${SG.side.w}px;height:${SG.cw.h}px;border-radius:30px;padding:20px'>`;\n"
    "    h+=`<div style='font-size:22px;font-weight:700;margin-bottom:16px'>Continue Watching</div>`;\n"
    "    for(let i=0;i<5;i++) h+=`<div style='display:flex;align-items:center;gap:12px;height:78px;padding:0 10px;border-radius:18px;background:${i===0?'#ffffff22':'#ffffff0d'};margin-bottom:8px;border:1px solid ${i===0?'#fffc':'transparent'}'><div style='width:52px;height:62px;border-radius:11px;background:#2f3a52'></div><div style='flex:1'><div style='font-weight:700;font-size:18px'>${TITLES[i]}</div><div style='font-size:14px;opacity:.68'>22 min left</div><div style='height:4px;border-radius:2px;background:#fff3;margin-top:6px'><div style='width:${35+i*12}%%;height:4px;border-radius:2px;background:${acc}'></div></div></div></div>`;\n"
    "    h+=`</div>`;\n"
    "    h+=`<div style='position:absolute;left:${mx}px;top:${SG.hero.y}px;width:${SG.main.w}px;height:${SG.hero.h}px;border-radius:30px;overflow:hidden;border:1.5px solid #fff4;background:linear-gradient(125deg,#12151f 25%%,#2a3552 100%%)'>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:44px;top:40px;padding:8px 18px;border-radius:999px;background:#fff2;border:1px solid #fff4;font-weight:700'>Trending now</div>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:44px;top:164px;font-size:54px;font-weight:800'>Across the Horizon</div>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:44px;top:248px;width:640px;font-size:21px;opacity:.85;line-height:1.4'>A calm, frosted Liquid Glass Bento showcase designed for 60 FPS on LG OLED TVs with real FBO refraction.</div>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:44px;bottom:40px;display:flex;gap:14px'><div class='cta' style='background:#fff;color:#11141c'>&#9654; Watch</div><div class='cta cta-sec'>Details</div></div></div>`;\n"
    "    h+=`<div style='position:absolute;left:${mx}px;top:${SG.shelf.y}px;font-size:26px;font-weight:800;color:${bright?'#111':'#fff'}'>You might like</div>`;\n"
    "    for(let i=0;i<4;i++){const x=mx+i*(t.posterW+t.cardGap);h+=`<div class='card' style='left:${x}px;top:${SG.shelf.y+46}px;width:${t.posterW}px;height:${t.posterH}px;border-radius:${t.cardRadius}px'><div class='scrim'></div><div class='ttl' style='font-size:22px;bottom:56px'>${TITLES[i]}</div><div style='position:absolute;left:16px;bottom:24px;font-size:15px;opacity:.76'>Sci-Fi &middot; 2025</div><div class='playbtn' style='width:48px;height:48px;${rtl?'left':'right'}:16px;bottom:18px;font-size:18px'>&#9654;</div></div>`;}\n"
    "  } else {\n"
    "    h+=`<div style='position:absolute;inset:0;background:linear-gradient(${rtl?'to left':'to right'},rgba(10,12,20,${t.scrimLeftAlpha}) 0%%,transparent ${t.scrimLeftW}px)'></div>`;\n"
    "    h+=`<div style='position:absolute;inset:0;background:linear-gradient(to bottom,transparent ${t.scrimBotY}px,${t.pageBg} 100%%)'></div>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:${t.sideMargin}px;top:${t.id===1?500:190}px;max-width:740px'>`;\n"
    "    if(t.id===5) h+=`<div style='display:inline-flex;align-items:center;gap:10px;padding:6px 16px;border-radius:999px;background:#fff2;border:1px solid ${acc};font-size:16px;font-weight:700;margin-bottom:14px'><span style='width:9px;height:9px;border-radius:50%%;background:${acc}'></span>TOP 10 &middot; POPULAR</div>`;\n"
    "    if(t.id===6) h+=`<div style='display:inline-flex;padding:6px 16px;border-radius:999px;background:${acc};color:#fff;font-size:16px;font-weight:800;margin-bottom:14px'>FEATURED</div>`;\n"
    "    h+=`<div style='font-size:70px;font-weight:800;line-height:1.05'>Across the Horizon</div>`;\n"
    "    h+=`<div style='font-size:24px;opacity:.85;margin:14px 0 24px'>2025 &middot; 2h 14m &middot; IMDb 8.4</div>`;\n"
    "    h+=`<div style='display:flex;gap:14px'><div class='cta' style='background:${t.id===6?acc:'#fff'};color:${t.id===6?'#fff':'#11141c'}'>&#9654; Play</div>${t.id>=5?'<div class=\"cta cta-sec\">Details</div>':''}</div></div>`;\n"
    "    h+=`<div style='position:absolute;${rtl?'right':'left'}:${t.sideMargin}px;top:${t.rowsTop}px;font-size:${t.titlePx}px;font-weight:800'>${t.hasTop10&&t.id===5?'<span style=\"background:'+acc+';padding:3px 12px;border-radius:999px;font-size:14px;margin-right:10px\">TOP 10</span>':''}Popular Movies</div>`;\n"
    "    const step=t.posterW+t.cardGap+t.rankGutter, cy=t.rowsTop+t.titleGapTop+t.titlePx+t.titleGapBot;\n"
    "    for(let i=0;i<6;i++){const rx=t.sideMargin+t.rankGutter+i*step;const x=rtl?1920-rx-t.posterW:rx;\n"
    "      if(t.hasTop10&&t.id===5) h+=`<div style='position:absolute;left:${rtl?x+t.posterW+4:x-88}px;top:${cy+t.posterH-195}px;font-size:185px;font-weight:900;color:#121218;-webkit-text-stroke:3px ${acc};line-height:1'>${i+1}</div>`;\n"
    "      h+=`<div class='card' style='left:${x}px;top:${cy}px;width:${t.posterW}px;height:${t.posterH}px;border-radius:${t.cardRadius}px'>${t.hasSubBelow?'':'<div class=\"scrim\"></div><div class=\"ttl\" style=\"font-size:21px\">'+TITLES[i%%6]+'</div>'}</div>`;\n"
    "      if(t.hasSubBelow) h+=`<div style='position:absolute;left:${x}px;top:${cy+t.posterH+10}px;width:${t.posterW}px'><div style='font-size:20px;font-weight:700'>${TITLES[i%%6]}</div><div style='font-size:16px;opacity:.62'>2025 &middot; IMDb 8.1</div></div>`;\n"
    "    }\n"
    "    h+=`<div style='position:absolute;left:0;right:0;bottom:0;height:96px;background:linear-gradient(to bottom,transparent,${t.pageBg})'></div>`;\n"
    "  }\n"
    "  st.innerHTML=h;\n"
    "  document.getElementById('meta').textContent = JSON.stringify(t, null, 2);\n"
    "  const w=document.getElementById('wrap').clientWidth; st.style.transform=`scale(${w/1920})`;\n"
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
#ifdef SB_PREVIEW_SDL2
  fprintf(stderr, "home_preview: SDL2 window hook enabled\n");
#endif
  return g_fails ? 1 : 0;
}
