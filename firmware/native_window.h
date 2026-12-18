#ifndef M82_NATIVE_WINDOW_H
#define M82_NATIVE_WINDOW_H
#include <stdint.h>
/* Same half-open interval as the independent mark8.2 cache. Registration
 * and trigger use the native microsecond clock, never the host clock. */
static inline int m82_before(uint64_t at, uint64_t trigger) {
    return at < trigger;
}
static inline int m82_selected_time(uint64_t at, uint64_t trigger, uint64_t window) {
    return m82_before(at,trigger) && trigger-at<=window;
}
/* A RAW compose entry alone does not mean a complete frame is held.
 * A deferred native header still needs its original job after the cut. */
static inline int m82_can_signal(unsigned composed, unsigned writer, unsigned deferred) {
    return composed && writer && !deferred;
}
#endif
