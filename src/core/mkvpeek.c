/* Lightweight 1-shot MKV header peek (Stream Picker track inspector).
   Standalone EBML header reader + 16-slot LRU cache on detached background threads. */
#include "core/mkvpeek.h"
#include "core/net.h"
#include "platform/plat.h"
#include <ctype.h>
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>

#define PK_HEAD_BYTES (64 * 1024)
#define PK_MAX 16
#define PK_TR_MAX 64

enum {
  PK_ID_EBML = 0x1A45DFA3,
  PK_ID_SEGMENT = 0x18538067,
  PK_ID_SEEKHEAD = 0x114D9B74,
  PK_ID_SEEK = 0x4DBB,
  PK_ID_SEEKID = 0x53AB,
  PK_ID_SEEKPOS = 0x53AC,
  PK_ID_INFO = 0x1549A966,
  PK_ID_TSCALE = 0x2AD7B1,
  PK_ID_DURATION = 0x4489,
  PK_ID_TRACKS = 0x1654AE6B,
  PK_ID_TRACKENTRY = 0xAE,
  PK_ID_TRACKTYPE = 0x83,
  PK_ID_CODECID = 0x86,
  PK_ID_LANG = 0x22B59C,
  PK_ID_LANGBCP = 0x22B59D,
  PK_ID_FLAGFORCED = 0x55AA,
  PK_ID_VIDEO = 0xE0,
  PK_ID_PIXELW = 0xB0,
  PK_ID_PIXELH = 0xBA,
  PK_ID_COLOUR = 0x55B0,
  PK_ID_TRANSFER = 0x55BA,
  PK_ID_AUDIO = 0xE1,
  PK_ID_CHANNELS = 0x9F,
  PK_ID_BLOCKADDMAP = 0x41E4,
  PK_ID_BLOCKADDTYPE = 0x41E7,
  PK_ID_BLOCKADDEXTRA = 0x41ED
};

typedef const unsigned char cu8;

static int pk_read_id(cu8 *b, long n, long o, unsigned *id) {
  if (o < 0 || o >= n) return 0;
  unsigned c = b[o];
  int l = (c & 0x80) ? 1 : (c & 0x40) ? 2 : (c & 0x20) ? 3 : (c & 0x10) ? 4 : 0;
  if (!l || o + l > n) return 0;
  unsigned v = 0;
  for (int i = 0; i < l; i++) v = v * 256u + b[o + i];
  *id = v;
  return l;
}

static int pk_read_size(cu8 *b, long n, long o, long long *size) {
  if (o < 0 || o >= n) return 0;
  unsigned c = b[o];
  int l = 1;
  unsigned m = 0x80;
  while (l <= 8 && !(c & m)) { l++; m >>= 1; }
  if (l > 8 || o + l > n) return 0;
  long long v = (long long)(c & (m - 1));
  int ones = (v == (long long)(m - 1));
  for (int i = 1; i < l; i++) {
    v = v * 256 + b[o + i];
    if (b[o + i] != 0xff) ones = 0;
  }
  *size = ones ? -1 : v;
  return l;
}

static unsigned long long pk_read_uint(cu8 *b, long o, long n) {
  unsigned long long v = 0;
  for (long i = 0; i < n && i < 8; i++) v = v * 256 + b[o + i];
  return v;
}

static double pk_read_float(cu8 *b, long o, long n) {
  if (n == 4) { uint32_t u = (uint32_t)pk_read_uint(b, o, 4); float f; memcpy(&f, &u, 4); return f; }
  if (n == 8) { uint64_t u = pk_read_uint(b, o, 8); double d; memcpy(&d, &u, 8); return d; }
  return 0;
}

static void pk_read_str(cu8 *b, long o, long n, char *out, int cap) {
  int k = n < cap - 1 ? (int)n : cap - 1;
  memcpy(out, b + o, k);
  out[k] = 0;
  while (k > 0 && !out[k - 1]) k--;
  out[k] = 0;
}

typedef int (*PkEachFn)(void *ctx, unsigned id, long d, long long size, long at);
static long pk_each(cu8 *b, long n, long start, long end, PkEachFn fn, void *ctx) {
  long o = start;
  if (end > n) end = n;
  while (o < end) {
    unsigned id;
    int il = pk_read_id(b, n, o, &id);
    if (!il) break;
    long long sz;
    int sl = pk_read_size(b, n, o + il, &sz);
    if (!sl) break;
    long d = o + il + sl;
    if (sz < 0 || d + sz > end) {
      if (fn(ctx, id, d, -1, o)) return o;
      break;
    }
    if (fn(ctx, id, d, sz, o)) return o;
    o = d + (long)sz;
  }
  return o;
}

