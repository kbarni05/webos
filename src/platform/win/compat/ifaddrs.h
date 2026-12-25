#ifndef SB_WIN_IFADDRS_H
#define SB_WIN_IFADDRS_H
#include <winsock2.h>
#include <ws2tcpip.h>
#include <net/if.h>
struct ifaddrs {
  struct ifaddrs *ifa_next;
  char *ifa_name;
  unsigned int ifa_flags;
  struct sockaddr *ifa_addr;
  struct sockaddr *ifa_netmask;
};
int  getifaddrs(struct ifaddrs **ifap);
void freeifaddrs(struct ifaddrs *ifa);
#endif
