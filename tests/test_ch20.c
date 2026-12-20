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

/* Drive the real counter header with a single in-memory property. The post
 * key and drain generation are inputs here, not simulations of GPIO edges. */
enum { PHOTO_COUNT = 0x4505 };
static struct runtime {
    uint32_t counter_active, counter_busy, counter_shadow, counter_request_shadow;
    uint32_t faults, generation, precycle, full, drain;
    uint64_t trigger_us, post_key;
} camera;
static struct {
    uint32_t initialization, magic;
    struct runtime *allocation;
} anchor = {2, 0x4d384a31, &camera};
static uint32_t published, writes, metadata_count;

static uint32_t native_read(uint32_t property)
{
    assert(property == PHOTO_COUNT);
    return published;
}

static uint32_t native_write(uint32_t property, uint32_t value)
{
    assert(property == PHOTO_COUNT);
    ++writes;
    published = value;
    return 1;
}

static uint32_t read32(uintptr_t address)
{
    assert(address == (uintptr_t)&metadata_count);
    return metadata_count;
}

static int m8_native_wait_tick(unsigned ticks)
{
    assert(ticks == 1);
    return 1;  /* Interrupt the wait if the test holds the lock. */
}

#define ANCHOR (&anchor)
#define M8_DIRECT(address, type) service_##address
#define service_0x40ec7ca0 native_read
#define service_0x40ec7cd8 native_write
#define M82_DRAIN(p) ((p)->drain)
#define m82_post_key(p) ((p)->post_key)
#define receipt(p, entry, event) ((void)0)
#include "ch_precapture_counter.h"

static void counter_ownership(void)
{
    camera = (struct runtime){.precycle = 1};
    published = 20;
    writes = 0;
    counter_begin(&camera);
    assert(m8_counter_write(PHOTO_COUNT, 23));
    assert(m8_counter_read(PHOTO_COUNT) == 23);
    assert(m8_counter_request_read(PHOTO_COUNT) == 23);
    assert(published == 20 && writes == 0);

    /* Cancel the rolling acquisition. An ordinary shot must see and advance
     * the native count without incrementing the private request serial. */
    camera.precycle = camera.counter_active = 0;
    assert(m8_counter_read(PHOTO_COUNT) == 20);
    assert(m8_counter_request_read(PHOTO_COUNT) == 20);
    assert(m8_counter_write(PHOTO_COUNT, 21));
    assert(published == 21 && writes == 1);
    camera.precycle = 1;
    counter_begin(&camera);
    assert(m8_counter_read(PHOTO_COUNT) == 21);
    assert(m8_counter_request_read(PHOTO_COUNT) == 23);
    assert(m8_counter_write(PHOTO_COUNT, 22));
    assert(m8_counter_request_read(PHOTO_COUNT) == 24);

    /* An accepted writer can publish once. Older callbacks cannot rewind. */
    uintptr_t metadata = (uintptr_t)&metadata_count - 0x250c;
    assert(!counter_commit(&camera, 0));
    metadata_count = 22;
    assert(counter_commit(&camera, metadata));
    metadata_count = 21;
    assert(counter_commit(&camera, metadata));
    assert(published == 22 && writes == 2);
    camera.precycle = camera.counter_active = 0;
    assert(m8_counter_write(PHOTO_COUNT, 25));
    camera.precycle = 1;
    counter_begin(&camera);
    assert(m8_counter_request_read(PHOTO_COUNT) == 25);

    /* A failed lock acquisition must not release another owner's lock. */
    camera.counter_busy = 1;
    assert(!m8_counter_write(PHOTO_COUNT, 26));
    assert(camera.counter_busy && camera.faults == 1);
    assert(m8_counter_request_read(PHOTO_COUNT) == 25 && published == 25);
}

static void counter_publication(void)
{
    const uint64_t key = (UINT64_C(1) << 32) + 10;
    const struct {
        uint64_t trigger, post;
        uint32_t full, drain, publish;
    } cases[] = {
        {key, key, 1, 0, 1},  /* Matching hold */
        {key, key, 0, 6, 1},  /* Tail of the released generation */
        {key, key, 0, 5, 0},  /* Old drain */
        {key, key, 0, 0, 0},  /* Rolling again */
        {key,  10, 0, 6, 0},  /* Same low word, different trigger */
        {key,   0, 1, 0, 0},  /* No numbered post stream yet */
        {  0,   0, 0, 6, 0},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        camera = (struct runtime){
            .generation = 6, .precycle = 1, .full = cases[i].full,
            .drain = cases[i].drain, .trigger_us = cases[i].trigger,
            .post_key = cases[i].post,
        };
        published = 118;
        writes = 0;
        counter_begin(&camera);
        assert(m8_counter_write(PHOTO_COUNT, 119));
        assert(m8_counter_read(PHOTO_COUNT) == 119);
        assert(published == 118 + cases[i].publish && writes == cases[i].publish);
        assert(!camera.counter_busy && !camera.faults);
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
    counter_ownership();
    counter_publication();
    puts("PASS: CH20 settings, admission, timing, signal and counter helpers");
    return 0;
}