typedef struct {
  int type, channels, forced, dvProfile, dvEl, width, height, transfer;
  char codec[64], lang[16], bcp[32];
} PkTrack;

typedef struct {
  long long segStart, tracksPos, size;
  double tscale, duration;
  int haveTracks, ntr;
  PkTrack tr[PK_TR_MAX];
} PkInfo;

typedef struct {
  cu8 *b;
  long n;
  PkInfo *info;
  PkTrack *t;
  unsigned which;
  long long pos;
} PkCtx;

static int pk_each_audio(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; (void)at;
  if (id == PK_ID_CHANNELS && sz >= 0) c->t->channels = (int)pk_read_uint(c->b, d, (long)sz);
  return 0;
}

static int pk_each_colour(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; (void)at;
  if (id == PK_ID_TRANSFER && sz >= 0) c->t->transfer = (int)pk_read_uint(c->b, d, (long)sz);
  return 0;
}

static int pk_each_video(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; (void)at;
  if (sz < 0) return 0;
  if (id == PK_ID_PIXELW) c->t->width = (int)pk_read_uint(c->b, d, (long)sz);
  else if (id == PK_ID_PIXELH) c->t->height = (int)pk_read_uint(c->b, d, (long)sz);
  else if (id == PK_ID_COLOUR) pk_each(c->b, c->n, d, d + (long)sz, pk_each_colour, c);
  return 0;
}

static int pk_each_addmap(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; (void)at;
  if (sz < 0) return 0;
  if (id == PK_ID_BLOCKADDTYPE) c->which = (unsigned)pk_read_uint(c->b, d, (long)sz);
  else if (id == PK_ID_BLOCKADDEXTRA && sz >= 4) c->pos = d;
  return 0;
}

static int pk_each_track(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; PkTrack *t = c->t; (void)at;
  if (sz < 0) return 0;
  switch (id) {
    case PK_ID_BLOCKADDMAP: {
      PkCtx k = *c; k.which = 0; k.pos = -1;
      pk_each(c->b, c->n, d, d + (long)sz, pk_each_addmap, &k);
      if (k.pos >= 0 && (k.which == 0x64766343u || k.which == 0x64767643u || k.which == 0x64767743u)) {
        cu8 *r = c->b + k.pos;
        t->dvProfile = r[2] >> 1;
        t->dvEl = (r[3] >> 1) & 1;
      }
    } break;
    case PK_ID_VIDEO: pk_each(c->b, c->n, d, d + (long)sz, pk_each_video, c); break;
    case PK_ID_AUDIO: pk_each(c->b, c->n, d, d + (long)sz, pk_each_audio, c); break;
    case PK_ID_TRACKTYPE: t->type = (int)pk_read_uint(c->b, d, (long)sz); break;
    case PK_ID_CODECID: pk_read_str(c->b, d, (long)sz, t->codec, sizeof t->codec); break;
    case PK_ID_LANG: pk_read_str(c->b, d, (long)sz, t->lang, sizeof t->lang); break;
    case PK_ID_LANGBCP: pk_read_str(c->b, d, (long)sz, t->bcp, sizeof t->bcp); break;
    case PK_ID_FLAGFORCED: t->forced = pk_read_uint(c->b, d, (long)sz) != 0; break;
  }
  return 0;
}

static int pk_each_tracks(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; (void)at;
  if (id != PK_ID_TRACKENTRY || sz < 0 || c->info->ntr >= PK_TR_MAX) return 0;
  PkTrack *t = &c->info->tr[c->info->ntr];
  memset(t, 0, sizeof *t);
  strcpy(t->lang, "eng");
  PkCtx k = *c; k.t = t;
  pk_each(c->b, c->n, d, d + (long)sz, pk_each_track, &k);
  /* RFC 9559 §5.1.4.1.24: LanguageBCP47 (LanguageIETF) always takes precedence over legacy Language (and default "eng") */
  if (t->bcp[0]) {
    char *dash = strchr(t->bcp, '-');
    if (dash) *dash = 0;
    snprintf(t->lang, sizeof t->lang, "%s", t->bcp);
    for (char *p = t->lang; *p; p++) if (*p >= 'A' && *p <= 'Z') *p += 32;
  }
  if (!strcasecmp(t->lang, "und")) t->lang[0] = 0;
  c->info->ntr++;
  return 0;
}

static void pk_parse_tracks(PkInfo *info, cu8 *b, long n, long d, long long sz) {
  PkCtx c = { b, n, info, NULL, 0, 0 };
  info->ntr = 0;
  pk_each(b, n, d, d + (long)sz, pk_each_tracks, &c);
  info->haveTracks = 1;
}

