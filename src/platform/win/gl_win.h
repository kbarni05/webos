/* Windows OpenGL 2.1/3.0 dynamic function loader (opengl32.dll only exports GL 1.1). */
#ifndef SB_GL_WIN_H
#define SB_GL_WIN_H

#include <winsock2.h>
#include <windows.h>
#include <GL/gl.h>
#include <stddef.h>
#include <stdint.h>

/* Scrub Win32 macro pollution pulled in by <windows.h> / <wingdi.h> */
#ifdef near
#undef near
#endif
#ifdef far
#undef far
#endif
#ifdef min
#undef min
#endif
#ifdef max
#undef max
#endif
#ifdef RGB
#undef RGB
#endif
#ifdef ERROR
#undef ERROR
#endif
#ifdef IGNORE
#undef IGNORE
#endif
#ifdef OPAQUE
#undef OPAQUE
#endif
#ifdef TRANSPARENT
#undef TRANSPARENT
#endif
#ifdef IN
#undef IN
#endif
#ifdef OUT
#undef OUT
#endif

typedef char GLchar;
typedef ptrdiff_t GLsizeiptr;
typedef ptrdiff_t GLintptr;

#ifndef GL_ARRAY_BUFFER
#define GL_ARRAY_BUFFER                   0x8892
#define GL_STREAM_DRAW                    0x88E0
#define GL_STATIC_DRAW                    0x88E4
#define GL_FRAGMENT_SHADER                0x8B30
#define GL_VERTEX_SHADER                  0x8B31
#define GL_COMPILE_STATUS                 0x8B81
#define GL_LINK_STATUS                    0x8B82
#define GL_CLAMP_TO_EDGE                  0x812F
#define GL_TEXTURE0                       0x84C0
#define GL_FRAMEBUFFER                    0x8D40
#define GL_COLOR_ATTACHMENT0              0x8CE0
#define GL_FRAMEBUFFER_COMPLETE           0x8CD5
#define GL_RG                             0x8227
#define GL_RED                            0x1903
#endif

