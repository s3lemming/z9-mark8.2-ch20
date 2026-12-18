/* Own status/timer only. Original group4A owns every displayed pixel. */
#ifndef M8_PRECAPTURE_ICON_H
#define M8_PRECAPTURE_ICON_H
struct m8_precapture_icon {
    uint64_t half_since_us;
    uint32_t generation,expired,expiry_count,state_reads,last_state,admission;
    uint32_t priority_applied,priority_refresh_queued;
    uint64_t deferred_writer[32];
};
_Static_assert(sizeof(struct m8_precapture_icon)==296,"Preserve proven CH runtime/slot allocation ABI");
#endif
