// Horizon has no dynamic loader. volk includes <dlfcn.h> for volkInitialize(), and librecomp for native mods; on
// Switch plume calls volkInitializeCustom() and native mods are unsupported, so these stubs only ever fail.
#pragma once

#define RTLD_NOW 2
#define RTLD_LOCAL 0

static inline void *dlopen(const char *file, int mode) { (void)file; (void)mode; return 0; }
static inline void *dlsym(void *handle, const char *name) { (void)handle; (void)name; return 0; }
static inline int dlclose(void *handle) { (void)handle; return 0; }
