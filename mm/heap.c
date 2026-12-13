#include "heap.h"
#include "pmm.h"
#include "vmm.h"

#define HEAP_ALIGNMENT 16ULL

struct heap_block {
    size_t size;
    int free;
    struct heap_block *next;
};

static struct heap_block *heap_head = NULL;

static size_t align_size(size_t size) {
    if (size == 0 || size > ((size_t)-1 - (HEAP_ALIGNMENT - 1ULL))) {
        return 0;
    }
    return (size + HEAP_ALIGNMENT - 1) & ~(HEAP_ALIGNMENT - 1);
}

static void coalesce_blocks(void) {
    struct heap_block *curr = heap_head;
    while (curr != NULL && curr->next != NULL) {
        if (curr->free && curr->next->free) {
            size_t extra = sizeof(struct heap_block) + curr->next->size;
            if (curr->next->size > ((size_t)-1 - sizeof(struct heap_block)) ||
                curr->size > ((size_t)-1 - extra)) {
                curr = curr->next;
                continue;
            }
            curr->size += extra;
            curr->next = curr->next->next;
        } else {
            curr = curr->next;
        }
    }
}

void heap_init(void *heap_start, size_t initial_bytes) {
    if (heap_start == NULL || initial_bytes <= sizeof(struct heap_block)) {
        heap_head = NULL;
        return;
    }

    heap_head = (struct heap_block *)heap_start;
    heap_head->size = align_size(initial_bytes - sizeof(struct heap_block));
    if (heap_head->size == 0) {
        heap_head = NULL;
        return;
    }
    heap_head->free = 1;
    heap_head->next = NULL;
}

void *kmalloc(size_t size) {
    if (heap_head == NULL || size == 0) {
        return NULL;
    }

    size_t aligned = align_size(size);
    struct heap_block *curr = heap_head;
    if (aligned == 0) {
        return NULL;
    }

    while (curr != NULL) {
        if (curr->free && curr->size >= aligned) {
            if (curr->size >= aligned + sizeof(struct heap_block) + HEAP_ALIGNMENT) {
                uint8_t *split_addr = (uint8_t *)(curr + 1) + aligned;
                struct heap_block *next_block = (struct heap_block *)split_addr;
                next_block->size = curr->size - aligned - sizeof(struct heap_block);
                next_block->free = 1;
                next_block->next = curr->next;
                curr->size = aligned;
                curr->next = next_block;
            }
            curr->free = 0;
            return (void *)(curr + 1);
        }
        curr = curr->next;
    }

    return NULL;
}

void *kcalloc(size_t count, size_t size) {
    if (count == 0 || size == 0) {
        return NULL;
    }
    if (count > ((size_t)-1) / size) {
        return NULL;
    }
    size_t total = count * size;
    void *ptr = kmalloc(total);
    if (ptr == NULL) {
        return NULL;
    }
    uint8_t *bytes = (uint8_t *)ptr;
    for (size_t i = 0; i < total; i++) {
        bytes[i] = 0;
    }
    return ptr;
}

void *krealloc(void *ptr, size_t new_size) {
    if (ptr == NULL) {
        return kmalloc(new_size);
    }
    if (new_size == 0) {
        kfree(ptr);
        return NULL;
    }

    struct heap_block *block = ((struct heap_block *)ptr) - 1;
    if (block->size >= new_size) {
        return ptr;
    }

    void *replacement = kmalloc(new_size);
    if (replacement == NULL) {
        return NULL;
    }

    const uint8_t *src = (const uint8_t *)ptr;
    uint8_t *dst = (uint8_t *)replacement;
    for (size_t i = 0; i < block->size; i++) {
        dst[i] = src[i];
    }

    kfree(ptr);
    return replacement;
}

void kfree(void *ptr) {
    if (ptr == NULL || heap_head == NULL) {
        return;
    }

    struct heap_block *block = ((struct heap_block *)ptr) - 1;
    block->free = 1;
    coalesce_blocks();
}
