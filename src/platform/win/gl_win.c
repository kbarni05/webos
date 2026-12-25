#include "platform/win/gl_win.h"
#include <SDL2/SDL.h>
#include <stdio.h>

PFN_glActiveTexture            sb_glActiveTexture;
PFN_glAttachShader             sb_glAttachShader;
PFN_glBindAttribLocation       sb_glBindAttribLocation;
PFN_glBindBuffer               sb_glBindBuffer;
PFN_glBindFramebuffer          sb_glBindFramebuffer;
PFN_glBlendFuncSeparate        sb_glBlendFuncSeparate;
PFN_glBufferData               sb_glBufferData;
PFN_glBufferSubData            sb_glBufferSubData;
PFN_glCheckFramebufferStatus   sb_glCheckFramebufferStatus;
PFN_glCompileShader            sb_glCompileShader;
PFN_glCreateProgram            sb_glCreateProgram;
PFN_glCreateShader             sb_glCreateShader;
PFN_glDeleteFramebuffers       sb_glDeleteFramebuffers;
PFN_glDeleteBuffers            sb_glDeleteBuffers;
PFN_glDeleteProgram            sb_glDeleteProgram;
PFN_glDeleteShader             sb_glDeleteShader;
PFN_glDisableVertexAttribArray sb_glDisableVertexAttribArray;
PFN_glEnableVertexAttribArray  sb_glEnableVertexAttribArray;
PFN_glFramebufferTexture2D     sb_glFramebufferTexture2D;
PFN_glGenBuffers               sb_glGenBuffers;
PFN_glGenFramebuffers          sb_glGenFramebuffers;
PFN_glGetAttribLocation        sb_glGetAttribLocation;
PFN_glGetProgramInfoLog        sb_glGetProgramInfoLog;
PFN_glGetProgramiv             sb_glGetProgramiv;
PFN_glGetShaderInfoLog         sb_glGetShaderInfoLog;
PFN_glGetShaderiv              sb_glGetShaderiv;
PFN_glGetUniformLocation       sb_glGetUniformLocation;
PFN_glLinkProgram              sb_glLinkProgram;
PFN_glShaderSource             sb_glShaderSource;
PFN_glUniform1f                sb_glUniform1f;
PFN_glUniform1i                sb_glUniform1i;
PFN_glUniform2f                sb_glUniform2f;
PFN_glUniform4f                sb_glUniform4f;
PFN_glUseProgram               sb_glUseProgram;
PFN_glVertexAttribPointer      sb_glVertexAttribPointer;

static void *load_fn(const char *a, const char *b) {
  void *p = SDL_GL_GetProcAddress(a);
  if (!p && b) p = SDL_GL_GetProcAddress(b);
  return p;
}

int gl_win_load(void) {
  int ok = 1;
#define LOAD(n) do { sb_##n = (PFN_##n)load_fn(#n, NULL); if (!sb_##n) { fprintf(stderr, "[gl] missing %s\n", #n); ok = 0; } } while (0)
#define LOAD2(n, ext) do { sb_##n = (PFN_##n)load_fn(#n, ext); if (!sb_##n) { fprintf(stderr, "[gl] missing %s\n", #n); ok = 0; } } while (0)
  LOAD(glActiveTexture);
  LOAD(glAttachShader);
  LOAD(glBindAttribLocation);
  LOAD(glBindBuffer);
  LOAD2(glBindFramebuffer, "glBindFramebufferEXT");
  LOAD(glBlendFuncSeparate);
  LOAD(glBufferData);
  LOAD(glBufferSubData);
  LOAD2(glCheckFramebufferStatus, "glCheckFramebufferStatusEXT");
  LOAD(glCompileShader);
  LOAD(glCreateProgram);
  LOAD(glCreateShader);
  LOAD2(glDeleteFramebuffers, "glDeleteFramebuffersEXT");
  LOAD(glDeleteBuffers);
  LOAD(glDeleteProgram);
  LOAD(glDeleteShader);
  LOAD(glDisableVertexAttribArray);
  LOAD(glEnableVertexAttribArray);
  LOAD2(glFramebufferTexture2D, "glFramebufferTexture2DEXT");
  LOAD(glGenBuffers);
  LOAD2(glGenFramebuffers, "glGenFramebuffersEXT");
  LOAD(glGetAttribLocation);
  LOAD(glGetProgramInfoLog);
  LOAD(glGetProgramiv);
  LOAD(glGetShaderInfoLog);
  LOAD(glGetShaderiv);
  LOAD(glGetUniformLocation);
  LOAD(glLinkProgram);
  LOAD(glShaderSource);
  LOAD(glUniform1f);
  LOAD(glUniform1i);
  LOAD(glUniform2f);
  LOAD(glUniform4f);
  LOAD(glUseProgram);
  LOAD(glVertexAttribPointer);
#undef LOAD
#undef LOAD2
  return ok;
}