static int pk_each_seek(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; (void)at;
  if (sz < 0) return 0;
  if (id == PK_ID_SEEKID) c->which = (unsigned)pk_read_uint(c->b, d, (long)sz);
  else if (id == PK_ID_SEEKPOS) c->pos = (long long)pk_read_uint(c->b, d, (long)sz);
  return 0;
}

static int pk_each_seekhead(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; (void)at;
  if (id != PK_ID_SEEK || sz < 0) return 0;
  PkCtx k = *c; k.which = 0; k.pos = -1;
  pk_each(c->b, c->n, d, d + (long)sz, pk_each_seek, &k);
  if (k.pos >= 0 && k.pos <= (1LL << 48) && k.which == PK_ID_TRACKS && c->info->tracksPos < 0)
    c->info->tracksPos = c->info->segStart + k.pos;
  return 0;
}

static int pk_each_info(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; (void)at;
  if (sz < 0) return 0;
  if (id == PK_ID_TSCALE) {
    c->info->tscale = (double)pk_read_uint(c->b, d, (long)sz);
    if (c->info->tscale <= 0) c->info->tscale = 1000000;
  } else if (id == PK_ID_DURATION) {
    c->info->duration = pk_read_float(c->b, d, (long)sz);
  }
  return 0;
}

static int pk_each_segment(void *c_, unsigned id, long d, long long sz, long at) {
  PkCtx *c = c_; PkInfo *i = c->info;
  if (id == 0x1F43B675u) return 1; /* Cluster */
  if (sz < 0) {
    if (id == PK_ID_TRACKS && i->tracksPos < 0) i->tracksPos = at;
    return 1;
  }
  if (id == PK_ID_SEEKHEAD) pk_each(c->b, c->n, d, d + (long)sz, pk_each_seekhead, c);
  else if (id == PK_ID_INFO) pk_each(c->b, c->n, d, d + (long)sz, pk_each_info, c);
  else if (id == PK_ID_TRACKS) pk_parse_tracks(i, c->b, c->n, d, sz);
  return 0;
}

static int pk_parse_head(PkInfo *i, cu8 *b, long n) {
  unsigned id; long long sz;
  int il = pk_read_id(b, n, 0, &id);
  if (!il || id != PK_ID_EBML) return 0;
  int sl = pk_read_size(b, n, il, &sz);
  if (!sl || sz < 0 || sz > n - il - sl) return 0;
  long o = il + sl + (long)sz;
  il = pk_read_id(b, n, o, &id);
  if (!il || id != PK_ID_SEGMENT) return 0;
  sl = pk_read_size(b, n, o + il, &sz);
  if (!sl) return 0;
  i->segStart = o + il + sl;
  i->tscale = 1000000;
  i->tracksPos = -1;
  PkCtx c = { b, n, i, NULL, 0, 0 };
  pk_each(b, n, (long)i->segStart, n, pk_each_segment, &c);
  i->duration = i->duration * i->tscale / 1e9;
  return 1;
}

typedef struct { char url[4096]; MkvPeek pk; unsigned touch; int used; } PeekEnt;
static PeekEnt PK[PK_MAX];
static unsigned pkTick;
static int pkActive;
static char pkPendingUrl[4096];
static pthread_mutex_t pkMu = PTHREAD_MUTEX_INITIALIZER;

static const char *pk_scodec(const char *c) {
  if (!c || !*c) return "";
  if (strstr(c, "UTF8") || strstr(c, "SRT")) return "SRT";
  if (strstr(c, "ASS") || strstr(c, "SSA")) return "ASS";
  if (strstr(c, "PGS")) return "PGS";
  if (strstr(c, "VOBSUB")) return "VOBSUB";
  if (strstr(c, "WEBVTT") || !strcasecmp(c, "wvtt")) return "VTT";
  if (!strcasecmp(c, "tx3g")) return "TX3G";
  if (!strcasecmp(c, "stpp")) return "TTML";
  return "";
}

static uint32_t mp4_u32(cu8 *p) { return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3]; }
static uint16_t mp4_u16(cu8 *p) { return (uint16_t)(((uint16_t)p[0] << 8) | p[1]); }
static uint64_t mp4_u64(cu8 *p) { return ((uint64_t)mp4_u32(p) << 32) | mp4_u32(p + 4); }
static int mp4_tag(cu8 *p, const char *t) { return p[0] == (unsigned char)t[0] && p[1] == (unsigned char)t[1] && p[2] == (unsigned char)t[2] && p[3] == (unsigned char)t[3]; }

