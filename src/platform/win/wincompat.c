/* Native Win32 implementations of POSIX pthreads, Winsock helpers, dlfcn, getifaddrs, mmap, and statvfs. */
#include <sys/socket.h>
#include <iphlpapi.h>
#include <windows.h>
#include <process.h>
#include <io.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <pthread.h>
#include <dlfcn.h>
#include <ifaddrs.h>
#include <sys/mman.h>
#include <sys/statvfs.h>

/* ---- Winsock init & socket/fd helpers ----------------------------------------------------- */
void sb_win_net_init(void) {
  static int done = 0;
  if (done) return;
  done = 1;
  WSADATA wd;
  WSAStartup(MAKEWORD(2, 2), &wd);
}

int sb_win_errno_from_wsa(void) {
  int e = WSAGetLastError();
  switch (e) {
    case 0: return 0;
    case WSAEWOULDBLOCK: return EAGAIN;
    case WSAEINPROGRESS: return EINPROGRESS;
    case WSAECONNRESET:  return ECONNRESET;
    case WSAECONNREFUSED: return ECONNREFUSED;
    case WSAETIMEDOUT:   return ETIMEDOUT;
    case WSAEINTR:       return EINTR;
    default: return EIO;
  }
}

int sb_win_fcntl(int fd, int cmd, ...) {
  va_list ap;
  va_start(ap, cmd);
  int arg = (cmd == F_SETFL) ? va_arg(ap, int) : 0;
  va_end(ap);
  if (cmd == F_GETFL) return 0;
  if (cmd == F_SETFL) {
    u_long nb = (arg & O_NONBLOCK) ? 1 : 0;
    if (ioctlsocket((SOCKET)fd, FIONBIO, &nb) == 0) return 0;
    return -1;
  }
  return 0;
}

#undef close
#undef recv
#undef send
#undef setsockopt
#undef getsockopt

int sb_win_close_fd_or_sock(int fd) {
  if (fd < 0) return -1;
  int type = 0, len = sizeof type;
  if (getsockopt((SOCKET)fd, SOL_SOCKET, SO_TYPE, (char *)&type, &len) == 0)
    return closesocket((SOCKET)fd);
  return _close(fd);
}

/* POSIX-atomic rename replacement: overwrites existing target file on Windows */
int sb_win_rename(const char *oldpath, const char *newpath) {
  if (!oldpath || !newpath) return -1;
  if (MoveFileExA(oldpath, newpath, MOVEFILE_REPLACE_EXISTING)) return 0;
  errno = EACCES;
  return -1;
}

ssize_t sb_win_recv(int fd, void *buf, size_t len, int flags) {
  int dw = flags & MSG_DONTWAIT;
  flags &= ~MSG_DONTWAIT;
  if (dw) {
    struct pollfd pf = { (SOCKET)fd, POLLIN, 0 };
    if (WSAPoll(&pf, 1, 0) == 0) { errno = EAGAIN; return -1; }
  }
  int r = recv((SOCKET)fd, (char *)buf, (int)(len > 0x7fffffff ? 0x7fffffff : len), flags);
  if (r < 0) errno = sb_win_errno_from_wsa();
  return r;
}

ssize_t sb_win_send(int fd, const void *buf, size_t len, int flags) {
  flags &= ~(MSG_DONTWAIT | MSG_NOSIGNAL);
  int r = send((SOCKET)fd, (const char *)buf, (int)(len > 0x7fffffff ? 0x7fffffff : len), flags);
  if (r < 0) errno = sb_win_errno_from_wsa();
  return r;
}

int sb_win_setsockopt(int fd, int level, int optname, const void *optval, socklen_t optlen) {
  return setsockopt((SOCKET)fd, level, optname, (const char *)optval, optlen);
}

int sb_win_getsockopt(int fd, int level, int optname, void *optval, socklen_t *optlen) {
  return getsockopt((SOCKET)fd, level, optname, (char *)optval, optlen);
}

/* ---- dlfcn -------------------------------------------------------------------------------- */
static char dlErrBuf[128];
void *dlopen(const char *path, int mode) {
  if (!path) return (void *)GetModuleHandleA(NULL);
  if (mode & RTLD_NOLOAD) return (void *)GetModuleHandleA(path);
  HMODULE h = LoadLibraryA(path);
  if (!h) snprintf(dlErrBuf, sizeof dlErrBuf, "LoadLibrary(%s) failed (%lu)", path, (unsigned long)GetLastError());
  return (void *)h;
}

long sb_win_sysconf(int name) {
  SYSTEM_INFO si; GetSystemInfo(&si);
  if (name == _SC_PAGESIZE) return (long)si.dwPageSize;
  if (name == _SC_NPROCESSORS_ONLN) return (long)si.dwNumberOfProcessors;
  return 1;
}

