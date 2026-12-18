/* Synthetic input for the shared helpers. No camera, scheduler or writer runs here. */
#include <assert.h>
#include <stdio.h>
#include "ch20_policy.h"
#include "native_window.h"

static const struct m81_settings baseline = {
    .category = 1, .quick = 1, .latch = 1, .speed_index = 19,
    .focus_setting = 2, .focus_effective = 2,
    .d2_user = UINT32_MAX, .d2_effective = UINT32_MAX, .d2_raw = UINT32_MAX,
    .duration_code = 3, .quality = 1,
};

static void settings(void)
{
    assert(m82_release_only(0, 0));
    assert(!m82_release_only(1, 0));
    assert(!m82_release_only(0, 1));
    assert(!m82_release_only(1, 1));

    struct m81_settings s = baseline;
    uint32_t *fields[] = {
        &s.category, &s.quick, &s.latch, &s.speed_index,
        &s.focus_setting, &s.focus_effective, &s.d2_user, &s.d2_effective, &s.d2_raw,
    };
    for (size_t i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
        s = baseline;
        --*fields[i];
        assert(m81_pre_target(&s) == 0);
    }
    /* The native caller adds its own quality == 1 restriction. */
    s = baseline;
    s.quality = 0;
    assert(m81_pre_target(&s) == 20);
    s.quality = 2;
    assert(m81_pre_target(&s) == 0);
}

static void admission(void)
{
    /* Both orders of commit and cancellation, with duplicate events. */
    uint32_t state = M81_OPEN;
    assert(m81_decide(&state, M81_REVOKED));
    assert(!m81_decide(&state, M81_REVOKED));
    assert(!m81_decide(&state, M81_COMMITTED));
    assert(state == M81_REVOKED);

    state = M81_OPEN;
    assert(m81_decide(&state, M81_COMMITTED));
    assert(!m81_decide(&state, M81_REVOKED));
    assert(!m81_decide(&state, M81_COMMITTED));
    assert(state == M81_COMMITTED);
}

static void windows(void)
{
    const uint32_t durations[] = {0, 300000, 500000, 1000000, 0};
    const uint32_t targets[] = {0, 6, 10, 20, 0};
    const uint64_t trigger = (UINT64_C(1) << 32) + 20000;
    struct m81_settings s = baseline;
    for (size_t i = 0; i < sizeof durations / sizeof durations[0]; ++i) {
        s.duration_code = i;
        uint32_t window = m81_duration_us(s.duration_code);
        assert(window == durations[i]);
        assert(m81_pre_target(&s) == targets[i]);
        assert(!m82_selected_time(trigger - window - 1, trigger, window));
        assert(!m82_selected_time(trigger, trigger, window));
        assert(!m82_selected_time(trigger + 1, trigger, window));
        if (window) {
            assert(m82_selected_time(trigger - window, trigger, window));
            assert(m82_selected_time(trigger - 1, trigger, window));
            /* Early full press with only 68,020 us of history. */
            assert(m82_selected_time(1000, 69020, window));
        }
    }
}

int main(void)
{
    settings();
    admission();
    windows();
    assert(m82_can_signal(1, 1, 0));
    assert(!m82_can_signal(0, 1, 0));
    assert(!m82_can_signal(1, 0, 0));
    assert(!m82_can_signal(1, 1, 1));
    puts("PASS: CH20 settings, admission, timing and signal helpers");
    return 0;
}
