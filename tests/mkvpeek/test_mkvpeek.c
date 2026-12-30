/* Unit tests for src/core/mkvpeek.c:
   - Synthetic Matroska EBML header parsing: HEVC + Dolby Vision Profile 8.1 (dvcC) & Profile 7 (dvvC EL)
   - Audio codecs/channels/languages (TrueHD 7.1, DD+ 5.1, PCM 2.0)
   - Subtitle languages, forced flag (*), BCP-47 fallback, UND handling, deduplication
   - Relocated Tracks via SeekHead (triggers 2nd HTTP Range read)
   - Non-MKV / HTTP error / HLS .m3u8 rejection
   - 16-slot LRU cache eviction under background threads */
#include "core/mkvpeek.h"
#include "core/net.h"
#include "platform/plat.h"
#include <pthread.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#ifdef _WIN32
#include <windows.h>
static void sleep_ms(int ms) { Sleep((DWORD)ms); }
#else
#include <unistd.h>
static void sleep_ms(int ms) { usleep((useconds_t)ms * 1000); }
#endif

static int g_pass, g_fail;
#define CHECK(cond, msg) do { \
  if (cond) { g_pass++; } \
  else { g_fail++; fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, msg); } \
} while (0)

/* ---- Minimal EBML builder ---- */
typedef struct { unsigned char *d; size_t n, cap; } Buf;
static void buf_put(Buf *b, const void *p, size_t n) {
  if (b->n + n > b->cap) { b->cap = (b->n + n) * 2 + 256; b->d = realloc(b->d, b->cap); }
  memcpy(b->d + b->n, p, n); b->n += n;
}
static void buf_u8(Buf *b, unsigned v) { unsigned char c = (unsigned char)v; buf_put(b, &c, 1); }
static void buf_id(Buf *b, unsigned id) {
  if (id > 0xFFFFFF) { buf_u8(b, id >> 24); buf_u8(b, id >> 16); buf_u8(b, id >> 8); buf_u8(b, id); }
  else if (id > 0xFFFF) { buf_u8(b, id >> 16); buf_u8(b, id >> 8); buf_u8(b, id); }
  else if (id > 0xFF) { buf_u8(b, id >> 8); buf_u8(b, id); }
  else buf_u8(b, id);
}
static void buf_vint_size(Buf *b, size_t sz) {
  if (sz < 0x7E) buf_u8(b, (unsigned)(0x80 | sz));
  else if (sz < 0x3FFE) { buf_u8(b, (unsigned)(0x40 | (sz >> 8))); buf_u8(b, (unsigned)(sz & 0xFF)); }
  else { buf_u8(b, (unsigned)(0x20 | (sz >> 16))); buf_u8(b, (unsigned)((sz >> 8) & 0xFF)); buf_u8(b, (unsigned)(sz & 0xFF)); }
}
static void buf_el(Buf *b, unsigned id, const void *p, size_t n) { buf_id(b, id); buf_vint_size(b, n); buf_put(b, p, n); }
static void buf_el_uint(Buf *b, unsigned id, uint64_t v) {
  unsigned char t[8]; int k = 0;
  do { t[k++] = (unsigned char)(v & 0xFF); v >>= 8; } while (v && k < 8);
  unsigned char rev[8]; for (int i = 0; i < k; i++) rev[i] = t[k - 1 - i];
  buf_el(b, id, rev, (size_t)k);
}
static void buf_el_str(Buf *b, unsigned id, const char *s) { buf_el(b, id, s, strlen(s)); }
static void buf_el_f64(Buf *b, unsigned id, double d) {
  uint64_t u; memcpy(&u, &d, 8);
  unsigned char t[8]; for (int i = 0; i < 8; i++) t[i] = (unsigned char)(u >> (56 - i * 8));
  buf_el(b, id, t, 8);
}

