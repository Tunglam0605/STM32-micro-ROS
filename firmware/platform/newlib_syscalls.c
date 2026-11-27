#include <errno.h>
#include <stddef.h>
#include <sys/types.h>
#include <sys/stat.h>

void _init(void) {}
void _fini(void) {}

void *_sbrk(ptrdiff_t size)
{
#ifdef MICRO_ROS_MODE
    /* Newlib-nano allocates its reentrancy state on the first srand call. */
    static _Alignas(max_align_t) unsigned char heap[512];
    static ptrdiff_t used;
    if (size >= -used && size <= (ptrdiff_t)sizeof(heap) - used) {
        unsigned char *previous = heap + used;
        used += size;
        return previous;
    }
#else
    (void)size;
#endif
    errno = ENOMEM;
    return (void *)-1;
}

int _close(int file)
{
    (void)file;
    errno = EBADF;
    return -1;
}

off_t _lseek(int file, off_t offset, int origin)
{
    (void)file;
    (void)offset;
    (void)origin;
    errno = EBADF;
    return -1;
}

ssize_t _read(int file, void *buffer, size_t count)
{
    (void)file;
    (void)buffer;
    (void)count;
    errno = EBADF;
    return -1;
}

ssize_t _write(int file, const void *buffer, size_t count)
{
    (void)file;
    (void)buffer;
    (void)count;
    errno = EBADF;
    return -1;
}


int _fstat(int file, struct stat *status)
{
    (void)file;
    (void)status;
    errno = EBADF;
    return -1;
}

int _isatty(int file)
{
    (void)file;
    errno = EBADF;
    return 0;
}

int _getpid(void)
{
    return 1;
}

int _kill(int pid, int signal)
{
    (void)pid;
    (void)signal;
    errno = ESRCH;
    return -1;
}
