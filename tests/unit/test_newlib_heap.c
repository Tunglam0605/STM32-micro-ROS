#include <assert.h>
#include <errno.h>
#include <stddef.h>
#include <stdint.h>

void *_sbrk(ptrdiff_t increment);

int main(void)
{
    const ptrdiff_t alignment = _Alignof(max_align_t);
    unsigned char *base = _sbrk(0);
    assert(base != (void *)-1 && (uintptr_t)base % alignment == 0);
    assert(_sbrk(24) == base);
    assert(_sbrk(0) == base + 24);
    assert(_sbrk(PTRDIFF_MAX) == (void *)-1 && errno == ENOMEM);
    assert(_sbrk(-25) == (void *)-1 && errno == ENOMEM);
    assert(_sbrk(-24) == base + 24);
    assert(_sbrk(0) == base);
}