static Buf make_tracks_payload(int dvProf, int dvEl) {
  Buf trs = { 0 };
  /* Video track: HEVC + 3840x2160 + Colour(HDR10 transfer=16) + optional DV config */
  Buf vt = { 0 };
  buf_el_uint(&vt, 0x83, 1); /* TrackType video */
  buf_el_str(&vt, 0x86, "V_MPEGH/ISO/HEVC");
  {
    Buf vid = { 0 }, col = { 0 };
    buf_el_uint(&vid, 0xB0, 3840);
    buf_el_uint(&vid, 0xBA, 2160);
    buf_el_uint(&col, 0x55BA, 16); /* PQ / HDR10 */
    buf_el(&vid, 0x55B0, col.d, col.n); free(col.d);
    buf_el(&vt, 0xE0, vid.d, vid.n); free(vid.d);
  }
  if (dvProf > 0) {
    Buf bam = { 0 };
    buf_el_uint(&bam, 0x41E7, dvEl ? 0x64767643u : 0x64766343u); /* dvvC / dvcC */
    unsigned char dvc[4] = { 1, 0, (unsigned char)(dvProf << 1), (unsigned char)(dvEl ? 0x02 : 0x00) };
    buf_el(&bam, 0x41ED, dvc, 4);
    buf_el(&vt, 0x41E4, bam.d, bam.n);
    free(bam.d);
  }
  buf_el(&trs, 0xAE, vt.d, vt.n); free(vt.d);

  /* Audio 1: HUN TrueHD 7.1 (8 channels) */
  Buf a1 = { 0 }, au1 = { 0 };
  buf_el_uint(&a1, 0x83, 2); buf_el_str(&a1, 0x86, "A_TRUEHD"); buf_el_str(&a1, 0x22B59C, "hun");
  buf_el_uint(&au1, 0x9F, 8); buf_el(&a1, 0xE1, au1.d, au1.n); free(au1.d);
  buf_el(&trs, 0xAE, a1.d, a1.n); free(a1.d);

  /* Audio 2: ENG DD+ 5.1 (6 channels) */
  Buf a2 = { 0 }, au2 = { 0 };
  buf_el_uint(&a2, 0x83, 2); buf_el_str(&a2, 0x86, "A_EAC3"); buf_el_str(&a2, 0x22B59C, "eng");
  buf_el_uint(&au2, 0x9F, 6); buf_el(&a2, 0xE1, au2.d, au2.n); free(au2.d);
  buf_el(&trs, 0xAE, a2.d, a2.n); free(a2.d);

  /* Audio 3: JPN PCM 2.0 */
  Buf a3 = { 0 }, au3 = { 0 };
  buf_el_uint(&a3, 0x83, 2); buf_el_str(&a3, 0x86, "A_PCM/INT/LIT"); buf_el_str(&a3, 0x22B59C, "jpn");
  buf_el_uint(&au3, 0x9F, 2); buf_el(&a3, 0xE1, au3.d, au3.n); free(au3.d);
  buf_el(&trs, 0xAE, a3.d, a3.n); free(a3.d);

  /* Sub 1: HUN forced */
  Buf s1 = { 0 }; buf_el_uint(&s1, 0x83, 17); buf_el_str(&s1, 0x86, "S_TEXT/UTF8");
  buf_el_str(&s1, 0x22B59C, "hun"); buf_el_uint(&s1, 0x55AA, 1);
  buf_el(&trs, 0xAE, s1.d, s1.n); free(s1.d);

  /* Sub 2: Duplicate HUN forced (must be deduplicated) */
  Buf s2 = { 0 }; buf_el_uint(&s2, 0x83, 17); buf_el_str(&s2, 0x86, "S_TEXT/UTF8");
  buf_el_str(&s2, 0x22B59C, "hun"); buf_el_uint(&s2, 0x55AA, 1);
  buf_el(&trs, 0xAE, s2.d, s2.n); free(s2.d);

  /* Sub 3: BCP-47 hu-HU non-forced */
  Buf s3 = { 0 }; buf_el_uint(&s3, 0x83, 17); buf_el_str(&s3, 0x86, "S_TEXT/ASS");
  buf_el_str(&s3, 0x22B59C, "und"); buf_el_str(&s3, 0x22B59D, "hu-HU");
  buf_el(&trs, 0xAE, s3.d, s3.n); free(s3.d);

  /* Sub 4: UND */
  Buf s4 = { 0 }; buf_el_uint(&s4, 0x83, 17); buf_el_str(&s4, 0x86, "S_TEXT/UTF8");
  buf_el_str(&s4, 0x22B59C, "und");
  buf_el(&trs, 0xAE, s4.d, s4.n); free(s4.d);

  /* Sub 5: Modern mkvmerge LanguageBCP47-only track (NO legacy 0x22B59C Language element, must override default "eng"!) */
  Buf s5 = { 0 }; buf_el_uint(&s5, 0x83, 17); buf_el_str(&s5, 0x86, "S_TEXT/UTF8");
  buf_el_str(&s5, 0x22B59D, "hu-HU"); buf_el_uint(&s5, 0x55AA, 1);
  buf_el(&trs, 0xAE, s5.d, s5.n); free(s5.d);

  return trs;
}

