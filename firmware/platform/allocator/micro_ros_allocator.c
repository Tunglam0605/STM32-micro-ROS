/**
  ******************************************************************************
  * @file    micro_ros_allocator.c
  * @author  Tunglam0605
  * @brief   Adapt the FreeRTOS heap to the micro-ROS allocator API.
  ******************************************************************************
  */

#include "platform/allocator/micro_ros_allocator.h"

#include <stddef.h>
#include <stdint.h>
#include <string.h>

#include "FreeRTOS.h"

typedef union {
    size_t length;
    max_align_t alignment;
} allocation_header_t;

_Static_assert(_Alignof(allocation_header_t) <= portBYTE_ALIGNMENT,
               "FreeRTOS heap alignment is insufficient");

static void *allocate(size_t size, void *state)
{
    (void)state;
    if (size > SIZE_MAX - sizeof(allocation_header_t)) {
        return NULL;
    }
    allocation_header_t *header = pvPortMalloc(sizeof(*header) + size);
    if (header == NULL) {
        return NULL;
    }
    header->length = size;
    return header + 1;
}

static void deallocate(void *pointer, void *state)
{
    (void)state;
    if (pointer != NULL) {
        vPortFree((allocation_header_t *)pointer - 1);
    }
}

static void *reallocate(void *pointer, size_t size, void *state)
{
    if (size == 0U) {
        deallocate(pointer, state);
        return NULL;
    }
    void *replacement = allocate(size, state);
    if (replacement != NULL && pointer != NULL) {
        const allocation_header_t *header = (allocation_header_t *)pointer - 1;
        memcpy(replacement, pointer, header->length < size ? header->length : size);
        deallocate(pointer, state);
    }
    return replacement;
}

static void *zero_allocate(size_t count, size_t size, void *state)
{
    if (size != 0U && count > SIZE_MAX / size) {
        return NULL;
    }
    void *pointer = allocate(count * size, state);
    if (pointer != NULL) {
        memset(pointer, 0, count * size);
    }
    return pointer;
}

rcutils_allocator_t micro_ros_allocator(void)
{
    return (rcutils_allocator_t){
        .allocate = allocate,
        .deallocate = deallocate,
        .reallocate = reallocate,
        .zero_allocate = zero_allocate,
        .state = NULL,
    };
}
