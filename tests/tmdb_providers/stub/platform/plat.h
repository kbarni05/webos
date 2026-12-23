#ifndef SB_PLAT_H
#define SB_PLAT_H
const char *plat_data_dir(void);
static inline void plat_thread_background(int prio) { (void)prio; }
#endif