int sb_win_utimensat(int dirfd, const char *path, const struct timespec times[2], int flags) {
  (void)dirfd; (void)flags;
  if (!path) return -1;
  HANDLE h = CreateFileA(path, FILE_WRITE_ATTRIBUTES, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
                         NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
  if (h == INVALID_HANDLE_VALUE) return -1;
  FILETIME nowFt, atFt, mtFt;
  GetSystemTimeAsFileTime(&nowFt);
  const FILETIME *pAt = NULL, *pMt = NULL;
  if (!times) { pAt = &nowFt; pMt = &nowFt; }
  else {
    if (times[0].tv_nsec == UTIME_NOW) pAt = &nowFt;
    else if (times[0].tv_nsec != UTIME_OMIT) {
      ULARGE_INTEGER u; u.QuadPart = ((ULONGLONG)times[0].tv_sec + 11644473600ULL) * 10000000ULL + (ULONGLONG)(times[0].tv_nsec / 100);
      atFt.dwLowDateTime = u.LowPart; atFt.dwHighDateTime = u.HighPart; pAt = &atFt;
    }
    if (times[1].tv_nsec == UTIME_NOW) pMt = &nowFt;
    else if (times[1].tv_nsec != UTIME_OMIT) {
      ULARGE_INTEGER u; u.QuadPart = ((ULONGLONG)times[1].tv_sec + 11644473600ULL) * 10000000ULL + (ULONGLONG)(times[1].tv_nsec / 100);
      mtFt.dwLowDateTime = u.LowPart; mtFt.dwHighDateTime = u.HighPart; pMt = &mtFt;
    }
  }
  BOOL ok = SetFileTime(h, NULL, pAt, pMt);
  CloseHandle(h);
  return ok ? 0 : -1;
}
void *dlsym(void *handle, const char *sym) {
  return (void *)GetProcAddress((HMODULE)handle, sym);
}
int dlclose(void *handle) { return handle ? (FreeLibrary((HMODULE)handle) ? 0 : -1) : 0; }
const char *dlerror(void) { return dlErrBuf; }

/* ---- getifaddrs via GetAdaptersAddresses (LAN IP for Cast & phone pairing QR) ------------- */
int getifaddrs(struct ifaddrs **ifap) {
  if (!ifap) return -1;
  *ifap = NULL;
  ULONG sz = 16384;
  PIP_ADAPTER_ADDRESSES buf = (PIP_ADAPTER_ADDRESSES)malloc(sz);
  if (!buf) return -1;
  if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, buf, &sz) == ERROR_BUFFER_OVERFLOW) {
    free(buf);
    buf = (PIP_ADAPTER_ADDRESSES)malloc(sz);
    if (!buf) return -1;
  }
  if (GetAdaptersAddresses(AF_INET, GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER, NULL, buf, &sz) != NO_ERROR) {
    free(buf);
    return -1;
  }
  struct ifaddrs *head = NULL, *tail = NULL;
  for (PIP_ADAPTER_ADDRESSES a = buf; a; a = a->Next) {
    unsigned fl = (a->OperStatus == IfOperStatusUp ? (IFF_UP | IFF_RUNNING) : 0) |
                  (a->IfType == IF_TYPE_SOFTWARE_LOOPBACK ? IFF_LOOPBACK : 0);
    for (PIP_ADAPTER_UNICAST_ADDRESS u = a->FirstUnicastAddress; u; u = u->Next) {
      if (!u->Address.lpSockaddr || u->Address.lpSockaddr->sa_family != AF_INET) continue;
      struct ifaddrs *n = (struct ifaddrs *)calloc(1, sizeof *n);
      if (!n) continue;
      n->ifa_name = _strdup(a->AdapterName ? a->AdapterName : "eth");
      n->ifa_flags = fl;
      n->ifa_addr = (struct sockaddr *)malloc(sizeof(struct sockaddr_in));
      if (n->ifa_addr) memcpy(n->ifa_addr, u->Address.lpSockaddr, sizeof(struct sockaddr_in));
      if (!head) head = tail = n;
      else { tail->ifa_next = n; tail = n; }
    }
  }
  free(buf);
  *ifap = head;
  return 0;
}

void freeifaddrs(struct ifaddrs *ifa) {
  while (ifa) {
    struct ifaddrs *nx = ifa->ifa_next;
    free(ifa->ifa_name);
    free(ifa->ifa_addr);
    free(ifa->ifa_netmask);
    free(ifa);
    ifa = nx;
  }
}

/* ---- Read-only mmap (used by text.c system font fallback) --------------------------------- */
void *mmap(void *addr, size_t len, int prot, int flags, int fd, long offset) {
  (void)addr; (void)prot; (void)flags; (void)offset;
  HANDLE fh = (HANDLE)_get_osfhandle(fd);
  if (fh == INVALID_HANDLE_VALUE) return MAP_FAILED;
  HANDLE mh = CreateFileMappingA(fh, NULL, PAGE_READONLY, 0, 0, NULL);
  if (!mh) return MAP_FAILED;
  void *p = MapViewOfFile(mh, FILE_MAP_READ, 0, 0, len);
  CloseHandle(mh);
  return p ? p : MAP_FAILED;
}
int munmap(void *addr, size_t len) {
  (void)len;
  return UnmapViewOfFile(addr) ? 0 : -1;
}

/* ---- statvfs via GetDiskFreeSpaceExA ------------------------------------------------------ */
int statvfs(const char *path, struct statvfs *buf) {
  if (!path || !buf) return -1;
  ULARGE_INTEGER avail, total, freeb;
  if (!GetDiskFreeSpaceExA(path, &avail, &total, &freeb)) return -1;
  memset(buf, 0, sizeof *buf);
  buf->f_bsize = 4096;
  buf->f_frsize = 4096;
  buf->f_blocks = total.QuadPart / 4096ULL;
  buf->f_bfree  = freeb.QuadPart / 4096ULL;
  buf->f_bavail = avail.QuadPart / 4096ULL;
  return 0;
}
