/* Mark8.1 admission is evaluated before a real half press is claimed.
 * All values use the native setting/readback domains, not menu row numbers. */
#ifndef M81_CH20_POLICY_H
#define M81_CH20_POLICY_H
#include <stdint.h>

static inline int m82_release_only(uint32_t selected_a1,uint32_t resolved_1c6c)
{
    return selected_a1==0 && resolved_1c6c==0;
}

struct m81_settings {
    uint32_t category, quick, latch, speed_index;
    uint32_t focus_setting, focus_effective;
    uint32_t d2_user, d2_effective, d2_raw;
    uint32_t duration_code, quality;
};

/* One physical half press can either publish its PRE cut or lose admission.
 * The two transitions arbitrate on one word, including worker vs GPIO. */
enum m81_admission { M81_OPEN, M81_COMMITTED, M81_REVOKED };
static inline int m81_decide(uint32_t *state, enum m81_admission decision)
{
    uint32_t expected = M81_OPEN;
    return __atomic_compare_exchange_n(state,&expected,decision,0,
                                       __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
}

static inline uint32_t m81_duration_us(uint32_t code)
{
    switch (code) {
    case 1: return 300000;
    case 2: return 500000;
    case 3: return 1000000;
    default: return 0;
    }
}

static inline uint32_t m81_pre_target(const struct m81_settings *settings)
{
    if (settings->category != 1 || settings->quick != 1 || settings->latch != 1 ||
        settings->speed_index != 19 ||
        settings->focus_setting != 2 || settings->focus_effective != 2 ||
        settings->d2_user != UINT32_MAX || settings->d2_effective != UINT32_MAX ||
        settings->d2_raw != UINT32_MAX)
        return 0;
    /* The early capture engine retains the ordinary packed RAW plane. */
    if (settings->quality != 0 && settings->quality != 1)
        return 0;
    return m81_duration_us(settings->duration_code) * 20u / 1000000u;
}
#endif
