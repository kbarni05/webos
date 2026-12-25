/* Windows process and physical memory reporting via GlobalMemoryStatusEx + GetProcessMemoryInfo. */
#include "platform/mem.h"
#include <winsock2.h>
#include <windows.h>
#include <psapi.h>
#include <stdlib.h>

int plat_mem_free_mb(void) {
  const char *e = getenv("SB_MEMFREE");
  if (e) return atoi(e);
  MEMORYSTATUSEX ms;
  ms.dwLength = sizeof ms;
  if (GlobalMemoryStatusEx(&ms)) {
    unsigned long long mb = ms.ullAvailPhys >> 20;
    return mb > 65536ULL ? 65536 : (int)mb;
  }
  return 4096;
}

void plat_mem_self(int *rssMb, int *swapMb) {
  PROCESS_MEMORY_COUNTERS pmc;
  if (GetProcessMemoryInfo(GetCurrentProcess(), &pmc, sizeof pmc)) {
    if (rssMb) *rssMb = (int)(pmc.WorkingSetSize >> 20);
    if (swapMb) *swapMb = (int)(pmc.PagefileUsage >> 20);
  } else {
    if (rssMb) *rssMb = -1;
    if (swapMb) *swapMb = -1;
  }
}
