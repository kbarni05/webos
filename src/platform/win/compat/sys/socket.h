#ifndef SB_WIN_SYS_SOCKET_H
#define SB_WIN_SYS_SOCKET_H

#include <winsock2.h>
#include <ws2tcpip.h>
#include <sys/types.h>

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

#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0
#endif
#ifndef MSG_DONTWAIT
#define MSG_DONTWAIT 0x40000000
#endif
#ifndef SHUT_RDWR
#define SHUT_RDWR SD_BOTH
#endif
#ifndef SHUT_WR
#define SHUT_WR SD_SEND
#endif
#ifndef SHUT_RD
#define SHUT_RD SD_RECEIVE
#endif

ssize_t sb_win_recv(int fd, void *buf, size_t len, int flags);
ssize_t sb_win_send(int fd, const void *buf, size_t len, int flags);
int sb_win_setsockopt(int fd, int level, int optname, const void *optval, socklen_t optlen);
int sb_win_getsockopt(int fd, int level, int optname, void *optval, socklen_t *optlen);
int sb_win_errno_from_wsa(void);

#define recv(s, b, l, f) sb_win_recv((int)(s), (b), (l), (f))
#define send(s, b, l, f) sb_win_send((int)(s), (b), (l), (f))
#define setsockopt(s, lv, op, v, l) sb_win_setsockopt((int)(s), (lv), (op), (v), (l))
#define getsockopt(s, lv, op, v, l) sb_win_getsockopt((int)(s), (lv), (op), (v), (l))

#endif
