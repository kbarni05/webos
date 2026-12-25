#ifndef SB_WIN_SYS_STATVFS_H
#define SB_WIN_SYS_STATVFS_H
#include <stdint.h>
struct statvfs {
  unsigned long f_bsize;
  unsigned long f_frsize;
  uint64_t f_blocks;
  uint64_t f_bfree;
  uint64_t f_bavail;
};
int statvfs(const char *path, struct statvfs *buf);
#endif
