#include <stddef.h>
#include <stdint.h>
#include <sys/mman.h>
#include <sys/types.h>

void *zith_linux_mmap(void *address, uint64_t length, int protection, int flags, int fd,
                      int64_t offset) {
    if (length == 0 || (uint64_t)(size_t)length != length)
        return NULL;

    const off_t native_offset = (off_t)offset;
    if ((int64_t)native_offset != offset)
        return NULL;

    void *mapping = mmap(address, (size_t)length, protection, flags, fd, native_offset);
    return mapping == MAP_FAILED ? NULL : mapping;
}
