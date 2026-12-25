#ifndef SB_WIN_SYS_MMAN_H
#define SB_WIN_SYS_MMAN_H
#include <stddef.h>
#include <stdint.h>
#define PROT_READ   1
#define PROT_WRITE  2
#define MAP_SHARED  1
#define MAP_PRIVATE 2
#define MAP_FAILED  ((void *)(intptr_t)-1)
void *mmap(void *addr, size_t len, int prot, int flags, int fd, long offset);
int   munmap(void *addr, size_t len);
#endif
