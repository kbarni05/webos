#ifndef SB_WIN_POLL_H
#define SB_WIN_POLL_H
#include <winsock2.h>
typedef ULONG nfds_t;
static inline int poll(struct pollfd *fds, nfds_t nfds, int timeout) {
  return WSAPoll(fds, nfds, timeout);
}
#endif
