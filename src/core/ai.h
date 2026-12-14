/* Built-in AI companion (BYOK: Google Gemini, OpenAI-compatible, or local Ollama).
   Invisible and zero-overhead when no provider key/endpoint is configured.
   Features:
     - Spoiler-free "Previously On..." series recaps (strictly before current S/E)
     - Mood & natural-language Discovery grounded in Library + Taste marks -> clickable Cinemeta cards
     - X-Ray AI Companion (characters, story catch-up, trivia/easter eggs, themes) while paused */
#ifndef SB_AI_H
#define SB_AI_H
#include "core/stremio.h"

void        ai_init(void);            /* after the store and i18n: the phone page's Save */
unsigned    ai_generation(void);      /* bumps when the provider or key changes */
int         ai_enabled(void);
const char *ai_provider(void);        /* "gemini" | "openai" | "ollama" */
const char *ai_provider_label(void);  /* "Gemini" | "OpenAI / Compatible" | "Ollama (Local)" */
const char *ai_model(void);           /* active model id or provider default */
const char *ai_url(void);             /* active endpoint or provider default */
const char *ai_default_url(const char *provider); /* the provider's built-in endpoint (no stored override) */
int         ai_has_key(void);
void        ai_set_config(const char *provider, const char *key, const char *model, const char *url);
void        ai_clear(void);

typedef void (*AiTextCb)(int ok, const char *text, void *ud);

unsigned ai_test(AiTextCb cb, void *ud);
unsigned ai_recap(const char *title, const char *id, int sn, int ep, AiTextCb cb, void *ud);

enum { AI_XR_CHARS = 0, AI_XR_STORY = 1, AI_XR_TRIVIA = 2, AI_XR_THEMES = 3, AI_XR_RECAP = 4, AI_XR_N = 5 };
const char *ai_xray_label(int mode);
unsigned ai_xray(const char *title, const char *type, const char *id, int sn, int ep, int posMin, int mode, AiTextCb cb, void *ud);

#define AI_MAX_PICKS 8
typedef struct {
  Item item;
  char reason[180];
} AiPick;
typedef struct {
  AiPick picks[AI_MAX_PICKS];
  int n;
  char err[160];
} AiPickList;
typedef void (*AiPickCb)(int ok, const AiPickList *list, void *ud);

enum { AI_MOOD_SHORT = 0, AI_MOOD_MIND, AI_MOOD_COZY, AI_MOOD_GEMS, AI_MOOD_TASTE, AI_MOOD_DARK, AI_MOOD_N };
const char *ai_mood_label(int mood);
const char *ai_mood_prompt(int mood);
unsigned ai_discover(const char *prompt, AiPickCb cb, void *ud);

void ai_cancel(unsigned tok);
#endif