static int mp4_box_hdr(cu8 *b, long n, long o, long long *szOut, long *hdrOut, cu8 **tagOut) {
  if (o < 0 || o + 8 > n) return 0;
  uint32_t s = mp4_u32(b + o);
  *tagOut = b + o + 4;
  if (s == 1) {
    if (o + 16 > n) return 0;
    *szOut = (long long)mp4_u64(b + o + 8);
    *hdrOut = 16;
    return *szOut >= 16;
  }
  if (s == 0) { *szOut = n - o; *hdrOut = 8; return *szOut >= 8; }
  if (s < 8) return 0;
  *szOut = s; *hdrOut = 8;
  return 1;
}

static int mp4_is_ftyp(cu8 *b, long n) {
  long long sz = 0; long hl = 0; cu8 *tag = NULL;
  return mp4_box_hdr(b, n, 0, &sz, &hl, &tag) && mp4_tag(tag, "ftyp") && sz >= 12 && sz <= 4096;
}

static void mp4_parse_trak(PkInfo *info, cu8 *b, long n, long start, long end) {
  if (info->ntr >= PK_TR_MAX) return;
  /* Walk mdia -> (mdhd, hdlr, minf -> stbl -> stsd) */
  long mdiaS = -1, mdiaE = -1;
  for (long o = start; o + 8 <= end;) {
    long long sz = 0; long hl = 0; cu8 *tag = NULL;
    if (!mp4_box_hdr(b, end, o, &sz, &hl, &tag) || o + sz > end) break;
    if (mp4_tag(tag, "mdia")) { mdiaS = o + hl; mdiaE = o + (long)sz; break; }
    o += (long)sz;
  }
  if (mdiaS < 0) return;
  char hdlr[5] = "", lang[8] = "eng";
  long minfS = -1, minfE = -1;
  for (long o = mdiaS; o + 8 <= mdiaE;) {
    long long sz = 0; long hl = 0; cu8 *tag = NULL;
    if (!mp4_box_hdr(b, mdiaE, o, &sz, &hl, &tag) || o + sz > mdiaE) break;
    long d = o + hl, ds = (long)sz - hl;
    if (mp4_tag(tag, "mdhd") && ds >= 22) {
      int ver = b[d];
      long loff = ver == 1 ? 32 : 20;
      if (ds >= loff + 2) {
        uint16_t lv = mp4_u16(b + d + loff);
        char c0 = (char)(((lv >> 10) & 0x1F) + 0x60), c1 = (char)(((lv >> 5) & 0x1F) + 0x60), c2 = (char)((lv & 0x1F) + 0x60);
        if (c0 >= 'a' && c0 <= 'z' && c1 >= 'a' && c1 <= 'z' && c2 >= 'a' && c2 <= 'z') {
          lang[0] = c0; lang[1] = c1; lang[2] = c2; lang[3] = 0;
        }
      }
    } else if (mp4_tag(tag, "hdlr") && ds >= 12) {
      memcpy(hdlr, b + d + 8, 4); hdlr[4] = 0;
    } else if (mp4_tag(tag, "minf")) {
      minfS = d; minfE = o + (long)sz;
    }
    o += (long)sz;
  }
  int ttype = !strcmp(hdlr, "vide") ? 1 : !strcmp(hdlr, "soun") ? 2 :
              (!strcmp(hdlr, "sbtl") || !strcmp(hdlr, "text") || !strcmp(hdlr, "subt")) ? 17 : 0;
  if (!ttype || minfS < 0) return;
  long stblS = -1, stblE = -1;
  for (long o = minfS; o + 8 <= minfE;) {
    long long sz = 0; long hl = 0; cu8 *tag = NULL;
    if (!mp4_box_hdr(b, minfE, o, &sz, &hl, &tag) || o + sz > minfE) break;
    if (mp4_tag(tag, "stbl")) { stblS = o + hl; stblE = o + (long)sz; break; }
    o += (long)sz;
  }
  if (stblS < 0) return;
  long stsdS = -1, stsdE = -1;
  for (long o = stblS; o + 8 <= stblE;) {
    long long sz = 0; long hl = 0; cu8 *tag = NULL;
    if (!mp4_box_hdr(b, stblE, o, &sz, &hl, &tag) || o + sz > stblE) break;
    if (mp4_tag(tag, "stsd")) { stsdS = o + hl; stsdE = o + (long)sz; break; }
    o += (long)sz;
  }
  if (stsdS < 0 || stsdS + 16 > stsdE) return;
  /* First sample entry begins at stsdS + 8 (version/flags + entry_count) */
  long eo = stsdS + 8;
  long long esz = 0; long ehl = 0; cu8 *etag = NULL;
  if (!mp4_box_hdr(b, stsdE, eo, &esz, &ehl, &etag) || eo + esz > stsdE) return;
  long eend = eo + (long)esz;
  PkTrack *t = &info->tr[info->ntr++];
  memset(t, 0, sizeof *t);
  t->type = ttype;
  if (strcmp(lang, "und")) snprintf(t->lang, sizeof t->lang, "%s", lang);
  char fc[5] = { (char)etag[0], (char)etag[1], (char)etag[2], (char)etag[3], 0 };
  if (ttype == 1) {
    if (!strcmp(fc, "hvc1") || !strcmp(fc, "hev1") || !strcmp(fc, "dvh1") || !strcmp(fc, "dvhe")) snprintf(t->codec, sizeof t->codec, "V_MPEGH/ISO/HEVC");
    else if (!strcmp(fc, "avc1") || !strcmp(fc, "avc3")) snprintf(t->codec, sizeof t->codec, "V_MPEG4/ISO/AVC");
    else if (!strcmp(fc, "av01") || !strcmp(fc, "dav1")) snprintf(t->codec, sizeof t->codec, "V_AV1");
    else if (!strcmp(fc, "vp09")) snprintf(t->codec, sizeof t->codec, "V_VP9");
    else snprintf(t->codec, sizeof t->codec, "%s", fc);
    if (eo + 36 <= eend) { t->width = mp4_u16(b + eo + 32); t->height = mp4_u16(b + eo + 34); }
    for (long co = eo + 86; co + 8 <= eend;) {
      long long csz = 0; long chl = 0; cu8 *ctag = NULL;
      if (!mp4_box_hdr(b, eend, co, &csz, &chl, &ctag) || co + csz > eend) break;
      long cd = co + chl, cds = (long)csz - chl;
      if ((mp4_tag(ctag, "dvcC") || mp4_tag(ctag, "dvvC") || mp4_tag(ctag, "dvwC")) && cds >= 4) {
        t->dvProfile = b[cd + 2] >> 1;
        t->dvEl = (b[cd + 3] >> 1) & 1;
      } else if (mp4_tag(ctag, "colr") && cds >= 10 && mp4_tag(b + cd, "nclx")) {
        t->transfer = mp4_u16(b + cd + 6);
      }
      co += (long)csz;
    }
  } else if (ttype == 2) {
    if (!strcmp(fc, "ec-3")) snprintf(t->codec, sizeof t->codec, "A_EAC3");
    else if (!strcmp(fc, "ac-3")) snprintf(t->codec, sizeof t->codec, "A_AC3");
    else if (!strcmp(fc, "mp4a")) snprintf(t->codec, sizeof t->codec, "A_AAC");
    else if (!strcmp(fc, "mlpa")) snprintf(t->codec, sizeof t->codec, "A_TRUEHD");
    else if (!strcmp(fc, "Opus")) snprintf(t->codec, sizeof t->codec, "A_OPUS");
    else if (!strcmp(fc, "fLaC")) snprintf(t->codec, sizeof t->codec, "A_FLAC");
    else if (!strncmp(fc, "dts", 3)) snprintf(t->codec, sizeof t->codec, "A_DTS");
    else snprintf(t->codec, sizeof t->codec, "%s", fc);
    if (eo + 26 <= eend) t->channels = mp4_u16(b + eo + 24);
    for (long co = eo + 36; co + 8 <= eend;) {
      long long csz = 0; long chl = 0; cu8 *ctag = NULL;
      if (!mp4_box_hdr(b, eend, co, &csz, &chl, &ctag) || co + csz > eend) break;
      long cd = co + chl, cds = (long)csz - chl;
      if (mp4_tag(ctag, "dec3") && cds >= 5) {
        /* ETSI TS 102 366 EC3SpecificBox: acmod (bits 1..3 of byte 3), lfeon (bit 0 of byte 3) */
        int acmod = (b[cd + 3] >> 1) & 7, lfe = b[cd + 3] & 1;
        static const int acCh[8] = { 2, 1, 2, 3, 3, 4, 4, 5 };
        int ch = acCh[acmod] + lfe;
        if (cds >= 6 && (b[cd + 4] & 0x0F)) ch = 8; /* dependent substreams -> 7.1 */
        if (ch > t->channels) t->channels = ch;
      } else if (mp4_tag(ctag, "dac3") && cds >= 3) {
        int acmod = ((b[cd + 1] & 7) << 0);
        int lfe = (b[cd + 1] >> 3) & 1; /* fallback check */
        (void)lfe;
        int acm = (b[cd + 1] >> 1) & 7, lf = b[cd + 1] & 1;
        static const int acCh[8] = { 2, 1, 2, 3, 3, 4, 4, 5 };
        int ch = acCh[acm] + lf; (void)acmod;
        if (ch > t->channels) t->channels = ch;
      }
      co += (long)csz;
    }
  } else {
    snprintf(t->codec, sizeof t->codec, "%s", fc);
  }
}

