#include <stddef.h>
#include <stdlib.h>

static size_t count;
#ifndef MXV_EXPECTED_LIVE_AT_LAST_ALLOCATION
#define MXV_EXPECTED_LIVE_AT_LAST_ALLOCATION 1
#endif
#ifndef MXV_EXPECTED_LIVE_AT_ALLOCATIONS
#define MXV_EXPECTED_LIVE_AT_ALLOCATIONS 0, 0, MXV_EXPECTED_LIVE_AT_LAST_ALLOCATION
#endif
static const size_t expected_live[] = {MXV_EXPECTED_LIVE_AT_ALLOCATIONS};
static void *live[sizeof(expected_live) / sizeof(expected_live[0])];

static void *record_allocation(void *ptr) {
    if (!ptr || count >= sizeof(live) / sizeof(live[0]))
        abort();
    size_t outstanding = 0;
    for (size_t i = 0; i < count; ++i)
        outstanding += live[i] != NULL;
    if (outstanding != expected_live[count])
        abort();
    live[count++] = ptr;
    return ptr;
}

void *mxv_test_malloc(size_t size) {
    return record_allocation(malloc(size));
}

void *mxv_test_calloc(size_t count, size_t size) {
    return record_allocation(calloc(count, size));
}

void mxv_test_free(void *ptr) {
    if (!ptr)
        return;
    for (size_t i = 0; i < count; ++i) {
        if (live[i] == ptr) {
            live[i] = NULL;
            free(ptr);
            return;
        }
    }
    abort();
}

int mxv_generated_main(void);

int main(void) {
    int result = mxv_generated_main();
    if (count != sizeof(live) / sizeof(live[0]))
        abort();
    for (size_t i = 0; i < count; ++i)
        if (live[i])
            abort();
    return result;
}