typedef void     (APIENTRY *PFN_glActiveTexture)(GLenum);
typedef void     (APIENTRY *PFN_glAttachShader)(GLuint, GLuint);
typedef void     (APIENTRY *PFN_glBindAttribLocation)(GLuint, GLuint, const GLchar *);
typedef void     (APIENTRY *PFN_glBindBuffer)(GLenum, GLuint);
typedef void     (APIENTRY *PFN_glBindFramebuffer)(GLenum, GLuint);
typedef void     (APIENTRY *PFN_glBlendFuncSeparate)(GLenum, GLenum, GLenum, GLenum);
typedef void     (APIENTRY *PFN_glBufferData)(GLenum, GLsizeiptr, const void *, GLenum);
typedef void     (APIENTRY *PFN_glBufferSubData)(GLenum, GLintptr, GLsizeiptr, const void *);
typedef GLenum   (APIENTRY *PFN_glCheckFramebufferStatus)(GLenum);
typedef void     (APIENTRY *PFN_glCompileShader)(GLuint);
typedef GLuint   (APIENTRY *PFN_glCreateProgram)(void);
typedef GLuint   (APIENTRY *PFN_glCreateShader)(GLenum);
typedef void     (APIENTRY *PFN_glDeleteFramebuffers)(GLsizei, const GLuint *);
typedef void     (APIENTRY *PFN_glDeleteBuffers)(GLsizei, const GLuint *);
typedef void     (APIENTRY *PFN_glDeleteProgram)(GLuint);
typedef void     (APIENTRY *PFN_glDeleteShader)(GLuint);
typedef void     (APIENTRY *PFN_glDisableVertexAttribArray)(GLuint);
typedef void     (APIENTRY *PFN_glEnableVertexAttribArray)(GLuint);
typedef void     (APIENTRY *PFN_glFramebufferTexture2D)(GLenum, GLenum, GLenum, GLuint, GLint);
typedef void     (APIENTRY *PFN_glGenBuffers)(GLsizei, GLuint *);
typedef void     (APIENTRY *PFN_glGenFramebuffers)(GLsizei, GLuint *);
typedef GLint    (APIENTRY *PFN_glGetAttribLocation)(GLuint, const GLchar *);
typedef void     (APIENTRY *PFN_glGetProgramInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef void     (APIENTRY *PFN_glGetProgramiv)(GLuint, GLenum, GLint *);
typedef void     (APIENTRY *PFN_glGetShaderInfoLog)(GLuint, GLsizei, GLsizei *, GLchar *);
typedef void     (APIENTRY *PFN_glGetShaderiv)(GLuint, GLenum, GLint *);
typedef GLint    (APIENTRY *PFN_glGetUniformLocation)(GLuint, const GLchar *);
typedef void     (APIENTRY *PFN_glLinkProgram)(GLuint);
typedef void     (APIENTRY *PFN_glShaderSource)(GLuint, GLsizei, const GLchar *const *, const GLint *);
typedef void     (APIENTRY *PFN_glUniform1f)(GLint, GLfloat);
typedef void     (APIENTRY *PFN_glUniform1i)(GLint, GLint);
typedef void     (APIENTRY *PFN_glUniform2f)(GLint, GLfloat, GLfloat);
typedef void     (APIENTRY *PFN_glUniform4f)(GLint, GLfloat, GLfloat, GLfloat, GLfloat);
typedef void     (APIENTRY *PFN_glUseProgram)(GLuint);
typedef void     (APIENTRY *PFN_glVertexAttribPointer)(GLuint, GLint, GLenum, GLboolean, GLsizei, const void *);

extern PFN_glActiveTexture            sb_glActiveTexture;
extern PFN_glAttachShader             sb_glAttachShader;
extern PFN_glBindAttribLocation       sb_glBindAttribLocation;
extern PFN_glBindBuffer               sb_glBindBuffer;
extern PFN_glBindFramebuffer          sb_glBindFramebuffer;
extern PFN_glBlendFuncSeparate        sb_glBlendFuncSeparate;
extern PFN_glBufferData               sb_glBufferData;
extern PFN_glBufferSubData            sb_glBufferSubData;
extern PFN_glCheckFramebufferStatus   sb_glCheckFramebufferStatus;
extern PFN_glCompileShader            sb_glCompileShader;
extern PFN_glCreateProgram            sb_glCreateProgram;
extern PFN_glCreateShader             sb_glCreateShader;
extern PFN_glDeleteFramebuffers       sb_glDeleteFramebuffers;
extern PFN_glDeleteBuffers            sb_glDeleteBuffers;
extern PFN_glDeleteProgram            sb_glDeleteProgram;
extern PFN_glDeleteShader             sb_glDeleteShader;
extern PFN_glDisableVertexAttribArray sb_glDisableVertexAttribArray;
extern PFN_glEnableVertexAttribArray  sb_glEnableVertexAttribArray;
extern PFN_glFramebufferTexture2D     sb_glFramebufferTexture2D;
extern PFN_glGenBuffers               sb_glGenBuffers;
extern PFN_glGenFramebuffers          sb_glGenFramebuffers;
extern PFN_glGetAttribLocation        sb_glGetAttribLocation;
extern PFN_glGetProgramInfoLog        sb_glGetProgramInfoLog;
extern PFN_glGetProgramiv             sb_glGetProgramiv;
extern PFN_glGetShaderInfoLog         sb_glGetShaderInfoLog;
extern PFN_glGetShaderiv              sb_glGetShaderiv;
extern PFN_glGetUniformLocation       sb_glGetUniformLocation;
extern PFN_glLinkProgram              sb_glLinkProgram;
extern PFN_glShaderSource             sb_glShaderSource;
extern PFN_glUniform1f                sb_glUniform1f;
extern PFN_glUniform1i                sb_glUniform1i;
extern PFN_glUniform2f                sb_glUniform2f;
extern PFN_glUniform4f                sb_glUniform4f;
extern PFN_glUseProgram               sb_glUseProgram;
extern PFN_glVertexAttribPointer      sb_glVertexAttribPointer;

#define glActiveTexture            sb_glActiveTexture
#define glAttachShader             sb_glAttachShader
#define glBindAttribLocation       sb_glBindAttribLocation
#define glBindBuffer               sb_glBindBuffer
#define glBindFramebuffer          sb_glBindFramebuffer
#define glBlendFuncSeparate        sb_glBlendFuncSeparate
#define glBufferData               sb_glBufferData
#define glBufferSubData            sb_glBufferSubData
#define glCheckFramebufferStatus   sb_glCheckFramebufferStatus
#define glCompileShader            sb_glCompileShader
#define glCreateProgram            sb_glCreateProgram
#define glCreateShader             sb_glCreateShader
#define glDeleteFramebuffers       sb_glDeleteFramebuffers
#define glDeleteBuffers            sb_glDeleteBuffers
#define glDeleteProgram            sb_glDeleteProgram
#define glDeleteShader             sb_glDeleteShader
#define glDisableVertexAttribArray sb_glDisableVertexAttribArray
#define glEnableVertexAttribArray  sb_glEnableVertexAttribArray
#define glFramebufferTexture2D     sb_glFramebufferTexture2D
#define glGenBuffers               sb_glGenBuffers
#define glGenFramebuffers          sb_glGenFramebuffers
#define glGetAttribLocation        sb_glGetAttribLocation
#define glGetProgramInfoLog        sb_glGetProgramInfoLog
#define glGetProgramiv             sb_glGetProgramiv
#define glGetShaderInfoLog         sb_glGetShaderInfoLog
#define glGetShaderiv              sb_glGetShaderiv
#define glGetUniformLocation       sb_glGetUniformLocation
#define glLinkProgram              sb_glLinkProgram
#define glShaderSource             sb_glShaderSource
#define glUniform1f                sb_glUniform1f
#define glUniform1i                sb_glUniform1i
#define glUniform2f                sb_glUniform2f
#define glUniform4f                sb_glUniform4f
#define glUseProgram               sb_glUseProgram
#define glVertexAttribPointer      sb_glVertexAttribPointer

int gl_win_load(void);

#endif
