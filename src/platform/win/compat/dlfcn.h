#ifndef SB_WIN_DLFCN_H
#define SB_WIN_DLFCN_H
#define RTLD_LAZY   1
#define RTLD_NOW    2
#define RTLD_LOCAL  0
#define RTLD_GLOBAL 4
#define RTLD_NOLOAD 16
void *dlopen(const char *path, int mode);
void *dlsym(void *handle, const char *sym);
int   dlclose(void *handle);
const char *dlerror(void);
#endif
