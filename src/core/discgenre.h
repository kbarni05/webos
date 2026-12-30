/* Curated Netflix-style genre collections shared between webOS TV and Android Phone Discover/Explore.
   Each collection maps to a standard Stremio/Cinemeta genre and carries a tasteful gradient pair
   plus a concise tagline (translated via T(...) at draw time). */
#ifndef SB_DISCGENRE_H
#define SB_DISCGENRE_H

#include <stdint.h>

typedef struct {
  const char *genre; /* Stremio/Cinemeta genre query value */
  const char *title; /* Curated Netflix-style collection title */
  const char *sub;   /* Short tagline */
  uint32_t c1;       /* Primary gradient RGB (0xRRGGBB) */
  uint32_t c2;       /* Deep secondary gradient RGB (0xRRGGBB) */
} DiscGenreCol;

#define DG_MAX 20

static const DiscGenreCol DISC_GENRES[DG_MAX] = {
  { "Action",      "Action & Adrenaline",    "High-octane picks",   0xb91c1cu, 0x3b0a12u },
  { "Sci-Fi",      "Sci-Fi Worlds",          "Beyond the stars",    0x0284c7u, 0x1e1b4bu },
  { "Thriller",    "Edge-of-Seat Thrillers", "Tense & gripping",    0xc2410cu, 0x1c1917u },
  { "Comedy",      "Laugh Out Loud",         "Pure comedy gold",    0xca8a04u, 0x422006u },
  { "Horror",      "Dark Horror & Chills",   "Late-night scares",   0x881337u, 0x18090eu },
  { "Crime",       "Crime & Noir",           "Heists & secrets",    0x334155u, 0x0f172au },
  { "Drama",       "Deep Drama",             "Powerful stories",    0x7e22ceu, 0x220d36u },
  { "Mystery",     "Mystery & Twists",       "Clues & surprises",   0x0f766eu, 0x0b2224u },
  { "Fantasy",     "Epic Fantasy",           "Myth & magic",        0x4f46e5u, 0x1e1640u },
  { "Family",      "Feel-Good Family",       "Fun for everyone",    0x0ea5e9u, 0x0f3b3cu },
  { "Animation",   "Animated Universes",     "Worlds in motion",    0xdb2777u, 0x311038u },
  { "Romance",     "Romance & Heart",        "Love & chemistry",    0xe11d48u, 0x3d0d1fu },
  { "Documentary", "True Stories",           "Real-world picks",    0x4d7c0fu, 0x182410u },
  { "Adventure",   "Great Adventures",       "Journeys & quests",   0xb45309u, 0x134e4au },
  { "History",     "History & Epochs",       "Eras & empires",      0x92400eu, 0x271408u },
  { "War",         "War & Frontlines",       "Courage under fire",  0x475569u, 0x111827u },
  { "Biography",   "True Biographies",       "Remarkable lives",    0x0d9488u, 0x0f2526u },
  { "Music",       "Music & Sound",          "Rhythm & stage",      0xa21cafu, 0x2a0a33u },
  { "Western",     "Western & Frontier",     "Dust & outlaws",      0xb45309u, 0x2e1506u },
  { "Sport",       "Sports & Triumph",       "Glory & grit",        0x15803du, 0x0b2216u },
};

/* Curated studio & streaming platform hubs shared between Discover and Search. */
typedef struct {
  const char *name;  /* Canonical studio/platform name (passed to studio:q:<name>) */
  const char *sub;   /* Short tagline (translated via T(...)) */
  uint32_t c1;       /* Brand accent RGB (0xRRGGBB) */
  uint32_t c2;       /* Deep secondary RGB (0xRRGGBB) */
} DiscStudioHub;

#define DS_HUB_MAX 18

static const DiscStudioHub DISC_STUDIOS[DS_HUB_MAX] = {
  { "A24",                  "Indie cinema",         0x27272au, 0x09090bu },
  { "Apple TV+",            "Originals & sci-fi",   0x3f3f46u, 0x111114u },
  { "HBO",                  "Prestige television",  0x5b21b6u, 0x160a2eu },
  { "Max",                  "Series & films",       0x1d4ed8u, 0x0b163au },
  { "Netflix",              "Global originals",     0xb91c1cu, 0x2a0709u },
  { "Disney+",              "Franchises & family",  0x0369a1u, 0x081c34u },
  { "Prime Video",          "Originals & action",   0x0284c7u, 0x0a1c2eu },
  { "Paramount+",           "Blockbusters & TV",    0x1e40afu, 0x0a122eu },
  { "Hulu",                 "Acclaimed series",     0x15803du, 0x082012u },
  { "FX",                   "Bold drama & comedy",  0x52525bu, 0x141418u },
  { "AMC",                  "Iconic series",        0xa16207u, 0x261606u },
  { "Studio Ghibli",        "Hand-drawn classics",  0x0f766eu, 0x092224u },
  { "Pixar",                "Animated features",    0x2563ebu, 0x0e1a3bu },
  { "Marvel Studios",       "Superhero saga",       0xdc2626u, 0x2e0808u },
  { "Neon",                 "Award-winning indie",  0xc2410cu, 0x260d06u },
  { "Blumhouse",            "Modern horror",        0x991b1bu, 0x1f0808u },
  { "MUBI",                 "World & arthouse",     0x1d4ed8u, 0x091124u },
  { "Criterion",            "Cinema essentials",    0x475569u, 0x10141cu },
};

#endif
