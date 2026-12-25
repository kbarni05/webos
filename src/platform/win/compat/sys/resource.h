#ifndef SB_WIN_SYS_RESOURCE_H
#define SB_WIN_SYS_RESOURCE_H
#define PRIO_PROCESS 0
struct rusage { struct timeval ru_utime, ru_stime; long ru_maxrss; };
#define RUSAGE_SELF 0
static inline int setpriority(int which, int who, int prio) { (void)which; (void)who; (void)prio; return 0; }
static inline int getrusage(int who, struct rusage *u) { (void)who; if (u) memset(u, 0, sizeof *u); return 0; }
#endif