static Buf make_mkv(int dvProf, int dvEl, int relocateTracks) {
  Buf ebml = { 0 };
  buf_el_str(&ebml, 0x4282, "matroska");

  Buf info = { 0 };
  buf_el_uint(&info, 0x2AD7B1, 1000000); /* 1ms timecode scale */
  buf_el_f64(&info, 0x4489, 7200000.0);  /* 7200 s = 2 hours */

  Buf trs = make_tracks_payload(dvProf, dvEl);

  Buf seg = { 0 };
  if (relocateTracks) {
    /* SeekHead points Tracks to relative offset 70000 inside Segment */
    Buf seek = { 0 };
    unsigned char tid[4] = { 0x16, 0x54, 0xAE, 0x6B };
    buf_el(&seek, 0x53AB, tid, 4);
    buf_el_uint(&seek, 0x53AC, 70000);
    Buf sh = { 0 }; buf_el(&sh, 0x4DBB, seek.d, seek.n); free(seek.d);
    buf_el(&seg, 0x114D9B74, sh.d, sh.n); free(sh.d);
    buf_el(&seg, 0x1549A966, info.d, info.n);
    /* Pad segment up to offset 70000 with Void (0xEC) */
    size_t padNeed = 70000 - seg.n;
    size_t hdrLen = 1 + 3; /* 0xEC + 3-byte size */
    unsigned char *zeros = calloc(1, padNeed - hdrLen);
    buf_el(&seg, 0xEC, zeros, padNeed - hdrLen);
    free(zeros);
    buf_el(&seg, 0x1654AE6B, trs.d, trs.n);
  } else {
    buf_el(&seg, 0x1549A966, info.d, info.n);
    buf_el(&seg, 0x1654AE6B, trs.d, trs.n);
  }
  free(info.d); free(trs.d);

  Buf out = { 0 };
  buf_el(&out, 0x1A45DFA3, ebml.d, ebml.n); free(ebml.d);
  buf_el(&out, 0x18538067, seg.d, seg.n); free(seg.d);
  return out;
}