static int mp4_parse_moov(PkInfo *info, cu8 *b, long n, long moovS, long moovE) {
  if (moovE > n) moovE = n;
  info->ntr = 0;
  for (long o = moovS; o + 8 <= moovE;) {
    long long sz = 0; long hl = 0; cu8 *tag = NULL;
    if (!mp4_box_hdr(b, moovE, o, &sz, &hl, &tag) || o + sz > moovE) break;
    long d = o + hl, ds = (long)sz - hl;
    if (mp4_tag(tag, "mvhd") && ds >= 20) {
      int ver = b[d];
      if (ver == 1 && ds >= 32) {
        uint32_t ts = mp4_u32(b + d + 20);
        uint64_t du = mp4_u64(b + d + 24);
        if (ts > 0) info->duration = (double)du / (double)ts;
      } else if (ver == 0 && ds >= 20) {
        uint32_t ts = mp4_u32(b + d + 12);
        uint32_t du = mp4_u32(b + d + 16);
        if (ts > 0) info->duration = (double)du / (double)ts;
      }
    } else if (mp4_tag(tag, "trak")) {
      mp4_parse_trak(info, b, n, d, o + (long)sz);
    }
    o += (long)sz;
  }
  info->haveTracks = info->ntr > 0;
  return info->haveTracks;
}

