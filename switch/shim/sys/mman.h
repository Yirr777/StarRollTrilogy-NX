// Horizon has no mmap. A file mapped for reading (plutovg's fonts) is read into memory instead; anonymous and
// executable mappings (sljit, for code mods, which Switch doesn't support) fail.
#pragma once

#include <stddef.h>
#include <stdlib.h>
#include <sys/types.h>
#include <unistd.h>

#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define PROT_EXEC 4
#define MAP_SHARED 1
#define MAP_PRIVATE 2
#define MAP_ANON 0x20
#define MAP_ANONYMOUS MAP_ANON
#ifndef MAP_FAILED
#define MAP_FAILED ((void *)-1)
#endif

static inline void *mmap(void *addr, size_t length, int prot, int flags, int fd, off_t offset) {
    (void)addr;
    if (fd < 0 || (flags & MAP_ANON) || (prot & (PROT_WRITE | PROT_EXEC)) || length == 0) {
        return MAP_FAILED;
    }
    void *data = malloc(length);
    if (data == NULL) {
        return MAP_FAILED;
    }
    off_t saved = lseek(fd, 0, SEEK_CUR);
    size_t done = 0;
    if (lseek(fd, offset, SEEK_SET) == offset) {
        while (done < length) {
            ssize_t n = read(fd, (char *)data + done, length - done);
            if (n <= 0) break;
            done += (size_t)n;
        }
    }
    lseek(fd, saved, SEEK_SET);
    if (done != length) {
        free(data);
        return MAP_FAILED;
    }
    return data;
}

static inline int munmap(void *addr, size_t length) {
    (void)length;
    free(addr);
    return 0;
}

static inline int mprotect(void *addr, size_t length, int prot) {
    (void)addr; (void)length; (void)prot;
    return -1;
}