static void mp4_put_u32(Buf *b, uint32_t v) {
  unsigned char t[4] = { (unsigned char)(v >> 24), (unsigned char)(v >> 16), (unsigned char)(v >> 8), (unsigned char)v };
  buf_put(b, t, 4);
}
static void mp4_put_u16(Buf *b, uint16_t v) {
  unsigned char t[2] = { (unsigned char)(v >> 8), (unsigned char)v };
  buf_put(b, t, 2);
}
static void mp4_wrap(Buf *dst, const char tag[4], const Buf *inner) {
  mp4_put_u32(dst, (uint32_t)(8 + inner->n));
  buf_put(dst, tag, 4);
  if (inner->n) buf_put(dst, inner->d, inner->n);
}
static Buf make_mp4_sample(void) {
  Buf ftyp = { 0 }; buf_put(&ftyp, "isom\0\0\2\0isomiso2mp41", 16);
  /* mvhd v0: timescale=1000, duration=5400000 (5400s) */
  Buf mvhd = { 0 };
  unsigned char mh[20] = { 0 };
  mh[12] = 0; mh[13] = 0; mh[14] = 0x03; mh[15] = 0xE8; /* 1000 */
  mh[16] = 0x00; mh[17] = 0x52; mh[18] = 0x65; mh[19] = 0xC0; /* 5400000 */
  buf_put(&mvhd, mh, sizeof mh);
  /* Video trak: hvc1 3840x2160 + colr nclx HDR10 (transfer=16) */
  Buf v_mdhd = { 0 }; unsigned char vmh[24] = { 0 }; vmh[20] = 0x15; vmh[21] = 0xC7; /* "eng" */ buf_put(&v_mdhd, vmh, sizeof vmh);
  Buf v_hdlr = { 0 }; unsigned char vhd[16] = { 0 }; memcpy(vhd + 8, "vide", 4); buf_put(&v_hdlr, vhd, sizeof vhd);
  Buf colr = { 0 }; buf_put(&colr, "nclx", 4); mp4_put_u16(&colr, 9); mp4_put_u16(&colr, 16); mp4_put_u16(&colr, 9); buf_u8(&colr, 0);
  Buf hvc1 = { 0 }; unsigned char vh[78] = { 0 }; vh[24] = 0x0F; vh[25] = 0x00; /* 3840 */ vh[26] = 0x08; vh[27] = 0x70; /* 2160 */ buf_put(&hvc1, vh, sizeof vh);
  mp4_wrap(&hvc1, "colr", &colr); free(colr.d);
  Buf v_stsd = { 0 }; mp4_put_u32(&v_stsd, 0); mp4_put_u32(&v_stsd, 1); mp4_wrap(&v_stsd, "hvc1", &hvc1); free(hvc1.d);
  Buf v_stbl = { 0 }; mp4_wrap(&v_stbl, "stsd", &v_stsd); free(v_stsd.d);
  Buf v_minf = { 0 }; mp4_wrap(&v_minf, "stbl", &v_stbl); free(v_stbl.d);
  Buf v_mdia = { 0 }; mp4_wrap(&v_mdia, "mdhd", &v_mdhd); mp4_wrap(&v_mdia, "hdlr", &v_hdlr); mp4_wrap(&v_mdia, "minf", &v_minf);
  free(v_mdhd.d); free(v_hdlr.d); free(v_minf.d);
  Buf v_trak = { 0 }; mp4_wrap(&v_trak, "mdia", &v_mdia); free(v_mdia.d);

  /* Audio trak: ec-3 hun 5.1 via dec3 */
  Buf a_mdhd = { 0 }; unsigned char amh[24] = { 0 };
  uint16_t hunPack = (uint16_t)((('h' - 0x60) << 10) | (('u' - 0x60) << 5) | ('n' - 0x60));
  amh[20] = (unsigned char)(hunPack >> 8); amh[21] = (unsigned char)(hunPack & 0xFF);
  buf_put(&a_mdhd, amh, sizeof amh);
  Buf a_hdlr = { 0 }; unsigned char ahd[16] = { 0 }; memcpy(ahd + 8, "soun", 4); buf_put(&a_hdlr, ahd, sizeof ahd);
  Buf dec3 = { 0 }; unsigned char d3[6] = { 0, 0, 0, (7 << 1) | 1, 0, 0 }; buf_put(&dec3, d3, sizeof d3); /* acmod=7 (3/2) + lfeon=1 -> 5.1 */
  Buf ec3 = { 0 }; unsigned char ah[28] = { 0 }; ah[17] = 2; buf_put(&ec3, ah, sizeof ah); mp4_wrap(&ec3, "dec3", &dec3); free(dec3.d);
  Buf a_stsd = { 0 }; mp4_put_u32(&a_stsd, 0); mp4_put_u32(&a_stsd, 1); mp4_wrap(&a_stsd, "ec-3", &ec3); free(ec3.d);
  Buf a_stbl = { 0 }; mp4_wrap(&a_stbl, "stsd", &a_stsd); free(a_stsd.d);
  Buf a_minf = { 0 }; mp4_wrap(&a_minf, "stbl", &a_stbl); free(a_stbl.d);
  Buf a_mdia = { 0 }; mp4_wrap(&a_mdia, "mdhd", &a_mdhd); mp4_wrap(&a_mdia, "hdlr", &a_hdlr); mp4_wrap(&a_mdia, "minf", &a_minf);
  free(a_mdhd.d); free(a_hdlr.d); free(a_minf.d);
  Buf a_trak = { 0 }; mp4_wrap(&a_trak, "mdia", &a_mdia); free(a_mdia.d);

  Buf moov = { 0 }; mp4_wrap(&moov, "mvhd", &mvhd); mp4_wrap(&moov, "trak", &v_trak); mp4_wrap(&moov, "trak", &a_trak);
  free(mvhd.d); free(v_trak.d); free(a_trak.d);
  Buf out = { 0 }; mp4_wrap(&out, "ftyp", &ftyp); mp4_wrap(&out, "moov", &moov);
  free(ftyp.d); free(moov.d);
  return out;
}