static int pk_probe_mp4(NetRange *nr, const char *url, cu8 *b, long n, long long total, PkInfo *info) {
  if (!mp4_is_ftyp(b, n)) return 0;
  info->size = total;
  long long moovOff = -1, moovSz = 0, nextOff = 0;
  for (long o = 0; o + 8 <= n;) {
    long long sz = 0; long hl = 0; cu8 *tag = NULL;
    if (!mp4_box_hdr(b, n, o, &sz, &hl, &tag)) break;
    if (mp4_tag(tag, "moov")) {
      if (o + sz <= n) return mp4_parse_moov(info, b, n, o + hl, o + (long)sz);
      moovOff = o; moovSz = sz; break;
    }
    nextOff = o + sz;
    if (o + sz > n) break;
    o += (long)sz;
  }
  /* Fast-start oversized moov, or moov placed after mdat at end of file */
  if (moovOff >= 0 && moovSz > 8 && moovSz <= 1024 * 1024) {
    unsigned char *b2 = NULL; long n2 = 0; int st = 0;
    if (net_range_get(nr, url, moovOff, (long)moovSz, &b2, &n2, NULL, &st, 7000) == NR_OK && b2 && n2 >= 16) {
      long long sz = 0; long hl = 0; cu8 *tag = NULL;
      if (mp4_box_hdr(b2, n2, 0, &sz, &hl, &tag) && mp4_tag(tag, "moov"))
        mp4_parse_moov(info, b2, n2, hl, sz <= n2 ? (long)sz : n2);
    }
    free(b2);
    return info->haveTracks;
  }
  if (total > PK_HEAD_BYTES) {
    long long fetchAt = (nextOff > PK_HEAD_BYTES && nextOff < total && total - nextOff <= 1024 * 1024)
      ? nextOff : (total > 262144 ? total - 262144 : 0);
    long fetchLen = (long)(total - fetchAt);
    if (fetchLen > 1024 * 1024) fetchLen = 1024 * 1024;
    unsigned char *b2 = NULL; long n2 = 0; int st = 0;
    if (fetchLen >= 32 && net_range_get(nr, url, fetchAt, fetchLen, &b2, &n2, NULL, &st, 7000) == NR_OK && b2 && n2 >= 16) {
      for (long o = 0; o + 8 <= n2; o++) {
        if (o + 8 <= n2 && mp4_tag(b2 + o + 4, "moov")) {
          long long sz = 0; long hl = 0; cu8 *tag = NULL;
          if (mp4_box_hdr(b2, n2, o, &sz, &hl, &tag) && sz >= 32 && o + sz <= n2) {
            if (mp4_parse_moov(info, b2, n2, o + hl, o + (long)sz)) break;
          }
        }
      }
    }
    free(b2);
  }
  return info->haveTracks;
}

