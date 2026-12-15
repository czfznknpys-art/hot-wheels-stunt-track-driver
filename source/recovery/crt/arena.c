/* Arena-relative addresses preserve the twelve-byte free block header.
   Offset zero is null. All heaps belong to one caller-owned aligned store. */
#include <stdint.h>
#include <stddef.h>

typedef struct {
    uint32_t size, prev, next;
} FreeBlock;
typedef struct {
    uint32_t size, prev, next;
    uint32_t rover, earlier_max, largest, used, available;
    FreeBlock sentinel;
} Arena;

_Static_assert(sizeof(Arena) == 44, "arena header");
_Static_assert(sizeof(FreeBlock) == 12, "free block header");

static FreeBlock *block_at(uint8_t *store, uint32_t p)
{
    return (FreeBlock *)(store + p);
}

uint32_t crt_arena_link(uint8_t *store, uint32_t *root, uint32_t base)
{
    Arena *h = (Arena *)(store + base);
    uint32_t prev = 0, next = *root;
    while (next && next <= base) {
        prev = next;
        next = ((Arena *)(store + next))->next;
    }
    h->prev = prev;
    h->next = next;
    if (!prev) *root = base;
    else ((Arena *)(store + prev))->next = base;
    if (next) ((Arena *)(store + next))->prev = base;
    uint32_t sentinel = base + offsetof(Arena,sentinel);
    h->sentinel = (FreeBlock){0,sentinel,sentinel};
    h->rover = sentinel;
    h->earlier_max = h->used = h->available = 0;
    uint32_t first = base + sizeof(Arena);
    block_at(store,first)->size = h->size - sizeof(Arena);
    *(uint32_t *)(store + base + h->size) = UINT32_MAX;
    return first;
}

static void insert_between(uint8_t *store,uint32_t offset,uint32_t prev,uint32_t next)
{
    FreeBlock *b = block_at(store,offset);
    b->prev = prev;
    b->next = next;
    block_at(store,prev)->next = offset;
    block_at(store,next)->prev = offset;
}

static void unlink_block(uint8_t *store,const FreeBlock *b)
{
    block_at(store,b->prev)->next = b->next;
    block_at(store,b->next)->prev = b->prev;
}

uint32_t crt_arena_take(uint8_t *store, uint32_t base, uint32_t size)
{
    Arena *h = (Arena *)(store + base);
    if (!size || size > UINT32_MAX - 11) return 0;
    uint32_t need = (size + 11u) & ~7u;
    if (need < 16) need = 16;
    if (need > h->largest) return 0;
    uint32_t best = h->earlier_max, pos = h->rover;
    if (need <= best) {
        best = 0;
        pos = h->sentinel.next;
    }
    const uint32_t stop = base + offsetof(Arena,sentinel);
    do {
        FreeBlock *b = block_at(store,pos);
        if (need <= b->size) {
            h->earlier_max = best;
            ++h->used;
            if (b->size - need < 16) {
                h->rover = b->prev;
                --h->available;
                unlink_block(store,b);
            } else {
                h->rover = pos + need;
                block_at(store,h->rover)->size = b->size - need;
                b->size = need;
                insert_between(store,h->rover,b->prev,b->next);
            }
            b->size |= 1;
            return pos + 4;
        }
        if (best < b->size) best = b->size;
        pos = b->next;
    } while (pos != stop);
    h->largest = best;
    return 0;
}

void crt_arena_release(uint8_t *store, uint32_t base, uint32_t ptr)
{
    if (!ptr) return;
    Arena *h = (Arena *)(store + base);
    uint32_t pos = ptr - 4;
    FreeBlock *b = block_at(store,pos);
    if (!(b->size & 1)) return;
    b->size &= ~1u;
    uint32_t next = pos + b->size;
    if (!(*(uint32_t *)(store + next) & 1)) {
        FreeBlock *right = block_at(store,next);
        if (next == h->rover) h->rover = pos;
        b->size += right->size;
        next = right->next;
        unlink_block(store,right);
        --h->available;
    } else {
        /* The retail code also walks allocated headers as a search shortcut.
           The address-ordered free list gives the same insertion point. */
        uint32_t stop = base + offsetof(Arena,sentinel);
        next = h->sentinel.next;
        while (next != stop && next < pos) next = block_at(store,next)->next;
    }
    uint32_t prev = block_at(store,next)->prev;
    FreeBlock *left = block_at(store,prev);
    if (prev + left->size == pos) {
        left->size += b->size;
        if (h->rover == pos) h->rover = prev;
        pos = prev;
        b = left;
    } else {
        ++h->available;
        insert_between(store,pos,prev,next);
    }
    --h->used;
    if (pos < h->rover && b->size > h->earlier_max) h->earlier_max = b->size;
    if (b->size > h->largest) h->largest = b->size;
}

typedef struct {
    uint8_t *store;
    uint32_t first, minimum;
    int enabled, mode;
    uint32_t (*reserve)(uint32_t);
    void (*prepare)(void);
} ArenaPool;

int crt_heap_extent(uint32_t *size, uint32_t minimum);

int crt_grow(ArenaPool *pool, uint32_t size)
{
    if (!pool->enabled || pool->mode == -2 || !crt_heap_extent(&size,pool->minimum)) return 0;
    uint32_t base = pool->reserve(size);
    if (!base || size < 60) return 0;
    Arena *h = (Arena *)(pool->store + base);
    h->size = size - 4;
    uint32_t block = crt_arena_link(pool->store,&pool->first,base);
    block_at(pool->store,block)->size |= 1;
    h->largest = UINT32_MAX;
    ++h->used;
    crt_arena_release(pool->store,base,block+4);
    return 1;
}

int crt_prepare_grow(ArenaPool *pool,uint32_t size)
{
    pool->prepare();
    return crt_grow(pool,size);
}