/* ---- Mock NetRange server ---- */
static Buf g_mkv_dv8, g_mkv_dv7, g_mkv_reloc, g_mkv_badhdr, g_mkv_trunctracks, g_mp4_hdr;
static int g_reloc_reads;
static pthread_mutex_t g_mock_mu = PTHREAD_MUTEX_INITIALIZER;

struct NetRange { int dummy; };
void plat_thread_background(int niceInc) { (void)niceInc; }
NetRange *net_range_new(void) { return calloc(1, sizeof(NetRange)); }
void net_range_free(NetRange *r) { free(r); }

int net_range_get(NetRange *r, const char *url, long long start, long len,
                  unsigned char **out, long *got, long long *total, int *httpStatus, int timeoutMs) {
  (void)r; (void)timeoutMs;
  if (httpStatus) *httpStatus = 200;
  const Buf *src = NULL;
  long long fakeTotal = 52000000000LL;
  if (strstr(url, "/dv8.mkv")) src = &g_mkv_dv8;
  else if (strstr(url, "/dv7.mkv")) src = &g_mkv_dv7;
  else if (strstr(url, "/reloc.mkv")) {
    src = &g_mkv_reloc;
    pthread_mutex_lock(&g_mock_mu); g_reloc_reads++; pthread_mutex_unlock(&g_mock_mu);
  } else if (strstr(url, "/badhdr.mkv")) src = &g_mkv_badhdr;
  else if (strstr(url, "/trunctracks.mkv")) src = &g_mkv_trunctracks;
  else if (strstr(url, "/valid.mp4")) src = &g_mp4_hdr;
  else if (strstr(url, "/lru_")) src = &g_mkv_dv8;
  else if (strstr(url, "/notmkv.mp4")) {
    const char *junk = "ftypisom00000000isomiso2avc1mp41";
    *out = malloc(32); memcpy(*out, junk, 32); *got = 32;
    if (total) *total = 32;
    return NR_OK;
  } else {
    if (httpStatus) *httpStatus = 404;
    return NR_HTTP;
  }
  if (start < 0 || (size_t)start >= src->n) { *out = NULL; *got = 0; return NR_HTTP; }
  size_t avail = src->n - (size_t)start;
  size_t take = (size_t)len < avail ? (size_t)len : avail;
  *out = malloc(take);
  memcpy(*out, src->d + start, take);
  *got = (long)take;
  if (total) *total = fakeTotal;
  return NR_OK;
}

static int wait_peek(const char *url, MkvPeek *pk) {
  for (int i = 0; i < 200; i++) {
    if (mkv_peek_get(url, pk) && pk->state != 0) return 1;
    sleep_ms(5);
  }
  return 0;
}

