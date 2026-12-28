/* Unit tests for src/core/best.c (pure scoring & stream dedup):
   - DD+ / EAC3 Atmos scoring fix (DD+ beats plain AC3, Atmos bonus applies cleanly)
   - Unified uncached detection across best_rate() and best_facts() ([dl], not cached, hourglass)
   - Cross-addon best_dedup_key() (infoHash:fileIdx normalization + release fingerprint fallback)
   - Resolution / HDR / audio / source / codec extraction sanity */
#include "core/best.h"
#include "core/i18n.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int g_pass, g_fail;
#define CHECK(cond, msg) do { \
  if (cond) { g_pass++; } \
  else { g_fail++; fprintf(stderr, "FAIL [%s:%d]: %s\n", __FILE__, __LINE__, msg); } \
} while (0)

const char *T(const char *k) { return k; }
const char *T1(const char *en, const char *k1, const char *v1) { (void)k1; (void)v1; return en; }
const TvCaps *best_caps(void) { static const TvCaps c = { 2160, 1, 1, 1, 0, 0 }; return &c; }
double best_net_mbps(void) { return 100.0; }

static Stream make_stream(const char *name, const char *title, const char *url, const char *hash, const char *filename) {
  Stream s;
  memset(&s, 0, sizeof s);
  if (name) snprintf(s.name, sizeof s.name, "%s", name);
  if (title) snprintf(s.title, sizeof s.title, "%s", title);
  if (url) snprintf(s.url, sizeof s.url, "%s", url);
  if (hash) snprintf(s.hash, sizeof s.hash, "%s", hash);
  if (filename) snprintf(s.filename, sizeof s.filename, "%s", filename);
  return s;
}