static const char *pk_vcodec(const char *c) {
  if (!c || !*c) return "";
  if (strstr(c, "HEVC") || strstr(c, "H265") || strstr(c, "MPEGH")) return "HEVC";
  if (strstr(c, "AVC") || strstr(c, "H264")) return "H.264";
  if (strstr(c, "AV1")) return "AV1";
  if (strstr(c, "VP9")) return "VP9";
  if (strstr(c, "MPEG2")) return "MPEG-2";
  if (!strncmp(c, "V_", 2)) return c + 2;
  return c;
}

static const char *pk_acodec(const char *c) {
  if (!c || !*c) return "";
  if (!strncmp(c, "A_TRUEHD", 8)) return "TrueHD";
  if (!strncmp(c, "A_DTS", 5)) return "DTS";
  if (!strncmp(c, "A_EAC3", 6)) return "DD+";
  if (!strncmp(c, "A_AC3", 5)) return "AC3";
  if (!strncmp(c, "A_AAC", 5)) return "AAC";
  if (!strncmp(c, "A_OPUS", 6)) return "Opus";
  if (!strncmp(c, "A_FLAC", 6)) return "FLAC";
  if (!strncmp(c, "A_VORBIS", 8)) return "Vorbis";
  if (!strncmp(c, "A_PCM", 5)) return "PCM";
  if (!strncmp(c, "A_", 2)) return c + 2;
  return c;
}

static void pk_lang_up(const char *in, char *out, size_t cap) {
  if (!in || !*in || !strcasecmp(in, "und")) { snprintf(out, cap, "UND"); return; }
  size_t i = 0;
  for (; in[i] && in[i] != '-' && i + 1 < cap && i < 4; i++) out[i] = (char)toupper((unsigned char)in[i]);
  out[i] = 0;
}

static void *pk_thread(void *arg) {
  plat_thread_background(10);
  char *url = arg;
  MkvPeek res; memset(&res, 0, sizeof res); res.state = -1;
  NetRange *nr = net_range_new();
  if (nr) {
    unsigned char *b = NULL; long n = 0; long long total = -1; int st = 0;
    int e = net_range_get(nr, url, 0, PK_HEAD_BYTES, &b, &n, &total, &st, 7000);
    if (e == NR_OK && b && n >= 16) {
      PkInfo *info = calloc(1, sizeof *info);
      int isMp4 = 0;
      if (info && pk_parse_head(info, b, n)) {
        info->size = total;
        if (!info->haveTracks && info->tracksPos >= 0) {
          unsigned char *b2 = NULL; long n2 = 0;
          if (net_range_get(nr, url, info->tracksPos, PK_HEAD_BYTES, &b2, &n2, NULL, &st, 7000) == NR_OK && b2 && n2 > 4) {
            unsigned id = 0; long long sz = 0;
            int il = pk_read_id(b2, n2, 0, &id), sl = il ? pk_read_size(b2, n2, il, &sz) : 0;
            if (il && id == PK_ID_TRACKS && sl && sz >= 0 && sz < (1 << 20)) {
              long d = il + sl;
              if (d + sz > n2) {
                free(b2); b2 = NULL; n2 = 0;
                if (net_range_get(nr, url, info->tracksPos, d + (long)sz, &b2, &n2, NULL, &st, 7000) == NR_OK && b2 && n2 >= d + (long)sz)
                  pk_parse_tracks(info, b2, n2, d, sz);
              } else {
                pk_parse_tracks(info, b2, n2, d, sz);
              }
            }
          }
          free(b2);
        }
      } else if (info && pk_probe_mp4(nr, url, b, n, total, info)) {
        isMp4 = 1;
      }
      if (info && info->haveTracks) {
        res.state = 1; res.dur = info->duration; res.size = info->size;
        snprintf(res.container, sizeof res.container, "%s", isMp4 ? "MP4" : "MKV");
        for (int k = 0; k < info->ntr; k++) {
          const PkTrack *tr = &info->tr[k];
          if (tr->type == 1 && !res.vcodec[0]) {
            snprintf(res.vcodec, sizeof res.vcodec, "%s", pk_vcodec(tr->codec));
            res.dvProfile = tr->dvProfile; res.dvEl = tr->dvEl;
            res.width = tr->width; res.height = tr->height;
            if (tr->dvProfile > 0) snprintf(res.hdr, sizeof res.hdr, "DV");
            else if (tr->transfer == 16) snprintf(res.hdr, sizeof res.hdr, "HDR10");
            else if (tr->transfer == 18) snprintf(res.hdr, sizeof res.hdr, "HLG");
          } else if (tr->type == 2 && res.naudio < 8) {
            char lg[8], ch[12] = ""; pk_lang_up(tr->bcp[0] ? tr->bcp : tr->lang, lg, sizeof lg);
            if (tr->channels == 6) snprintf(ch, sizeof ch, " 5.1");
            else if (tr->channels == 8) snprintf(ch, sizeof ch, " 7.1");
            else if (tr->channels > 0) snprintf(ch, sizeof ch, " %d.0", tr->channels);
            snprintf(res.audio[res.naudio++], sizeof res.audio[0], "%s %s%s", lg, pk_acodec(tr->codec), ch);
          } else if (tr->type == 17 && res.nsubs < 16) {
            char lg[8], tag[24]; pk_lang_up(tr->bcp[0] ? tr->bcp : tr->lang, lg, sizeof lg);
            snprintf(tag, sizeof tag, "%s%s", lg, tr->forced ? "*" : "");
            int dup = 0;
            for (int j = 0; j < res.nsubs; j++) if (!strcmp(res.subs[j], tag)) { dup = 1; break; }
            if (!dup) {
              int idx = res.nsubs++;
              snprintf(res.subs[idx], sizeof res.subs[0], "%s", tag);
              snprintf(res.subCodecs[idx], sizeof res.subCodecs[0], "%s", pk_scodec(tr->codec));
            }
          }
        }
      }
      free(info);
    }
    free(b);
    net_range_free(nr);
  }
  char nextUrl[4096] = "";
  pthread_mutex_lock(&pkMu);
  for (int i = 0; i < PK_MAX; i++) if (PK[i].used && !strcmp(PK[i].url, url)) { PK[i].pk = res; break; }
  if (pkActive > 0) pkActive--;
  if (pkPendingUrl[0] && pkActive < 3) {
    snprintf(nextUrl, sizeof nextUrl, "%s", pkPendingUrl);
    pkPendingUrl[0] = 0;
  }
  pthread_mutex_unlock(&pkMu);
  free(url);
  if (nextUrl[0]) mkv_peek_start(nextUrl);
  return NULL;
}