int main(void) {
  g_mkv_dv8 = make_mkv(8, 0, 0);
  g_mkv_dv7 = make_mkv(7, 1, 0);
  g_mkv_reloc = make_mkv(8, 0, 1);
  g_mp4_hdr = make_mp4_sample();

  /* Malformed EBML header whose size overflows 64-bit / buffer bounds */
  {
    const unsigned char bad[] = {
      0x1A, 0x45, 0xDF, 0xA3, /* EBML ID */
      0x01, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xFF, 0xF0, /* huge VINT size */
      0x42, 0x82, 0x88, 'm','a','t','r','o','s','k','a'
    };
    buf_put(&g_mkv_badhdr, bad, sizeof bad);
  }
  /* Relocated MKV truncated right after the Tracks element header (claims big size, short buffer) */
  {
    g_mkv_trunctracks = make_mkv(8, 0, 1);
    if (g_mkv_trunctracks.n > 70040) g_mkv_trunctracks.n = 70040;
  }

  MkvPeek pk;

  /* 1. Standard MKV with DV Profile 8.1, 3 audio tracks, 4 sub tracks (1 dup) */
  const char *u1 = "https://cdn.example/dv8.mkv";
  mkv_peek_start(u1);
  CHECK(wait_peek(u1, &pk) && pk.state == 1, "dv8.mkv parsed ok");
  CHECK(!strcmp(pk.vcodec, "HEVC"), "vcodec == HEVC");
  CHECK(!strcmp(pk.container, "MKV"), "container == MKV");
  CHECK(pk.width == 3840 && pk.height == 2160, "MKV PixelWidth/Height 3840x2160");
  CHECK(!strcmp(pk.hdr, "DV"), "DV overrides HDR10 label");
  CHECK(pk.dvProfile == 8 && pk.dvEl == 0, "DV profile 8 without EL");
  CHECK(pk.dur > 7199.0 && pk.dur < 7201.0, "duration == 7200s");
  CHECK(pk.size == 52000000000LL, "file size == 52 GB");
  CHECK(pk.naudio == 3, "3 audio tracks");
  CHECK(!strcmp(pk.audio[0], "HUN TrueHD 7.1"), "audio[0] == HUN TrueHD 7.1");
  CHECK(!strcmp(pk.audio[1], "ENG DD+ 5.1"), "audio[1] == ENG DD+ 5.1");
  CHECK(!strcmp(pk.audio[2], "JPN PCM 2.0"), "audio[2] == JPN PCM 2.0");
  CHECK(pk.nsubs == 4, "4 deduplicated subtitle tags (incl. BCP47-only HU*)");
  CHECK(!strcmp(pk.subs[0], "HUN*"), "subs[0] == HUN* (forced)");
  CHECK(!strcmp(pk.subCodecs[0], "SRT"), "subCodecs[0] == SRT");
  CHECK(!strcmp(pk.subs[1], "HU"), "subs[1] == HU (from BCP-47 hu-HU)");
  CHECK(!strcmp(pk.subCodecs[1], "ASS"), "subCodecs[1] == ASS");
  CHECK(!strcmp(pk.subs[2], "UND"), "subs[2] == UND");
  CHECK(!strcmp(pk.subs[3], "HU*"), "subs[3] == HU* (LanguageBCP47-only overrides default eng)");

  /* 1b. MP4 ISO-BMFF moov/trak header peek (HEVC 3840x2160 HDR10 + HUN DD+ 5.1) */
  const char *uMp4 = "https://cdn.example/valid.mp4";
  mkv_peek_start(uMp4);
  CHECK(wait_peek(uMp4, &pk) && pk.state == 1, "valid.mp4 parsed ok");
  CHECK(!strcmp(pk.container, "MP4"), "MP4 container detected");
  CHECK(!strcmp(pk.vcodec, "HEVC"), "MP4 HEVC video detected");
  CHECK(pk.width == 3840 && pk.height == 2160, "MP4 3840x2160 resolution detected");
  CHECK(!strcmp(pk.hdr, "HDR10"), "MP4 colr nclx HDR10 detected");
  CHECK(pk.dur > 5399.0 && pk.dur < 5401.0, "MP4 duration == 5400s");
  CHECK(pk.naudio == 1 && !strcmp(pk.audio[0], "HUN DD+ 5.1"), "MP4 HUN DD+ 5.1 via dec3 detected");

  /* 2. DV Profile 7 with Enhancement Layer */
  const char *u2 = "https://cdn.example/dv7.mkv";
  mkv_peek_start(u2);
  CHECK(wait_peek(u2, &pk) && pk.state == 1 && pk.dvProfile == 7 && pk.dvEl == 1, "DV profile 7 EL detected");

  /* 3. Relocated Tracks via SeekHead (>64 KB offset) */
  const char *u3 = "https://cdn.example/reloc.mkv";
  mkv_peek_start(u3);
  CHECK(wait_peek(u3, &pk) && pk.state == 1 && pk.naudio == 3 && !strcmp(pk.vcodec, "HEVC"), "relocated Tracks parsed via SeekHead");
  CHECK(g_reloc_reads >= 2, "SeekHead triggered second Range read");

  /* 4. Reject non-MKV, 404, and HLS .m3u8 */
  const char *u4 = "https://cdn.example/notmkv.mp4";
  mkv_peek_start(u4);
  CHECK(wait_peek(u4, &pk) && pk.state == -1, "non-MKV returns state -1");

  const char *u5 = "https://cdn.example/missing.mkv";
  mkv_peek_start(u5);
  CHECK(wait_peek(u5, &pk) && pk.state == -1, "404 returns state -1");

  const char *u6 = "https://cdn.example/live.m3u8";
  mkv_peek_start(u6);
  CHECK(mkv_peek_get(u6, &pk) == 0, "HLS .m3u8 ignored cleanly");

  /* 4b. Malformed overflowing EBML size, truncated SeekHead Tracks, and over-long URL */
  const char *uBad = "https://cdn.example/badhdr.mkv";
  mkv_peek_start(uBad);
  CHECK(wait_peek(uBad, &pk) && pk.state == -1, "overflowing EBML header size rejected safely");

  const char *uTrunc = "https://cdn.example/trunctracks.mkv";
  mkv_peek_start(uTrunc);
  CHECK(wait_peek(uTrunc, &pk) && (pk.state == 1 || pk.state == -1), "truncated SeekHead Tracks handled without OOB read");

  char overlongUrl[4200];
  memcpy(overlongUrl, "https://cdn.example/", 20);
  memset(overlongUrl + 20, 'a', 4100);
  memcpy(overlongUrl + 4120, ".mkv", 5);
  mkv_peek_start(overlongUrl);
  CHECK(mkv_peek_get(overlongUrl, &pk) == 0, "over-long URL (>=4096) ignored cleanly");

  /* 5. 16-slot LRU cache eviction */
  char urls[18][64];
  for (int i = 0; i < 16; i++) {
    snprintf(urls[i], sizeof urls[i], "https://cdn.example/lru_%02d.mkv", i);
    mkv_peek_start(urls[i]);
    CHECK(wait_peek(urls[i], &pk) && pk.state == 1, "lru slot filled");
  }
  /* Touch lru_00 so lru_01 becomes the oldest */
  CHECK(mkv_peek_get(urls[0], &pk) == 1, "touch lru_00");
  snprintf(urls[16], sizeof urls[16], "https://cdn.example/lru_16.mkv");
  mkv_peek_start(urls[16]);
  CHECK(wait_peek(urls[16], &pk) && pk.state == 1, "lru_16 inserted");
  CHECK(mkv_peek_get(urls[0], &pk) == 1, "touched lru_00 survived eviction");
  CHECK(mkv_peek_get(urls[1], &pk) == 0, "untouched oldest lru_01 evicted");

  free(g_mkv_dv8.d); free(g_mkv_dv7.d); free(g_mkv_reloc.d);
  free(g_mkv_badhdr.d); free(g_mkv_trunctracks.d); free(g_mp4_hdr.d);
  printf("mkvpeek tests: %d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