int main(void) {
  TvCaps tv4k = { .maxRes = 2160, .hdr = 1, .dv = 1, .av1 = 1, .dts = 0, .truehd = 0 };

  /* 1. DD+ / EAC3 Atmos scoring bugfix: DD+ Atmos must outscore plain AC3 & non-Atmos DD+ */
  {
    Stream sAc3 = make_stream("RD+ 4K", "Movie.2025.2160p.WEB-DL.HDR10.AC3.5.1.H265-GRP\n12.0 GB", "https://rd.example/a.mkv", "", "");
    Stream sDdp = make_stream("RD+ 4K", "Movie.2025.2160p.WEB-DL.HDR10.DDP5.1.H265-GRP\n12.0 GB", "https://rd.example/b.mkv", "", "");
    Stream sAtm = make_stream("RD+ 4K", "Movie.2025.2160p.WEB-DL.HDR10.DDP5.1.Atmos.H265-GRP\n12.0 GB", "https://rd.example/c.mkv", "", "");
    BestRate rAc3, rDdp, rAtm;
    CHECK(best_rate(&sAc3, &tv4k, 100.0, 120.0, &rAc3), "AC3 stream usable");
    CHECK(best_rate(&sDdp, &tv4k, 100.0, 120.0, &rDdp), "DD+ stream usable");
    CHECK(best_rate(&sAtm, &tv4k, 100.0, 120.0, &rAtm), "DD+ Atmos stream usable");
    CHECK(rDdp.sc > rAc3.sc, "DD+ scores strictly higher than AC3");
    CHECK(rAtm.sc > rDdp.sc, "DD+ Atmos scores strictly higher than plain DD+");
  }

  /* 2. Unified uncached detection across best_rate() and best_facts() */
  {
    Stream sUnc1 = make_stream("[RD download]", "Movie.2025.2160p.WEB-DL.H265\n14.0 GB", "https://rd.example/u1.mkv", "", "");
    Stream sUnc2 = make_stream("RD \xe2\x8c\x9b", "Movie.2025.2160p.WEB-DL.H265\n14.0 GB", "https://rd.example/u2.mkv", "", "");
    Stream sUnc3 = make_stream("[dl] Torrentio", "Movie.2025.1080p.BluRay.x264\n8.0 GB", "https://rd.example/u3.mkv", "", "");
    BestRate r; BestFacts f;
    CHECK(best_rate(&sUnc1, &tv4k, 100.0, 120.0, &r) == 0, "[RD download] rejected as uncached");
    CHECK(best_rate(&sUnc2, &tv4k, 100.0, 120.0, &r) == 0, "hourglass emoji rejected as uncached");
    CHECK(best_rate(&sUnc3, &tv4k, 100.0, 120.0, &r) == 0, "[dl] tag rejected as uncached");
    best_facts(&sUnc3, &tv4k, 100.0, 120.0, &f);
    CHECK(strstr(f.warn, "Not cached") != NULL, "best_facts warns [dl] is not cached yet");
    CHECK(best_stream_cached(&sUnc2) == 0, "best_stream_cached agrees hourglass is uncached");
  }

  /* 3. Cross-addon deduplication key: same p2p infoHash (case-insensitive) + fileIdx */
  {
    Stream s1 = make_stream("Torrentio", "Dune.2024.2160p.WEB-DL\n18.4 GB", "p2p://AABBCCDD00112233445566778899AABBCCDD0011/0?tr=udp://a", "", "Dune.2024.2160p.WEB-DL.H265-FLUX.mkv");
    Stream s2 = make_stream("MediaFusion", "Dune.2024.2160p.WEB-DL\n18.4 GB", "p2p://aabbccdd00112233445566778899aabbccdd0011/0?tr=udp://b", "", "Dune.2024.2160p.WEB-DL.H265-FLUX.mkv");
    Stream s3 = make_stream("MediaFusion", "Dune.2024.2160p.WEB-DL\n18.4 GB", "p2p://aabbccdd00112233445566778899aabbccdd0011/1?tr=udp://b", "", "Dune.2024.2160p.WEB-DL.H265-FLUX.mkv");
    char k1[160], k2[160], k3[160];
    best_dedup_key(&s1, k1, sizeof k1);
    best_dedup_key(&s2, k2, sizeof k2);
    best_dedup_key(&s3, k3, sizeof k3);
    CHECK(k1[0] != 0 && !strcmp(k1, k2), "same p2p infoHash + fileIdx produce identical dedup key");
    CHECK(strcmp(k1, k3) != 0, "different fileIdx produces distinct dedup key");
  }

  /* 4. Cross-addon dedup fallback when infoHash is absent (release fingerprint match) */
  {
    Stream a = make_stream("Comet RD+", "Dune.Part.Two.2024.2160p.WEB-DL.DV.HDR10.DDP5.1.Atmos.H265-FLUX\n22.1 GB", "https://rd.example/a.mkv", "", "Dune.Part.Two.2024.2160p.WEB-DL.DV.HDR10.DDP5.1.Atmos.H265-FLUX.mkv");
    Stream b = make_stream("AIOStreams RD+", "Dune.Part.Two.2024.2160p.WEB-DL.DV.HDR10.DDP5.1.Atmos.H265-FLUX\n22.2 GB", "https://ad.example/b.mkv", "", "Dune.Part.Two.2024.2160p.WEB-DL.DV.HDR10.DDP5.1.Atmos.H265-FLUX.mkv");
    Stream c = make_stream("AIOStreams RD+", "Dune.Part.Two.2024.1080p.BluRay.x264-SPARKS\n10.5 GB", "https://ad.example/c.mkv", "", "Dune.Part.Two.2024.1080p.BluRay.x264-SPARKS.mkv");
    char ka[160], kb[160], kc[160];
    best_dedup_key(&a, ka, sizeof ka);
    best_dedup_key(&b, kb, sizeof kb);
    best_dedup_key(&c, kc, sizeof kc);
    CHECK(ka[0] != 0 && !strcmp(ka, kb), "identical release across addons produces matching fingerprint");
    CHECK(strcmp(ka, kc) != 0, "different release produces distinct fingerprint");
  }

  printf("best tests: %d passed, %d failed\n", g_pass, g_fail);
  return g_fail ? 1 : 0;
}