void mkv_peek_start(const char *url) {
  if (!url || strncmp(url, "http", 4) != 0 || strstr(url, ".m3u8") || strlen(url) >= sizeof PK[0].url) return;
  pthread_mutex_lock(&pkMu);
  for (int i = 0; i < PK_MAX; i++) if (PK[i].used && !strcmp(PK[i].url, url)) {
    PK[i].touch = ++pkTick;
    pthread_mutex_unlock(&pkMu);
    return;
  }
  if (pkActive >= 3) {
    /* Retain the latest focused URL so rapid scrolling still peeks the item the user stops on */
    snprintf(pkPendingUrl, sizeof pkPendingUrl, "%s", url);
    pthread_mutex_unlock(&pkMu);
    return;
  }
  int slot = -1;
  for (int i = 0; i < PK_MAX; i++) if (!PK[i].used) { slot = i; break; }
  if (slot < 0) {
    /* Prefer evicting completed slots so an active probe is not clobbered */
    for (int i = 0; i < PK_MAX; i++) if (PK[i].pk.state != 0 && (slot < 0 || PK[i].touch < PK[slot].touch)) slot = i;
    if (slot < 0) {
      slot = 0;
      for (int i = 1; i < PK_MAX; i++) if (PK[i].touch < PK[slot].touch) slot = i;
    }
  }
  memset(&PK[slot], 0, sizeof PK[slot]);
  PK[slot].used = 1; PK[slot].touch = ++pkTick; PK[slot].pk.state = 0;
  snprintf(PK[slot].url, sizeof PK[slot].url, "%s", url);
  char *cp = strdup(PK[slot].url);
  if (!cp) {
    PK[slot].pk.state = -1;
    pthread_mutex_unlock(&pkMu);
    return;
  }
  pkActive++;
  pthread_mutex_unlock(&pkMu);
  pthread_t th;
  if (pthread_create(&th, NULL, pk_thread, cp)) {
    free(cp);
    pthread_mutex_lock(&pkMu);
    for (int i = 0; i < PK_MAX; i++) if (PK[i].used && !strcmp(PK[i].url, url)) { PK[i].pk.state = -1; break; }
    if (pkActive > 0) pkActive--;
    pthread_mutex_unlock(&pkMu);
  } else {
    pthread_detach(th);
  }
}

int mkv_peek_get(const char *url, MkvPeek *out) {
  if (!url || !*url) return 0;
  int hit = 0;
  pthread_mutex_lock(&pkMu);
  for (int i = 0; i < PK_MAX; i++) if (PK[i].used && !strcmp(PK[i].url, url)) {
    PK[i].touch = ++pkTick;
    if (out) *out = PK[i].pk;
    hit = 1;
    break;
  }
  pthread_mutex_unlock(&pkMu);
  return hit;
}
