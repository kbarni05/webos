/* Force-included on Windows (SB_WIN=1) so shared C modules compile cleanly without POSIX header drift.
   Deliberately avoids <windows.h>, <winsock2.h>, and <unistd.h> so Win32/POSIX names (WORD, send, close, etc.)
   never pollute app modules that do not ask for them. */
#ifndef SB_WINPOSIX_H
#define SB_WINPOSIX_H

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef _WIN32_WINNT
#define _WIN32_WINNT 0x0A00
#endif

#include <direct.h>
#include <sys/types.h>
#include <sys/stat.h>
#include <time.h>
#include <stdint.h>
#include <stddef.h>
#include <ctype.h>
#include <string.h>
#include <stdlib.h>

/* 2-arg mkdir wrapper matching POSIX */
static inline int sb_win_mkdir(const char *path, int mode) { (void)mode; return _mkdir(path); }
#define mkdir(p, m) sb_win_mkdir((p), (m))

/* lstat & geteuid */
static inline int lstat(const char *path, struct stat *st) { return stat(path, st); }
static inline unsigned int geteuid(void) { return 0; }

/* Thread-safe localtime_r / gmtime_r */
static inline struct tm *sb_win_localtime_r(const time_t *t, struct tm *out) {
  return (localtime_s(out, t) == 0) ? out : NULL;
}
static inline struct tm *sb_win_gmtime_r(const time_t *t, struct tm *out) {
  return (gmtime_s(out, t) == 0) ? out : NULL;
}
#ifndef localtime_r
#define localtime_r(t, o) sb_win_localtime_r((t), (o))
#endif
#ifndef gmtime_r
#define gmtime_r(t, o) sb_win_gmtime_r((t), (o))
#endif

/* setenv / unsetenv */
static inline int sb_win_setenv(const char *k, const char *v, int ov) {
  if (!ov && getenv(k)) return 0;
  return _putenv_s(k, v ? v : "");
}
static inline int sb_win_unsetenv(const char *k) { return _putenv_s(k, ""); }
#ifndef setenv
#define setenv(k, v, o) sb_win_setenv((k), (v), (o))
#endif
#ifndef unsetenv
#define unsetenv(k) sb_win_unsetenv((k))
#endif

/* timegm */
#ifndef timegm
#define timegm(tm) _mkgmtime((tm))
#endif

/* memmem */
static inline void *sb_win_memmem(const void *hay, size_t hl, const void *ndl, size_t nl) {
  if (!nl) return (void *)hay;
  if (!hay || !ndl || hl < nl) return NULL;
  const unsigned char *h = (const unsigned char *)hay, *n = (const unsigned char *)ndl;
  for (size_t i = 0; i + nl <= hl; i++) {
    if (h[i] == n[0] && memcmp(h + i, n, nl) == 0) return (void *)(h + i);
  }
  return NULL;
}
#ifndef memmem
#define memmem(h, hl, n, nl) sb_win_memmem((h), (hl), (n), (nl))
#endif

/* sysconf minimal subset (implemented in wincompat.c without leaking <windows.h>) */
#ifndef _SC_PAGESIZE
#define _SC_PAGESIZE 30
#endif
#ifndef _SC_NPROCESSORS_ONLN
#define _SC_NPROCESSORS_ONLN 84
#endif
long sb_win_sysconf(int name);
#ifndef sysconf
#define sysconf(n) sb_win_sysconf((n))
#endif

/* utimensat minimal subset */
#ifndef AT_FDCWD
#define AT_FDCWD (-100)
#endif
#ifndef UTIME_NOW
#define UTIME_NOW ((1l << 30) - 1l)
#endif
#ifndef UTIME_OMIT
#define UTIME_OMIT ((1l << 30) - 2l)
#endif
int sb_win_utimensat(int dirfd, const char *path, const struct timespec times[2], int flags);
#ifndef utimensat
#define utimensat(d, p, t, f) sb_win_utimensat((d), (p), (t), (f))
#endif

/* strndup */
static inline char *sb_win_strndup(const char *s, size_t n) {
  if (!s) return NULL;
  size_t l = 0; while (l < n && s[l]) l++;
  char *r = (char *)malloc(l + 1);
  if (r) { memcpy(r, s, l); r[l] = 0; }
  return r;
}
#ifndef strndup
#define strndup(s, n) sb_win_strndup((s), (n))
#endif

/* strcasestr */
static inline char *sb_win_strcasestr(const char *hay, const char *ndl) {
  if (!hay || !ndl) return NULL;
  if (!*ndl) return (char *)hay;
  size_t nl = strlen(ndl);
  for (; *hay; hay++) {
    size_t i = 0;
    while (i < nl && hay[i] && tolower((unsigned char)hay[i]) == tolower((unsigned char)ndl[i])) i++;
    if (i == nl) return (char *)hay;
  }
  return NULL;
}
#ifndef strcasestr
#define strcasestr(h, n) sb_win_strcasestr((h), (n))
#endif

/* fcntl constants & helper */
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x0004
#endif
#ifndef F_GETFL
#define F_GETFL 3
#endif
#ifndef F_SETFL
#define F_SETFL 4
#endif
#ifndef F_GETFD
#define F_GETFD 1
#endif
#ifndef F_SETFD
#define F_SETFD 2
#endif
#ifndef FD_CLOEXEC
#define FD_CLOEXEC 1
#endif

int sb_win_fcntl(int fd, int cmd, ...);
int sb_win_close_fd_or_sock(int fd);
int sb_win_rename(const char *oldpath, const char *newpath);
void sb_win_net_init(void);

#define fcntl sb_win_fcntl
#define rename(o, n) sb_win_rename((o), (n))

#endif
