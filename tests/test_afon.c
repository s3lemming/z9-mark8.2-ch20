/* Run the production contact merger with synthetic key lines and callbacks. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define CH20_HOST_TEST
static const uint32_t INPUT[] = {10, 11};
static uint32_t AF_SOURCES, contacts;
#define CONTACTS (&contacts)
#include "afon.c"

static int allowed, live, direct, reject_half, nested;
static char events[16];
static size_t count;

static void record(char event)
{
    assert(count + 1 < sizeof events);
    events[count++] = event;
    events[count] = 0;
}

static void expect(const char *want)
{
    assert(strcmp(events, want) == 0);
    assert(!AF_SOURCES && !contacts);
    count = 0;
    events[0] = 0;
}

uint64_t af_press_body(uint32_t source) { AF_SOURCES |= source; return 12; }
uint64_t af_release_body(uint32_t source) { AF_SOURCES &= ~source; return 34; }
int ch_allowed(void) { return allowed; }
int ch_af_live(void) { return live; }
int ch_direct(uint64_t level) { (void)level; return direct; }
void ch_original(uint32_t line, uint64_t level)
{
    assert(line == INPUT[0] && level == 1);
    record('D');
}

void ch_gpio(uint32_t line, uint64_t level)
{
    assert(line == INPUT[0] || line == INPUT[1]);
    record(line == INPUT[0] ? (level ? 'H' : 'h') : (level ? 'F' : 'f'));
}

int ch_af_half(uint32_t line)
{
    assert(line == INPUT[0]);
    if (reject_half) return 0;
    record('A');
    if (nested) {
        /* Both edges arrive before the AF callback returns. */
        gpio_entry(INPUT[1], 1);
        gpio_entry(INPUT[1], 0);
        assert(count == 1);
    }
    return 1;
}

int main(void)
{
    allowed = live = 1;
    const uint32_t sources[] = {REAR, VERTICAL, ASSIGNED, AREA_AF};
    for (size_t i = 0; i < sizeof sources / sizeof sources[0]; ++i) {
        uint32_t key = sources[i];
        assert(af_down(key) == 12);
        af_down(key);
        gpio_entry(INPUT[0], 1);
        assert(af_up(key) == 34);
        gpio_entry(INPUT[1], 1);
        gpio_entry(INPUT[1], 0);
        gpio_entry(INPUT[0], 0);
        expect("AFfh");

        gpio_entry(INPUT[0], 1);
        af_down(key);
        gpio_entry(INPUT[0], 0);
        assert(count == 1);
        af_up(key);
        expect("Hh");
    }
    nested = 1;
    af_down(REAR);
    af_down(VERTICAL);
    af_up(REAR);
    assert(count == 3);
    af_up(VERTICAL);
    expect("AFfh");
    nested = 0;

    af_down(HALF);
    af_up(HALF);
    allowed = 0;
    af_down(REAR);
    af_up(REAR);
    allowed = 1;
    live = 0;
    af_down(VERTICAL);
    af_up(VERTICAL);
    live = 1;
    reject_half = 1;
    af_down(REAR);
    af_up(REAR);
    expect("");

    direct = 1;
    gpio_entry(INPUT[0], 1);
    gpio_entry(INPUT[0], 1);
    expect("DD");
    puts("PASS: AF-ON handoff, nested edges, rejected sources and direct GPIO");
    return 0;
}
