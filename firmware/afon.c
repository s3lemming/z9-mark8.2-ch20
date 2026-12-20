/* R21 AF-ON bridge, 5.32 ROM ABI. No native AF state writes. */
#include <stdint.h>
#include <stddef.h>

extern void ch_gpio(uint32_t, uint64_t);
extern int ch_allowed(void);
extern int ch_af_half(uint32_t);
extern int ch_af_live(void);
extern int ch_direct(uint64_t level);
extern void ch_original(uint32_t,uint64_t);
extern uint64_t af_press_body(uint32_t);
extern uint64_t af_release_body(uint32_t);
#ifndef CH20_HOST_TEST
#define INPUT ((const volatile uint32_t *)(uintptr_t)0xa03da6a58ULL)
#define AF_SOURCES (*(const volatile uint32_t *)(uintptr_t)0xa03242c84ULL)
/* Last, previously reserved word of the zero-initialized 32-byte CH anchor.
 * The task allocation and ownership flags belong to CH20. */
#define CONTACTS ((uint32_t *)(uintptr_t)0xa04e3dfdcULL)
#endif
enum {
    REAR=1, ASSIGNED=2, HALF=4, AREA_AF=32, VERTICAL=64,
    AF_KEYS=REAR|ASSIGNED|AREA_AF|VERTICAL,
    HALF_KEYS=AF_KEYS|HALF, FULL=128, DISPATCHING=256, FULL_EDGE=512
};
static inline uint32_t current(void) {
    return __atomic_load_n(CONTACTS,__ATOMIC_ACQUIRE);
}
static inline int publish(uint32_t *was,uint32_t next) {
    return __atomic_compare_exchange_n(CONTACTS,was,next,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}
/* AF callbacks and GPIO may nest. Only the caller claiming DISPATCHING
 * enters CH20. Concurrent producers publish their desired level and
 * return without waiting for a native callback. Consecutive changes to
 * the physical full contact alternate, so keep the count as well as its
 * level. A withdrawn, unissued half alone need not start acquisition. */
static void contact(uint32_t bit, int down) {
    uint32_t old=current(), next;
    do {
        if (!!(old&bit)==down) return;
        /* No call to a setting service while publishing a new source. */
        if (down && (bit&AF_KEYS) && !ch_af_live()) return;
        next=(old^bit)|DISPATCHING;
        if (bit==FULL) next+=FULL_EDGE;
    } while (!publish(&old,next));
    if (old&DISPATCHING) return;
    int half=!!(old&HALF_KEYS), full=!!(old&FULL);
    uint32_t admitted=old&AF_KEYS;
    for (;;) {
        old=current();
        /* Nested real HALF/FULL can invalidate a failed AF-only CAS.
         * Keep already admitted AF sources until their natural release.
         * Re-evaluate any new aliases on the merged snapshot, including
         * immediately after dispatch of a possibly blocked real half. */
        admitted &= old;
        uint32_t added=(old&AF_KEYS)&~admitted;
        if (added && !ch_af_live()) {
            (void)publish(&old,old & ~added);
            continue;
        }
        int want=!!(old&HALF_KEYS);
        if (!half && want) {
            /* An AF-only alias can cross into quarantine after the
             * original AF call. Only discard the rejected snapshot.
             * A concurrent HALF/FULL or source change forces a new read. */
            if (old&HALF) ch_gpio(INPUT[0],1);
            else if (!ch_af_half(INPUT[0])) {
                (void)publish(&old,old & ~AF_KEYS);
                continue;
            } else admitted |= old&AF_KEYS;
            half=1;
        } else if (old>=FULL_EDGE) {
            if (!publish(&old,old-FULL_EDGE)) continue;
            full=!full;
            ch_gpio(INPUT[1],full);
        } else if (half && !want) {
            half=0;
            ch_gpio(INPUT[0],0);
        } else if (publish(&old,old & ~DISPATCHING)) return;
    }
}
void gpio_entry(uint32_t line,uint64_t level) {
    /* Keep every native edge (including duplicates) when idle.
     * Settings can yield, so sample merged contacts again before handoff.
     * A held AF alias or physical press always keeps its matching up. */
    uint32_t bit=line==INPUT[0]?HALF:line==INPUT[1]?FULL:0;
    if (level>1 || !bit || (!current() && ch_direct(level) && !current()))
        ch_original(line,level);
    else contact(bit,(int)level);
}
/* A source is acquired only after its real AF request has returned.
 * Do not re-interpret the half-press/remote AF bit as an AF-ON command.
 * Only removal of a source that we admitted can end a hold. */
static int supported(uint32_t source) {
    return source==REAR || source==ASSIGNED || source==VERTICAL || source==AREA_AF;
}
uint64_t af_down(uint32_t source) {
    uint64_t result=af_press_body(source);
    if (supported(source) && (AF_SOURCES & source) && ch_allowed() &&
        (AF_SOURCES & source)) contact(source,1);
    return result;
}
uint64_t af_up(uint32_t source) {
    uint64_t result=af_release_body(source);
    if (supported(source) && !(AF_SOURCES & source)) contact(source,0);
    return result;
}
