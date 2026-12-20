/* CH20 single RAW pre-capture. The original writer assembles the header
 * while the native job still owns the request and its output. */
#include <stddef.h>
#include <stdint.h>
#include "native_window.h"

/* Integrated builds also check the surrounding settings allocation.
 * The standalone module uses no code or data from the settings headers. */
#ifdef M82_CHECK_PARENT_LAYOUT
#define M3_INTEGRATED_AUDIO 1
#include "native_live_settings.h"

_Static_assert(sizeof(struct m3_live_settings) <= 960, "CH anchor overlaps settings");
#endif
#define CALL(address, type) ((type)(uintptr_t)(address))
/* Same prototypes and fixed ROM addresses. Only the linker emits these branches. */
#define M8_DIRECT(address,type) ({ extern __typeof__(*(type)0) m8_rom_##address; m8_rom_##address; })
#define ANCHOR_ADDRESS UINT64_C(0xa04e3dfc0)
#define NATIVE_OK UINT32_C(0x04350080)
#define SLOTS 32
#define M81_PRIVATE_LOG_CAPACITY 480
struct m81_registration_cut {uint64_t trigger,closed_us;uint32_t generation,window_us;};
extern uint32_t m8_parent_file_writer(uint32_t,uint32_t,uint32_t*,uintptr_t);
extern uint32_t m8_native_activity_begin(uint32_t);
extern int32_t m8_native_wait_tick(uint32_t);
extern void m8_native_timestamp(uint64_t *);
extern uint32_t m8_native_photo_properties(uint32_t,uint32_t,const void *);

#include "ch_precapture_icon.h"
#include "ch20_policy.h"
static int CH_scope(void);
static struct runtime *counter_runtime(void);

struct pending_plan {
    uint32_t phase, sequence, slot, shadow;
    uintptr_t R, provider, plan;
    uint8_t argument1[8], argument2[8], prefix[128], directory[8];
#ifdef M8_PREACQUIRE
    uint64_t requested_us;
    uint32_t generation, disposition, source_valid, writer_ready;
#endif
};
#ifdef M8_PREACQUIRE
struct frame_receipt {
    uint64_t at_us, requested_us, R;
    uint32_t sequence, generation, action, followup_delta_us;
};
#endif
struct plan_members {
    uint32_t allocation_result, ready_mask, done_mask, failed_mask;
};
#include "ch_precapture_series.h"
struct m8_release_budget {uint64_t trigger;uint16_t limit,pre_limit,pre_used,post_used;};
struct runtime {
    uint32_t deferred, written, faults, overflow;
    struct pending_plan pending[SLOTS];
#ifdef M8_PREACQUIRE
    uint32_t half, full, synthetic, generation;
    uint32_t task_state, task_id, cancellations, dropped;
    uint64_t trigger_us, worker_stack;
    uint32_t log_count, start_count, gate_count, worker_error;
    uint32_t precycle, native_started;
    struct frame_receipt log[M81_PRIVATE_LOG_CAPACITY];
    /* Reuse the old32-record private-log tail; every subsequent ABI offset
     * and the proven32744B allocation remain unchanged. Kernel ABI2 rings
     * are separate and retain their capacity. */
    struct m81_registration_cut cuts[SLOTS];
    uint64_t selected[SLOTS];
    uint32_t cancel_focus_generation,cancel_focus_calls,cancel_focus_last,cancel_focus_sources;
    uint32_t cancel_finish_pending,cancel_finish_checks;
    uint32_t cut_publication; /* even: stable, odd: GPIO publishing */
    uint32_t cancel_probe_pad;
    uint64_t cancel_call_us; /* generation is cancel_focus_last after callback */
    uint32_t header_low[SLOTS];
    uint16_t header_high[SLOTS];
    /* Two callers of the native icon service. Each sample packs
     * query start (us) and returned state. No control reads these words. */
    uint64_t icon_query[2];
    /* Reuse only the former diagnostic source snapshot. A producer
     * occupies this count before claiming a slot. start_ticket is unchanged. */
    uint32_t registering, start_ticket;
    uint64_t window_us; /* latched from native duration on physical half-down */
    uint32_t pending_half_release,raw_epoch; /* RAW acquisition epoch, joined before logical half-up */
    struct m8_precapture_icon icon;
    /* Append only: all existing slot/log/icon offsets stay unchanged. */
    struct plan_members members[SLOTS];
    struct m8_series_frame series_frame[SLOTS];
    struct m8_series_group series_group[3][SLOTS];
    uint32_t counter_shadow,counter_active,counter_busy;
    uint32_t counter_request_shadow;
    struct m8_release_budget release_budget[SLOTS];
    uint32_t release_config;
    uint32_t native_budget_view; /* previous tail padding; private notification policy */
    uint32_t blocked_contacts;
    /* Former reserved_SOD, diagnostics only, modulo 2^16. */
    uint16_t pressure_stops,stop_slots;
    uint32_t queued_full,replay_state; /* queue 0 empty,1 waiting,4 checking,2 committed,8 renewing; replay 0 idle,1 active,2 join,3 closing */
    uint64_t queued_trigger_us,replay_deadline_us,replay_hard_deadline_us;
    uint32_t replay_baseline,replay_ack;
    uint32_t half_close_ack,native_half_closed; /* actual native1C body-return consumer */
    uint64_t half_close_deadline_us;


#endif
};
_Static_assert(offsetof(struct runtime,registering)==27472,"producer");
_Static_assert(offsetof(struct runtime,icon_query)==27456,"per-caller clock");
_Static_assert(offsetof(struct runtime,cancel_call_us)==27256,"AF call clock");
_Static_assert(offsetof(struct runtime,cut_publication)==27248,"publication ABI");
_Static_assert(offsetof(struct runtime,cancel_finish_pending)==27240,"cancel join diagnostic");
_Static_assert(offsetof(struct runtime,cancel_focus_generation)==27224,"reserved diagnostics");
_Static_assert(sizeof(struct runtime)<=32768,"CH runtime must remain within proven allocation bound");
_Static_assert(sizeof(struct runtime)==32744,"must preserve the physical allocation ABI");
_Static_assert(offsetof(struct runtime,window_us)==27480,"log-tail reuse must preserve readers");
/* Only the queue owns the former reserved word of receipt zero. The
 * logger still publishes all six observed fields, never that word. */
_Static_assert(offsetof(struct runtime,log[0].followup_delta_us)==7036,"R2 delta");
_Static_assert(sizeof(struct frame_receipt)==40,"Keep all 480 events");
struct anchor {
    uint32_t magic, initialization, attempts, fault;
    uintptr_t allocation;
    uint32_t bytes, reserved;
};
_Static_assert(sizeof(struct anchor) == 32, "CH anchor ABI");
/* Share identical relaxed counter operations within the existing ROM budget. */
static __attribute__((noinline,section(".post"))) void m82_increment(uint32_t *counter)
{
    __atomic_fetch_add(counter,1,__ATOMIC_RELAXED);
}
#define ANCHOR ((struct anchor *)(uintptr_t)ANCHOR_ADDRESS)

void *memset(void *destination,int value,size_t bytes)
{
    volatile uint8_t *p=destination;for(size_t i=0;i<bytes;i++)p[i]=(uint8_t)value;return destination;
}

static void copy(void *destination, const void *source, size_t bytes)
{
    uint8_t *out = destination;
    const uint8_t *in = source;
    for (size_t i = 0; i < bytes; i++) out[i] = in[i];
}
static uint32_t read32(uintptr_t address)
{
    return *(const volatile uint32_t *)address;
}
#ifdef M8_PREACQUIRE
static uint64_t now_us(void)
{
    uint64_t value;
    m8_native_timestamp(&value);
    return value;
}
static void receipt(struct runtime *p, struct pending_plan *e, uint32_t action)
{
    uint32_t at=__atomic_fetch_add(&p->log_count,1,__ATOMIC_RELAXED);
    if(at>=M81_PRIVATE_LOG_CAPACITY)return;
    /* Preserve the total and first 480 records. After saturation
     * do not enter the native clock service from every producer. */
    uint64_t stamp=now_us();
    struct frame_receipt *out=&p->log[at];
    out->at_us=stamp;
    out->requested_us=e?e->requested_us:0;
    out->R=e?e->R:0;
    out->sequence=e?e->sequence:0;
    out->generation=e?e->generation:p->generation;
    out->action=action;
}
/* Leaf dispatchers only. Neither receipt nor joined inspects caller LR. */
static __attribute__((noinline,optimize("optimize-sibling-calls"))) void m82_event(struct runtime *p,uint32_t action)
{
    receipt(p,0,action);
}
#endif
static struct runtime *runtime(void)
{
    struct runtime *existing=counter_runtime();
    if(existing)return existing;
    uint32_t expected = 0;
    if (!__atomic_compare_exchange_n(&ANCHOR->initialization, &expected, 1, 0,
                                     __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
        return 0;
    ANCHOR->magic = 0x4d384a31;
    ANCHOR->attempts++;
    struct runtime *p = M8_DIRECT(0x40d30458, void *(*)(uint32_t, uint32_t))(sizeof *p, 0);
    if (!p) {
        ANCHOR->fault = 1;
        __atomic_store_n(&ANCHOR->initialization, 3, __ATOMIC_RELEASE);
        return 0;
    }
    /* Initialize the same private allocation, including padding,
     * before publishing it. Constant-size copies preserve byte semantics. */
    _Static_assert(sizeof *p % sizeof(uint64_t) == 0, "whole words");
    const uint64_t zero = 0;
    for (size_t i = 0; i < sizeof *p; i += sizeof zero)
        __builtin_memcpy((uint8_t *)p + i, &zero, sizeof zero);
    ANCHOR->allocation = (uintptr_t)p;
    ANCHOR->bytes = sizeof *p;
    __atomic_store_n(&ANCHOR->initialization, 2, __ATOMIC_RELEASE);
    return p;
}
static uint64_t m82_post_key(struct runtime *);
#define M82_DRAIN(p) ((p)->log[410].followup_delta_us)
_Static_assert(410<M81_PRIVATE_LOG_CAPACITY,"finite RAW release");
#include "ch_precapture_counter.h"

/* Each member has one JPEG bit followed by one RAW bit. Keep the existing
 * mask layout for IDs 1 and 2; original camera ID 0 has its own pair. */
#define RAW_MEMBER_BITS ((1u << 1) | (1u << 3) | (1u << 5))
static __attribute__((noinline,section(".slow"))) uint32_t identifier_bit(uint32_t id)
{
    uint32_t card=(id>>29)&3,type=id&15;
    if(card==3 || (type!=0 && type!=2))return 0;
    uint32_t pair = card == 0 ? 2 : card - 1;
    return 1u << (pair * 2 + (type == 2));
}
static int m81_cut_matches(const struct m81_registration_cut *,const struct pending_plan *);
#include "ch_precapture_limit.h"
static int commit_entry(struct runtime *p,struct pending_plan *e,uint64_t trigger)
{
    int decision=limit_reject_cache(p,e,trigger);
    if(decision<0)return -1;
    if(decision) {
        uint32_t undecided=0;
        __atomic_compare_exchange_n(&e->disposition,&undecided,2,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        return 0;
    }
    struct m8_series_frame *f=&p->series_frame[e-p->pending];
    uint64_t empty=0;
    __atomic_compare_exchange_n(&f->trigger,&empty,trigger,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    uint32_t undecided=0;
    __atomic_compare_exchange_n(&e->disposition,&undecided,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    return 1;
}
static int slots_idle(struct runtime *p);
static __attribute__((noinline,optimize("optimize-sibling-calls"))) int m81_capture_owned(struct runtime *p)
{
    if(!p)return 0;
    if(p->half || p->full || p->synthetic || p->precycle || p->pending_half_release || p->queued_full || p->replay_state || p->half_close_ack || p->counter_active || p->counter_busy)return 1;
    return !slots_idle(p);
}
/* Only an actually held or retiring PRE generation needs delayed activity.
 * Ordinary native FS sync must retain its begin-before-FS-mutex ordering.
 * This check reads existing ownership only and calls no native service. */
/* R17. Only the worker selects a native held re-contact, after
 * a real 1C, retirement and the queued-full claim. The original number
 * call is acknowledged ONLY on success. Keep the producer pin throughout.
 * 0 private/default, 1 native waiting, 2 native number succeeded. */
#define M82_NATIVE_RECONTACT(p) ((p)->log[20].followup_delta_us)
_Static_assert(offsetof(struct runtime,log[20].followup_delta_us)==7836,"recontact ABI");
uint32_t m8_sync_defer_activity(void)
{
    struct runtime *p=counter_runtime();
    return p && ANCHOR->bytes==sizeof *p &&
        !__atomic_load_n(&M82_NATIVE_RECONTACT(p),__ATOMIC_ACQUIRE) && m81_capture_owned(p);
}
static uint32_t checked_mask(const uint32_t *plan,int strict)
{
    if(!plan || !plan[0] || plan[0]>2)return 0;
    uint32_t mask=0;
    for(uint32_t row=0;row<plan[0];row++){
        uint32_t cursor=1+3*row,count=plan[cursor++];if(count>2)return 0;
        for(uint32_t n=0;n<count;n++){
            uint32_t id=plan[cursor++];
            if(strict && (id & ~UINT32_C(0x60000002)))return 0;
            uint32_t bit=identifier_bit(id);
            if(!bit || (mask&bit))return 0;
            mask|=bit;
        }
    }
    return mask;
}
static uint32_t plan_mask(const uint32_t *plan){return checked_mask(plan,0);}
static uint32_t ordinary_CH_plan(const uint32_t *plan)
{
    if(read32(UINT64_C(0xa03f493c4))!=1 || read32(UINT64_C(0xa03f5206c))!=1 ||
       read32(UINT64_C(0xa03d9d218))!=1)return 0;
    return checked_mask(plan,1);
}

static __attribute__((noinline,section(".post"),optimize("optimize-sibling-calls"))) int m81_bind_registration(struct runtime *,struct pending_plan *);
static void m81_close_cut(struct runtime *,uint64_t);

/* The complete native 40869110 frame owns one pin. Save the high
 * bit observed at entry in bit 0 of its aligned pointer, even when
 * the worker drops its gate before the eventual number call. */
uintptr_t m8_number_reserve(void)
{
    struct runtime *p = counter_runtime();
    if (!m81_capture_owned(p)) return 0;
    uint32_t old=__atomic_fetch_add(&p->registering,1,__ATOMIC_ACQ_REL);
    return (uintptr_t)p | (old>>31);
}

/* Preserve the native pin across this check AND the original call.
 * A successful serialized write in THIS generation is needed. All earlier
 * private files must already have a real number, or be fully retired.
 * Ignore no in-flight publisher, failed plan or undecided cancellation.
 * The next edge must qualify anew. Never wait under the native number lock. */
#define M82_POST(p) ((p)->log[21].followup_delta_us)
#define M82_DIRECT_FILE(p) ((p)->log[22].followup_delta_us)
#define M82_ORDERED(p) ((p)->log[23].followup_delta_us)
#define POST_CODE __attribute__((section(".post"),noinline))
/* The serialized writer owns the trigger pair. A nonzero generation
 * publishes it. Do not retarget it on another full in this same half. */
static POST_CODE uint64_t m82_post_key(struct runtime *p)
{
    if(!p || !p->precycle || !__atomic_load_n(&M82_POST(p),__ATOMIC_ACQUIRE)
       || M82_POST(p)!=p->generation)return 0;
    return ((uint64_t)p->log[25].followup_delta_us<<32) | p->log[24].followup_delta_us;
}
/* One real native allocation per cell. The serial and R must still
 * match that request at the original serialized writer. A live collision
 * keeps the new request on the ordinary delayed path. The log writes its
 * other six fields only. No full-up, half-up or generation clears a cell. */
#define CELL(p,r) (&(p)->log[26+6*(read32(r)&63u)])
#define WORD(c,i) ((c)[i].followup_delta_us)
_Static_assert(26+6*64<=M81_PRIVATE_LOG_CAPACITY,"native post ledger");
static POST_CODE void m82_post_bind(struct runtime *p,
                                               uintptr_t r,uint32_t id,uint64_t key)
{
    struct frame_receipt *c=CELL(p,r);
    WORD(c,1)=read32(r);WORD(c,2)=(uint32_t)r;WORD(c,3)=r>>32;
    WORD(c,4)=(uint32_t)key;WORD(c,5)=key>>32;
    __atomic_store_n(&WORD(c,0),id,__ATOMIC_RELEASE);
    m82_increment(&M82_DIRECT_FILE(p));
}
static POST_CODE uint64_t m82_post_claim(struct runtime *p,uintptr_t r,uint32_t id)
{
    if(!r || !p || !id)return 0;
    struct frame_receipt *c=CELL(p,r);
    if(__atomic_load_n(&WORD(c,0),__ATOMIC_ACQUIRE)!=id || WORD(c,1)!=read32(r) ||
       WORD(c,2)!=(uint32_t)r || WORD(c,3)!=r>>32)return 0;
    uint64_t key=((uint64_t)WORD(c,5)<<32)|WORD(c,4);
    __atomic_store_n(&WORD(c,0),0,__ATOMIC_RELEASE);
    return key;
}
static __attribute__((section(".slow"),noinline)) int m82_post_open(struct runtime *p)
{
    uint64_t active=m82_post_key(p);
    if(!active || !p->counter_active || p->faults || p->release_config!=UINT32_MAX)return 0;
    if(__atomic_load_n(&M82_DRAIN(p),__ATOMIC_ACQUIRE)!=p->generation &&
       (!p->half || p->pending_half_release || p->queued_full || p->replay_state ||
        !__atomic_load_n(&p->full,__ATOMIC_ACQUIRE)))return 0;
    uint64_t key=__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE);
    for(unsigned i=0;i<SLOTS;i++){
        uint32_t state=__atomic_load_n(&p->pending[i].phase,__ATOMIC_ACQUIRE);
        if(state && state!=4 && state!=5)return 0;
    }
    return key==active && __atomic_load_n(&p->registering,__ATOMIC_ACQUIRE)==1 &&
        key==__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE) &&
        (__atomic_load_n(&p->full,__ATOMIC_ACQUIRE) ||
         __atomic_load_n(&M82_DRAIN(p),__ATOMIC_ACQUIRE)==p->generation);
}

uint32_t m8_delayed_number(uint32_t slot, const void *argument1, const void *argument2,
                           uintptr_t provider, const void *prefix, const void *directory,
                           uint32_t *plan, uint64_t shadow, uintptr_t ticket)
{
    typedef uint32_t (*number_api)(uint32_t, const void *, const void *, uintptr_t,
                                   const void *, const void *, uint32_t *);
    struct runtime *p = (struct runtime *)(ticket & ~(uintptr_t)1);
    uint32_t mask;
    if (!p || !m81_capture_owned(p) || !(mask=ordinary_CH_plan(plan)))
        return M8_DIRECT(0x408696b0, number_api)(slot, argument1, argument2, provider,
                                          prefix, directory, plan);
    if (ticket & 1) goto unavailable;
    uintptr_t r=(uintptr_t)plan-0x14;
    if(mask==32 && plan[0]==1 && m82_post_open(p) &&
       !__atomic_load_n(&WORD(CELL(p,r),0),__ATOMIC_ACQUIRE)){
        uint64_t key=m82_post_key(p);
        uint32_t rc=M8_DIRECT(0x408696b0, number_api)(slot,argument1,argument2,provider,
                                                      prefix,directory,plan);
        if(rc==NATIVE_OK)m82_post_bind(p,r,plan[2],key);
        return rc;
    }
    if (__atomic_load_n(&M82_NATIVE_RECONTACT(p),__ATOMIC_ACQUIRE)) {
        uint32_t rc=M8_DIRECT(0x408696b0, number_api)(slot,argument1,argument2,provider,
                                                     prefix,directory,plan);
        if(rc==NATIVE_OK)__atomic_store_n(&M82_NATIVE_RECONTACT(p),2,__ATOMIC_RELEASE);
        return rc;
    }
    for (unsigned i = 0; i < SLOTS; i++) {
        struct pending_plan *entry = &p->pending[i];
        uint32_t expected = 0;
        if (!__atomic_compare_exchange_n(&entry->phase, &expected, 1, 0,
                                         __ATOMIC_ACQ_REL, __ATOMIC_ACQUIRE))
            continue;
        entry->R = (uintptr_t)plan - 0x14;
        entry->sequence = read32(entry->R);
        entry->plan = (uintptr_t)plan;
        entry->slot = slot;
        entry->shadow = shadow;
        entry->writer_ready=0;
        p->icon.deferred_writer[i]=0;
        p->header_low[i]=0;
        p->members[i]=(struct plan_members){0,0,0,0};
        p->series_frame[i]=(struct m8_series_frame){0};
        entry->provider = provider;
#ifdef M8_PREACQUIRE
        entry->source_valid=!__atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE) || !(mask&RAW_MEMBER_BITS);
        entry->requested_us=now_us(); /* immutable request registration clock, never exposure */
        entry->generation=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE);
        entry->disposition=(__atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE) && __atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE))?2:!__atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE)?1:0;
        /* A queued real release uses native finite capture (precycle0), but
         * its delayed members still need a stable real-release series when
         * native full-up clears the original group before the last writer. */
        if(entry->disposition==1 && (__atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE) ||
                                    __atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE)))
            p->series_frame[i].trigger=__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE);
#endif
        copy(entry->argument1, argument1, 8);
        copy(entry->argument2, argument2, 8);
        copy(entry->prefix, prefix, 128);
        copy(entry->directory, directory, 8);
        m82_increment(&p->deferred);
        __atomic_store_n(&entry->phase, 2, __ATOMIC_RELEASE);
#ifdef M8_PREACQUIRE
        /* The cut remains available after physical release. A short full
         * cannot revoke a request that was already inside its interval. */
        (void)m81_bind_registration(p,entry);
        receipt(p,entry,1);
#endif
        return NATIVE_OK;
    }
unavailable:
    m82_increment(&p->overflow);
    return NATIVE_OK + 9;
}

/*151 status-only carries no R/F/sequence. Observe only while PRE owns
 * work. Never assign its clock to the oldest request. FIFO identity is unproven. */
void m8_source_complete(uint32_t status)
{
    if(!(status&2))return;
    struct runtime *p=counter_runtime();
    if(!m81_capture_owned(p))return;
    m82_event(p,41); /* unbound native notification, not photo completion */
}

static POST_CODE uint32_t allocate_number(struct pending_plan *entry,uint32_t *plan)
{
    M8_DIRECT(0x408786c4,void (*)(uintptr_t,uint32_t,uint32_t))(UINT64_C(0xa04ad1f30),200,50);
    uint32_t result=M8_DIRECT(0x408696b0,uint32_t (*)(uint32_t,const void*,const void*,uintptr_t,const void*,const void*,uint32_t*))
        (entry->slot,entry->argument1,entry->argument2,entry->provider,entry->prefix,entry->directory,plan);
    if(result==NATIVE_OK)M8_DIRECT(0x40871eec,uint32_t (*)(uint32_t,void*))(entry->shadow,plan);
    M8_DIRECT(0x40878744,void (*)(uintptr_t))(UINT64_C(0xa04ad1f30));
    if(result!=NATIVE_OK)return result;
    M8_DIRECT(0x408699c8,void (*)(uint32_t,void*,uintptr_t,const void*))(entry->slot,plan,entry->provider,entry->directory);
    return result;
}
static int m81_cut_matches(const struct m81_registration_cut *c,
                           const struct pending_plan *e)
{
    uint64_t trigger=__atomic_load_n(&c->trigger,__ATOMIC_ACQUIRE);
    if(!trigger || c->generation!=e->generation)return 0;
    uint64_t registered=e->requested_us;
    if(m82_before(registered,trigger))return trigger-registered<=c->window_us;
    uint64_t closed=__atomic_load_n(&c->closed_us,__ATOMIC_ACQUIRE);
    return !closed || registered<=closed;
}
static int m81_bind_at(struct runtime *p,struct pending_plan *e,int trace)
{
    if(!p->precycle || e->disposition)
        return e->disposition==1;
    uint64_t chosen=0;
    for(unsigned i=0;i<SLOTS;i++) {
        const struct m81_registration_cut *c=&p->cuts[i];
        uint64_t key=__atomic_load_n(&c->trigger,__ATOMIC_ACQUIRE);
        /* limit_begin claims the first reusable budget. Its key is
         * never cleared. A transient zero cut during replacement must
         * not hide a later live cut, so check both keys. */
        if(!key && !__atomic_load_n(&p->release_budget[i].trigger,__ATOMIC_ACQUIRE))break;
        if(key && m81_cut_matches(c,e) &&
           key==__atomic_load_n(&c->trigger,__ATOMIC_ACQUIRE) &&
           (!chosen || key<chosen))chosen=key;
    }
    if(!chosen)return 0;
    uint32_t before=__atomic_load_n(&e->disposition,__ATOMIC_ACQUIRE);
    if(commit_entry(p,e,chosen)<0)return -1;
    if(trace && !before && e->disposition==1)receipt(p,e,43);
    return e->disposition==1;
}
static __attribute__((noinline,section(".post"),optimize("optimize-sibling-calls"))) int m81_bind_registration(struct runtime *p,struct pending_plan *e)
{
    return m81_bind_at(p,e,1);
}
static __attribute__((noinline,section(".slow"))) void m81_close_cut(struct runtime *p,uint64_t closed)
{
    uint64_t key=__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE);
    if(!key)return;
    for(unsigned i=0;i<SLOTS;i++)if(__atomic_load_n(&p->cuts[i].trigger,__ATOMIC_ACQUIRE)==key) {
        uint64_t open=0;
        if(closed>=key)__atomic_compare_exchange_n(&p->cuts[i].closed_us,&open,closed,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        return;
    }
}

static uint32_t member_identifier(struct pending_plan *entry,uint32_t bit)
{
    const uint32_t *plan=(const uint32_t*)entry->plan;
    for(uint32_t row=0;row<plan[0];row++){
        uint32_t cursor=1+3*row,count=plan[cursor++];
        for(uint32_t n=0;n<count;n++){
            uint32_t id=plan[cursor++];if(identifier_bit(id)==bit)return id;
        }
    }
    return 0;
}

/* Only the guarded single-NEF path postpones assembly. Native consumers and their release callbacks always drain. */
/* Original406CA0B4 NEF scatter contract: offsets name the final file, not
 * the contiguous header allocation. Only native codes0/1 are metadata. */
static uint16_t little16(const uint8_t *p)
{return (uint16_t)p[0]|(uint16_t)((uint16_t)p[1]<<8);}
static POST_CODE uint32_t little32(const uint8_t *p)
{return (uint32_t)p[0]|((uint32_t)p[1]<<8)|((uint32_t)p[2]<<16)|((uint32_t)p[3]<<24);}
struct nef_span {uint64_t address;uint32_t bytes,padding;};
struct nef_part {uint8_t *head;uint32_t offset,bytes,code;};
struct nef_view {uint32_t bytes,count;struct nef_part part[16];};
static uint8_t *nef_at(struct nef_view *v,uint32_t at,uint32_t bytes)
{
    if(at>v->bytes || bytes>v->bytes-at)return 0;
    for(uint32_t i=0;i<v->count;i++) {
        struct nef_part *s=&v->part[i];
        if(s->head && at>=s->offset && at-s->offset<=s->bytes &&
           bytes<=s->bytes-(at-s->offset))return s->head+(at-s->offset);
    }
    return 0;
}
static uint8_t *nef_leaf(struct nef_view *v,uint32_t at,uint16_t tag,
                         uint16_t type,uint32_t count)
{
    uint8_t *q=nef_at(v,at,2),*found=0;
    if(!q)return 0;
    uint32_t n=little16(q);
    if(n>512 || (uint64_t)at+2+(uint64_t)n*12+4>v->bytes)return 0;
    for(uint32_t i=0;i<n;i++) {
        q=nef_at(v,at+2+i*12,12);if(!q)return 0;
        if(little16(q)!=tag)continue;
        if(found || little16(q+2)!=type || (count && little32(q+4)!=count))return 0;
        found=q;
    }
    return found;
}
static uint8_t *raw_fileinfo(uint32_t *packet,uint8_t **series)
{
    struct nef_view v;v.bytes=0;v.count=0;
    uint64_t total=*(const uint64_t *)((uint8_t*)packet+0x30);
    uint32_t count=read32(UINT64_C(0x43482a94));
    if(!total || total>0x0a000000 || !count || count>16)goto fail;
    v.bytes=(uint32_t)total;
    uint32_t cursor=0;
    for(uint32_t i=0;i<count;i++) {
        uint32_t code=M8_DIRECT(0x406caaa8,uint32_t (*)(uint32_t,uint32_t))(1,i);
        struct nef_span span={0};
        uint32_t rc=M8_DIRECT(0x406cab34,uint32_t (*)(uint32_t,uint32_t*,uint32_t,struct nef_span*))(1,packet,code,&span);
        if(rc==1)continue;

        if(rc || !span.address || span.padding>span.bytes || span.bytes>v.bytes-cursor)goto fail;
        struct nef_part *part=&v.part[v.count++];
        part->offset=cursor;part->bytes=span.bytes-span.padding;part->code=code;
        if(code==0 || code==1) {
            uintptr_t desc=*(const uintptr_t *)((uint8_t*)packet+0x18);
            if(!desc || (desc&7))goto fail;
            uintptr_t base=*(const uintptr_t*)desc;
            uint32_t capacity=read32(desc+8);
            if(span.address<base || span.address-base>capacity ||
               part->bytes>capacity-(span.address-base) || capacity>0x200000)goto fail;
            part->head=M8_DIRECT(0x4118b65c,uint8_t *(*)(uintptr_t))(span.address);
        }
        cursor+=span.bytes;
        if(cursor==v.bytes)break;
    }
    if(cursor!=v.bytes)goto fail;
    uint8_t *head=nef_at(&v,0,8);
    if(!head || head[0]!='I'||head[1]!='I'||little16(head+2)!=42)goto fail;

    uint8_t *exif=nef_leaf(&v,little32(head+4),0x8769,4,1);
    if(!exif)goto fail;
    uint8_t *maker=nef_leaf(&v,little32(exif+8),0x927c,7,0);
    if(!maker)goto fail;
    uint32_t maker_at=little32(maker+8),maker_bytes=little32(maker+4);
    if(maker_bytes<18 || maker_at>v.bytes || maker_bytes>v.bytes-maker_at)goto fail;
    uint8_t *m=nef_at(&v,maker_at,18);

    if(!m || m[0]!='N'||m[1]!='i'||m[2]!='k'||m[3]!='o'||m[4]!='n'||m[5]||
       m[6]!=2||m[10]!='I'||m[11]!='I'||little16(m+12)!=42)goto fail;
    uint32_t base=maker_at+10,relative=little32(m+14);
    if(relative>maker_bytes-10)goto fail;
    uint8_t *leaf=nef_leaf(&v,base+relative,0xb8,7,172);
    if(!leaf)goto fail;
    uint32_t at=little32(leaf+8);
    if(at>maker_bytes-10 || 172>maker_bytes-10-at)goto fail;
    uint8_t *info=nef_at(&v,base+at,172);

    if(!info || info[0]!='0'||info[1]!='1'||info[2]!='0'||info[3]!='0')goto fail;
    if(series) {
        uint8_t *tag=nef_leaf(&v,base+relative,0x56,7,16);
        if(tag) {
            uint32_t pos=little32(tag+8);
            if(pos<=maker_bytes-10 && 16<=maker_bytes-10-pos) {
                uint8_t *field=nef_at(&v,base+pos,16);
                if(field && little32(field)==0x30303130 && little32(field+12)==1)*series=field;
            }
        }
    }
    return info;
fail:
    return 0;
}
static void store16(uint8_t *p,uint32_t value)
{p[0]=(uint8_t)value;p[1]=(uint8_t)(value>>8);}
static int bind_raw_fileinfo(uint8_t *info,uint32_t id)
{
    uint32_t number=(id>>5)&16383,directory=(id>>19)&1023;
    uint32_t card=M8_DIRECT(0x4086fbe0,uint32_t (*)(uint32_t))(id);
    if((id&15)!=2 || !number || number>9999 || directory<100 || directory>999 || card>2)return 0;
    store16(info+4,card);store16(info+6,directory);store16(info+8,number);
    return 1;
}

extern void m81_resume_header(uint32_t *, uintptr_t);
_Static_assert(offsetof(struct runtime,header_low)==27264,"header offset");
uint32_t m8_before_RAW_compose(uintptr_t R,uint32_t *packet,uint32_t fmt,uintptr_t job)
{
    /* Never hold the serialized native NEF/codec producer behind a history
     * decision. The original writer retains the complete encoded descriptor
     * in its own call frame and performs the single final DCF allocation.
     * Embedded metadata/file-number consistency is independently required. */
    struct runtime *p=counter_runtime();
    if(p && R)for(unsigned i=0;i<SLOTS;i++) {
        struct pending_plan *e=&p->pending[i];
        if(__atomic_load_n(&e->phase,__ATOMIC_ACQUIRE)!=2 || e->R!=R)continue;
        if(e->sequence!=read32(R)){p->faults++;break;}
        /* Exact native consumer R, not a151 ISR/global-current-R guess.
         * This marks RAW-compose entry only, never optical exposure or
         * encoded completion. Registration time stays immutable. */
        __atomic_store_n(&e->source_valid,1,__ATOMIC_RELEASE);
        receipt(p,e,15);
        (void)m81_bind_registration(p,e);
        /* Single ordinary NEF header (file type 2, assembly format 1) only. The native caller builds the
         * packet first. Never keep a Bayer address or wait for a trigger
         * in the producer. The low word publishes the exact 48-bit identity.
         * Zero or out-of-range addresses keep the original eager path. */
        uintptr_t addr=(uintptr_t)packet;
        const uint32_t *plan=(const uint32_t *)e->plan;
        /* Longer windows retain the original assembly order. */
        if(p->window_us==300000 && addr==job+0x108) {
            uint32_t count=read32(job+0xbc);
            if(fmt==1 && p->precycle && count==1 && (uint32_t)addr && !(addr>>48) &&
               packet[0]==2 && plan_mask(plan)==32 && *(const uintptr_t *)(job+0x18)==R) {
                p->header_high[i]=(uint16_t)(addr>>32);
                __atomic_store_n(&p->header_low[i],(uint32_t)addr,__ATOMIC_RELEASE);
                receipt(p,e,46);
                return 0;
            }
        }
        break;
    }
    (void)packet;return 1;
}

static __attribute__((noinline,section(".slow"))) int m82_live_key(struct runtime *p,uint64_t key)
{
    for(unsigned j=0;j<64;j++){
        struct frame_receipt *c=&p->log[26+6*j];
        if(__atomic_load_n(&WORD(c,0),__ATOMIC_ACQUIRE) &&
           (((uint64_t)WORD(c,5)<<32)|WORD(c,4))==key)return 1;
    }
    return 0;
}
static struct m8_series_group *series_group(struct runtime *p,uint64_t trigger,uint32_t card)
{
    struct m8_series_group *free=0;
    for(unsigned n=0;n<SLOTS;n++) {
        struct m8_series_group *g=&p->series_group[card][n];
        if(g->trigger==trigger)return g;
        if(!g->trigger){if(!free)free=g;continue;}
        if(g->trigger==__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE) || g->trigger==m82_post_key(p))continue;
        int live=0;
        for(unsigned k=0;k<SLOTS;k++)if(__atomic_load_n(&p->pending[k].phase,__ATOMIC_ACQUIRE) &&
            p->series_frame[k].trigger==g->trigger){live=1;break;}
        if(!live && !free && !m82_live_key(p,g->trigger))free=g;
    }
    if(free)*free=(struct m8_series_group){trigger,0,0};
    return free;
}
/* Native serialized photo writer owns packet and M until its descriptor and
 * R completion. Both original header/close consumers read M+118/11c/120.
 * A precomposed NEF additionally needs its serialized 0056 rebound. */
uint32_t m8_prepare_series(struct runtime *p,struct m8_series_frame *frame,uint32_t *packet,uint8_t *tag)
{
    if(!frame->trigger)return 1; /* ordinary CH: retain original grouping */
    uintptr_t meta=*(const uintptr_t*)((uint8_t*)packet+8);
    /* Capture-only historical component fixtures omit M; they do not qualify
     * this feature. Native writer itself requires this valid M pointer. */
    if(!meta)return 1;
    uint32_t id=packet[0],card=(id>>29)&3;
    if(card>2 || !m8_series_file(id))return 0;
    uint32_t *reference=(uint32_t*)(meta+0x118),*sequence=(uint32_t*)(meta+0x120);
    if(reference[1] && ((reference[0]>>29)&3)!=card)reference++;
    struct m8_series_binding *binding=&frame->card[card];
    struct m8_series_group *group=series_group(p,frame->trigger,card);
    if(!group)return 0;
    if(!binding->first) {
        if(!m8_series_plan(binding,id,*reference,*sequence,group->first,group->saved))return 0;
    }
    if(!m8_series_pair(binding,*reference,*sequence))return 0;
    if((id&15)==2 && (!tag || little32(tag)!=0x30303130 || little32(tag+12)!=1 ||
        !m8_series_pair(binding,little32(tag+4),little32(tag+8))))return 0;
    *reference=binding->first;*sequence=binding->ordinal;
    if(tag){m8_series_store(tag+4,binding->first);m8_series_store(tag+8,binding->ordinal);}
    return 1;
}
POST_CODE void m8_finish_series(struct runtime *p,struct m8_series_frame *frame,uint32_t *packet,uint32_t rc)
{
    uintptr_t meta=*(const uintptr_t*)((uint8_t*)packet+8);
    if(!frame->trigger || !meta)return;
    uint32_t card=(packet[0]>>29)&3;if(card>2)return;
    struct m8_series_binding *binding=&frame->card[card];
    if(!binding->first)return;
    struct m8_series_group *group=series_group(p,frame->trigger,card);
    if(!group){p->faults++;return;}
    if(!rc) {
        if(!binding->accepted) {
            if(group->saved+1!=binding->ordinal){p->faults++;return;}
            group->first=binding->first;group->saved=binding->ordinal;binding->accepted=1;
        }
    } else if(!binding->accepted) {
        uint32_t *reference=(uint32_t*)(meta+0x118);
        if(reference[1] && ((reference[0]>>29)&3)!=card)reference++;
        *reference=binding->original_reference;*(uint32_t*)(meta+0x120)=binding->original_sequence;
        *binding=(struct m8_series_binding){0};
    }
}
static void member_done(struct runtime *p,struct pending_plan *entry,
                        struct plan_members *members,uint32_t bit,uint32_t result,
                        uint32_t cancelled)
{
    if(cancelled)m82_increment(&p->dropped);
    else if(result)__atomic_fetch_or(&members->failed_mask,bit,__ATOMIC_RELEASE);
    if(!cancelled && !result)m82_increment(&p->written);
    receipt(p,entry,(bit&RAW_MEMBER_BITS)?17:16);
    uint32_t done=__atomic_fetch_or(&members->done_mask,bit,__ATOMIC_ACQ_REL)|bit;
    if(done!=plan_mask((const uint32_t*)entry->plan))return;
    receipt(p,entry,cancelled?3:
        __atomic_load_n(&members->failed_mask,__ATOMIC_ACQUIRE)?4:2);
    /* Native40EA7788 still decrements its real descriptor count per file;
     * native040E0002 occurs only after the last descriptor was freed. */
    __atomic_store_n(&entry->phase,4,__ATOMIC_RELEASE);
}
/* Native40EA76F0 runs before the delayed writer can wait or discard. Keep
 * its request for ordinary frames, but defer every owned member until this
 * module actually calls the parent writer. The original50-tick flush and
 * request release remain native; they also cover earlier real writes. */
/* Only the five callers whose existing inactive result is NULL. */
#define m82_active_runtime counter_runtime
__attribute__((noinline,section(".slow"))) uint32_t m8_file_activity_begin(uint32_t handle,uintptr_t R)
{
    {
        struct runtime *p=m82_active_runtime();
        if(p && R)for(unsigned i=0;i<SLOTS;i++){
            const struct pending_plan *e=&p->pending[i];
            uint32_t state=__atomic_load_n(&e->phase,__ATOMIC_ACQUIRE);
            if((state==2 || state==3 || state==5 || state==6 || state==7) &&
               e->R==R && e->sequence==read32(R))return NATIVE_OK;
        }
    }
    return m8_native_activity_begin(handle);
}

static void committed_file_activity(uint32_t identifier)
{
    /* Same native media exclusion as40EA76D4, after real DCF binding.
     * Never write GPIO or another client's activity mask directly. */
    if(!(M8_DIRECT(0x4085dab8,uint32_t (*)(uint32_t))(identifier)&1))
        m8_native_activity_begin(read32(UINT64_C(0xa03d602a8)));
}

#include "ch_precapture_publish.h"

/* Execute only on the serialized writer after an accepted, single RAW.
 * PRE selection and actual registration are prior conditions. Revisit
 * pending plans in immutable registration order, never by array index.
 * No call while a registration is publishing. No synthetic success.
 * A new request sees either a blocking phase or real completed numbers. */
static POST_CODE void m82_spool(struct runtime *p,struct pending_plan *first)
{
    uint64_t key=p->series_frame[first-p->pending].trigger;
    if(!key || p->window_us!=1000000 || !p->precycle ||
       plan_mask((const uint32_t *)first->plan)!=32 ||
       (m82_post_key(p) && key!=m82_post_key(p)))return;
    for(unsigned n=0;n<SLOTS;n++){
        if(!p->full || !p->half || p->pending_half_release || p->faults ||
           key!=__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE))return;
        struct pending_plan *next=0;
        for(unsigned k=0;k<SLOTS;k++){
            struct pending_plan *e=&p->pending[k];
            uint32_t phase=__atomic_load_n(&e->phase,__ATOMIC_ACQUIRE);
            if(!phase || phase==4 || phase==5)continue;
            if(phase!=2 || __atomic_load_n(&e->disposition,__ATOMIC_ACQUIRE)!=1 ||
               p->series_frame[k].trigger!=key || e->generation!=p->generation ||
               e->writer_ready || e->requested_us<first->requested_us)return;
            if(!next || e->requested_us<next->requested_us ||
               (e->requested_us==next->requested_us && e->sequence<next->sequence))next=e;
        }
        if(__atomic_load_n(&p->registering,__ATOMIC_ACQUIRE))return;
        if(!next){
            if(M82_POST(p)!=p->generation){
                p->log[24].followup_delta_us=(uint32_t)key;
                p->log[25].followup_delta_us=(uint32_t)(key>>32);
                __atomic_store_n(&M82_POST(p),p->generation,__ATOMIC_RELEASE);
            }
            return;
        }
        const uint32_t *original=(const uint32_t*)next->plan;
        if(original[0]!=1 || original[1]!=1 || original[2]!=2 || !m8_limit_admit(p,next) ||
           next->sequence!=read32(next->R))return;
        uint32_t free=2;
        if(!__atomic_compare_exchange_n(&next->phase,&free,3,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return;
        /* Never mutate a plan behind the RAW producer. 40871EEC stores
         * its shadow after both plan rows at +0x1c. Preserve both real
         * outputs in this exclusive slot until the actual writer owns R. */
        uint32_t local[16]={0};
        copy(local,original,9*sizeof(uint32_t));
        uint32_t rc=allocate_number(next,local);
        if(rc==NATIVE_OK && (identifier_bit(local[2])!=32 || !m8_series_file(local[2])))rc=3;
        if(rc==NATIVE_OK) {
            next->slot=local[2];
            next->argument1[0]=1;
            next->shadow=local[7];
        }
        p->members[next-p->pending].allocation_result=rc;
        receipt(p,next,18);
        if(rc!=NATIVE_OK)m82_increment(&p->faults);
        else m82_increment(&M82_ORDERED(p));
        __atomic_store_n(&next->phase,rc==NATIVE_OK?5:7,__ATOMIC_RELEASE);
        if(rc!=NATIVE_OK)return;
    }
}

static POST_CODE uint32_t m82_native_post_file(struct runtime *p,uint64_t active,
                            uint32_t kind,uint32_t flags,uint32_t *packet,uintptr_t R)
{
    /* Only real, already numbered RAW files reach this path. The native
     * writer still owns R and metadata. Preserve the first actual file
     * of the committed release in both metadata and the output NEF. */
    struct m8_series_frame frame={.trigger=active};
    uint8_t *tag=0,*info=raw_fileinfo(packet,&tag);
    if(!info || identifier_bit(packet[0])!=32 || read32(R+0x1c)!=packet[0] ||
       !counter_commit(p,*(const uintptr_t*)((uint8_t*)packet+8)) ||
       !m8_prepare_series(p,&frame,packet,tag) || !m8_publish_raw_identity(packet,info,tag)){
        m8_finish_series(p,&frame,packet,3);m82_increment(&p->faults);return 3;
    }
    uint32_t rc=m8_parent_file_writer(kind,flags,packet,R);
    m8_finish_series(p,&frame,packet,rc);
    if(rc)m82_increment(&p->faults);
    return rc;
}

uint32_t m8_delayed_writer(uint32_t kind,uint32_t flags,uint32_t *packet,uintptr_t R)
{
    struct runtime *p=counter_runtime();
    if(p)for(unsigned i=0;i<SLOTS;i++) {
        struct pending_plan *entry=&p->pending[i];
        uint32_t state=__atomic_load_n(&entry->phase,__ATOMIC_ACQUIRE);
        if((state!=2 && state!=3 && state!=5 && state!=6 && state!=7)||entry->R!=R)continue;
        if(entry->sequence!=read32(R)){p->faults++;return 3;}
        uint32_t type=packet[0]&15,bit=identifier_bit(packet[0]);
        struct plan_members *members=&p->members[i];
        if(!bit || !(plan_mask((const uint32_t*)entry->plan)&bit) ||
           (__atomic_fetch_or(&members->ready_mask,bit,__ATOMIC_ACQ_REL)&bit)){
            p->faults++;return 3;
        }
        /* A deferred NEF header can accompany held RAW only when the same
         * packet reached this writer. This receipt cannot authorize output:
         * the post-cut checks and actual header/file operations still run. */
        if(type==2 && p->window_us==300000) {
            uint32_t low=__atomic_load_n(&p->header_low[i],__ATOMIC_ACQUIRE);
            if(low && (((uintptr_t)p->header_high[i]<<32)|low)==(uintptr_t)packet)
                __atomic_store_n(&p->icon.deferred_writer[i],(uintptr_t)packet,__ATOMIC_RELEASE);
        }
        __atomic_store_n(&entry->writer_ready,1,__ATOMIC_RELEASE);
#ifdef M8_PREACQUIRE
        /* A negative search stays negative until another full edge.
         * Never cache a pending decision: phase-1 publishers can finish
         * without a new edge. Full-up only narrows an existing cut. */
        uint32_t seen=UINT32_MAX;
        while(!__atomic_load_n(&entry->disposition,__ATOMIC_ACQUIRE) &&
              __atomic_load_n(&p->half,__ATOMIC_ACQUIRE) &&
              /* A re-press while the old half is retiring belongs to the
               * next generation. Still resolve every already published cut. */
              !__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) &&
              !__atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE) &&
              entry->generation==__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE) &&
              (!__atomic_load_n(&entry->source_valid,__ATOMIC_ACQUIRE) ||
               now_us()-entry->requested_us<=p->window_us)) {
            uint32_t stamp=__atomic_load_n(&p->cut_publication,__ATOMIC_ACQUIRE);
            if(!(stamp&1) && stamp!=seen) {
                int bound=m81_bind_registration(p,entry);
                if(bound>0)break;
                if(!bound)seen=stamp;
            }
            int32_t rc=m8_native_wait_tick(1);
            if(rc){p->worker_error=(uint32_t)rc;break;}
        }
        /* A short release may arrive before a registration has published.
         * Only this delayed writer may wait, never the RAW producer or GPIO.
         * On failure record a fault and use the existing discard path. */
        for(unsigned retry=0;;retry++) {
            uint32_t stamp=__atomic_load_n(&p->cut_publication,__ATOMIC_ACQUIRE);
            if(!(stamp&1) && m81_bind_registration(p,entry)>=0 &&
               stamp==__atomic_load_n(&p->cut_publication,__ATOMIC_ACQUIRE))break;
            if(retry==32 || m8_native_wait_tick(1)) {
                m82_increment(&p->faults);
                break;
            }
        }
        uint32_t undecided=0;
        int discard=__atomic_load_n(&entry->disposition,__ATOMIC_ACQUIRE)==2 ||
            __atomic_compare_exchange_n(&entry->disposition,&undecided,2,0,
                                         __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        if(discard){
            uint32_t expected=2;
            __atomic_compare_exchange_n(&entry->phase,&expected,6,0,
                                         __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        }
#endif
        uint8_t *info=0,*series=0;
        if(type==2 && __atomic_load_n(&entry->phase,__ATOMIC_ACQUIRE)!=6){
            /* The original task still owns this packet until 40EA775C.
             * Expired/cancelled requests take the normal phase-6 drop.
             * Never dereference a saved address; compare the live one. */
            uint32_t low=__atomic_load_n(&p->header_low[i],__ATOMIC_ACQUIRE);
            if(low) {
                if((((uintptr_t)p->header_high[i]<<32)|low)!=(uintptr_t)packet) {
                    p->faults++;member_done(p,entry,members,bit,3,0);return 3;
                }
                m81_resume_header(packet,R);
                receipt(p,entry,47);
            }
            info=raw_fileinfo(packet,&series);
            if(!info){
                uint32_t empty=2;
                if(__atomic_compare_exchange_n(&entry->phase,&empty,3,0,
                                                __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
                    members->allocation_result=3;
                    __atomic_store_n(&entry->phase,7,__ATOMIC_RELEASE);
                }
                p->faults++;member_done(p,entry,members,bit,3,0);return 3;
            }
        }
        uint32_t expected=2;
        if(__atomic_compare_exchange_n(&entry->phase,&expected,3,0,
                                       __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
            int admitted=m8_limit_admit(p,entry);
            uint32_t rc=admitted?allocate_number(entry,(uint32_t*)entry->plan):1;
            entry->argument1[0]=0;
            members->allocation_result=rc;
            if(admitted && rc!=NATIVE_OK)m82_increment(&p->faults);
            if(!admitted)receipt(p,entry,23);
            receipt(p,entry,18);
            __atomic_store_n(&entry->phase,admitted?(rc==NATIVE_OK?5:7):6,__ATOMIC_RELEASE);
        }
        while((state=__atomic_load_n(&entry->phase,__ATOMIC_ACQUIRE))==3){
            int32_t rc=m8_native_wait_tick(1);
            if(rc){p->worker_error=(uint32_t)rc;p->faults++;member_done(p,entry,members,bit,3,0);return 3;}
        }
        if(state==6){member_done(p,entry,members,bit,1,1);return 1;}
        if(state==7){uint32_t rc=members->allocation_result;member_done(p,entry,members,bit,rc,0);return rc;}
        if(state!=5){p->faults++;member_done(p,entry,members,bit,3,0);return 3;}
        /* Only a single RAW that has already returned from the real
         * allocator carries a valid DCF in slot instead of a slot index. */
        uint32_t *live=(uint32_t*)entry->plan;
        if(bit==32 && entry->argument1[0]==1 && live[0]==1 && live[1]==1 && live[2]==2 && m8_series_file(entry->slot)){
            live[2]=entry->slot;live[7]=entry->shadow;
        }
        uint32_t id=member_identifier(entry,bit);
        if(!id || (type==2 && (!info || !bind_raw_fileinfo(info,id)))){
            p->faults++;member_done(p,entry,members,bit,3,0);return 3;
        }
        packet[0]=id;
        /* Native40EA8050 publishes properties before encoded files reach this
         * writer. Our deferred plan still held a zero DCF number then. After
         * actual allocation, publish the same live M through its native API.
         * Match original secondary-single-member flag exactly (40EA8008..44).
         * Native RAW close later updates its final geometry as before. */
        const uint32_t *plan=(const uint32_t*)entry->plan;
        uintptr_t meta=*(const uintptr_t*)((uint8_t*)packet+8);
        if(!counter_commit(p,meta)) {p->faults++;member_done(p,entry,members,bit,3,0);return 3;}
        if(!m8_prepare_series(p,&p->series_frame[i],packet,series)) {
            p->faults++;member_done(p,entry,members,bit,3,0);return 3;
        }
        if(meta) {
            uint32_t secondary=((const uint8_t*)meta)[0x2ce] && plan[0]==2 &&
                plan[1]==1 && plan[4]==1 && id==plan[5];
            m8_native_photo_properties(id,secondary,(const void*)meta);
        }
        const uint8_t *modified_series=(p->series_frame[i].trigger && meta)?series:0;
        if(!m8_publish_raw_identity(packet,info,modified_series)) {
            m8_finish_series(p,&p->series_frame[i],packet,3);
            p->faults++;member_done(p,entry,members,bit,3,0);return 3;
        }
        if(info)receipt(p,entry,20);
          committed_file_activity(id);
        uint32_t rc=m8_parent_file_writer(kind,flags,packet,R);
        m8_finish_series(p,&p->series_frame[i],packet,rc);
        if(!rc && bit==32)m82_spool(p,entry);
        if(rc)m82_increment(&p->faults);
        member_done(p,entry,members,bit,rc,0);
        return rc;
    }
    uint64_t active=m82_post_claim(p,R,packet[0]);
    if(active)
        return m82_native_post_file(p,active,kind,flags,packet,R);
    return m8_parent_file_writer(kind,flags,packet,R);
}

void m8_jpeg_complete(uint32_t message,uintptr_t argument,uintptr_t callback,uintptr_t R)
{
    struct runtime *p=0;
    struct pending_plan *owned=0;
    p=m82_active_runtime();
    if(p)for(unsigned i=0;i<SLOTS;i++) {
        struct pending_plan *e=&p->pending[i];
        if(__atomic_load_n(&e->phase,__ATOMIC_ACQUIRE)==4 && e->R==R) {
            if(e->sequence==read32(R))owned=e;
            else m82_increment(&p->faults);
            break;
        }
    }
    /* Original 40EA775C has already freed each real encoded descriptor;
     * 40EA7788 decremented its native owner count to zero. Preserve exactly
     * the original040E0002 call before retiring our own ownership record.
     * The original callback may release R: never dereference R afterwards. */
    CALL(callback,void (*)(uint32_t,uintptr_t))(message,argument);
    if(owned) {
#ifdef M8_PREACQUIRE
        receipt(p,owned,10);
#endif
        uint32_t expected=4;
        if(!__atomic_compare_exchange_n(&owned->phase,&expected,0,0,
                                        __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))
            m82_increment(&p->faults);
    }
}

#ifdef M8_PREACQUIRE
extern void m8_original_key_dispatch(uint32_t, const void *);
extern void m8_original_GPIO_input(uint32_t, uint64_t);
static uint32_t m81_native_target(uint64_t *window_us)
{
    struct m81_settings settings;
    if(window_us)*window_us=0;
    settings.category=read32(UINT64_C(0xa03f493c4));
    settings.focus_setting=read32(UINT64_C(0xa03f1ebfc));settings.focus_effective=read32(UINT64_C(0xa03f52228));
    /* The native settings service is unnecessary outside the supported
     * AF-C CH mode. GPIO can execute in interrupt context: reject using
     * existing read-only native state before calling either service. */
    if(settings.category!=1 || settings.focus_setting!=2 || settings.focus_effective!=2)return 0;
    /* Active a1 and the stock AF-C resolver must both say pure Release. */
    if(!m82_release_only(read32(UINT64_C(0xa03f420d4)),read32(UINT64_C(0xa03f5218c))))return 0;
    settings.quick=read32(UINT64_C(0xa03f5206c));settings.latch=read32(UINT64_C(0xa03d9d218));
    settings.speed_index=M8_DIRECT(0x40fddeb8,uint32_t(*)(void))();
    settings.d2_user=read32(UINT64_C(0xa03d7330c));settings.d2_effective=read32(UINT64_C(0xa03d73310));settings.d2_raw=read32(UINT64_C(0xa03f52284));
    settings.duration_code=M8_DIRECT(0x410db64c,uint32_t(*)(uint32_t))(0x02006401);
    settings.quality=M8_DIRECT(0x406a3f54,uint32_t(*)(uint32_t))(0x1c1a);
    uint32_t goal=settings.quality==1?m81_pre_target(&settings):0;
    if(window_us && goal)*window_us=m81_duration_us(settings.duration_code);
    /* RAW-only compatibility experiment. JPEG/RAW+JPEG keep normal native
     * photography. Do not imply the old JPEG metadata defects are fixed. */
    return goal;
}
static uint64_t native_window_us(void){uint64_t value=0;(void)m81_native_target(&value);return value;}
/* 3 = startup failed, 4 = quarantine with the original worker
 * still retiring owners, 5 = handed back. No automatic rearm this boot. */
static int CH_scope(void){
    struct runtime *p=counter_runtime();
    if(p) {
        uint32_t state=__atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE);
        if(state==3 || state==5)return 0;
    }
    return m81_native_target(0)!=0;
}
__asm__(".global m8_ui_native_refresh\n.hidden m8_ui_native_refresh\n.set m8_ui_native_refresh,0x4041c52c");
__asm__(".global m8_icon_refresh_scope\n.hidden m8_icon_refresh_scope\n.set m8_icon_refresh_scope,CH_scope\n.global m8_ui_original_setter\n.hidden m8_ui_original_setter\n.set m8_ui_original_setter,0x404075b4\n.global m8_ui_register_slot\n.hidden m8_ui_register_slot\n.set m8_ui_register_slot,0x403d2008");
/* Both AF queries and all three priority applications stay stock. */
/* Only the final return to stock may tolerate the menu masks
 * observed under write pressure. Never grant PRE/replay an exception. */
static __attribute__((noinline,section(".slow"))) int m82_gate_scan(int handback)
{
    uintptr_t b=UINT64_C(0xa03da68d0);
    if(read32(b+0x20)!=131 || read32(b+0x48)!=131)return 0;
    const volatile uint32_t *a=*(const volatile uint32_t **)(b+0x28);
    const volatile uint32_t *e=*(const volatile uint32_t **)(b+0x50);
    if(!a || !e)return 0;
    for(unsigned i=0;i<5;i++) {
        uint32_t bits=a[i]&e[i]&(i==4?7u:UINT32_MAX);
        if(!bits)continue;
        if(!handback || i!=2 || (bits!=0x04000000u && bits!=0x04000004u))return 0;
    }
    return !read32(UINT64_C(0xa03da6b6c)) &&
           !(read32(UINT64_C(0xa03d87f20))&4) &&
           read32(UINT64_C(0xa03d77cbc))==read32(UINT64_C(0xa03d77d28));
}
static inline int native_gate(void){return m82_gate_scan(0);}
static int slots_idle(struct runtime *p)
{
    for(unsigned i=0;i<SLOTS;i++)
        if(__atomic_load_n(&p->pending[i].phase,__ATOMIC_ACQUIRE))return 0;
    return 1;
}
static __attribute__((noinline,optimize("optimize-sibling-calls"))) int pending_resolved(struct runtime *p)
{
    return !__atomic_load_n(&p->registering,__ATOMIC_ACQUIRE) && slots_idle(p);
}
static __attribute__((noinline,optimize("optimize-sibling-calls"))) int m82_sources_idle(struct runtime *p)
{
    return pending_resolved(p) && !read32(UINT64_C(0xa03d99160));
}
static __attribute__((noinline,optimize("optimize-sibling-calls"))) int m82_joined(struct runtime *p)
{
    return m82_sources_idle(p) && native_gate();
}
/* Native 40F763C8 checks event 0 under its own lock. A nonzero
 * state cannot accept a fresh train. A zero here only permits an
 * attempt, not a promise of admission. Never fence the old 1C,
 * the original physical half press or a real shutter release. */
static __attribute__((noinline,section(".slow"))) int m82_engine_idle(void)
{
    /* CE18 may outlive DB10. Do not launch PRE or commit replay over
     * an outstanding native callback. This is not a release condition. */
    return !read32(UINT64_C(0xa03d9912c)) &&
           !*(const volatile uint64_t *)UINT64_C(0xa03d9ce18);
}
/* Check every offer, including the first and a delayed re-entry.
 * The real key and the release path do not owe PRE a quiet interval. */
static __attribute__((noinline,optimize("optimize-sibling-calls"))) int m82_native_idle(void)
{
    if(!m82_engine_idle())return 0;
    const uintptr_t db=UINT64_C(0xa03d9db10);
    return !(read32(db+0x10)|read32(db+0x20)|read32(db+0x24));
}
static __attribute__((noinline,optimize("optimize-sibling-calls"))) int m82_auto_ready(struct runtime *p)
{
    return m82_joined(p) && m82_native_idle();
}
static inline int m81_restore_ready(struct runtime *p)
{
    if(p->half || p->synthetic || p->pending_half_release)return 0;
    return m82_joined(p);
}
#include "ch_precapture_icon.inc"

/* Only the worker consumes this edge, never the GPIO interrupt. Do not
 * release the native half contact while any R/descriptor is still owned. */
static __attribute__((noinline)) void m81_cancel_focus(struct runtime *p)
{
    uint32_t g=__atomic_exchange_n(&p->cancel_focus_generation,0,__ATOMIC_ACQ_REL);
    if (!g || g!=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE) ||
        !__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) ||
        !p->precycle || !p->synthetic || !p->native_started || !(p->raw_epoch&1) ||
        p->icon.expired || p->queued_full || p->replay_state || p->half_close_ack ||
        p->native_half_closed || p->half || p->full ||
        slots_idle(p) || !CH_scope())return;
    /* A real full followed by a real half-up may stop AF while
     * the writer retains its own descriptors. Require this generation's
     * closed registration cut. No GPIO half release or writer ACK here. */
    uint64_t cut=__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE);
    if(cut) {
        unsigned i=0;
        for(;i<SLOTS;i++) {
            const struct m81_registration_cut *c=&p->cuts[i];
            if(__atomic_load_n(&c->trigger,__ATOMIC_ACQUIRE)==cut &&
               c->generation==g && c->window_us==p->window_us &&
               __atomic_load_n(&c->closed_us,__ATOMIC_ACQUIRE)>=cut)break;
        }
        if(i==SLOTS)return;
    }
    /* Timestamp before the final native ownership checks. Do not add a
     * clock call between validation and the original AF release method. */
    uint64_t mark=now_us();
    /* remote drive can use the same source. Require exclusive 04,
     * native half still held, full level released and no remote session. */
    if (read32(UINT64_C(0xa03d9d9e4)) || read32(UINT64_C(0xa03d9d9f4)) ||
        read32(UINT64_C(0xa03da6ab4))!=1 || read32(UINT64_C(0xa03da6ab8)) ||
        read32(UINT64_C(0xa03242c84))!=4 ||
        *(const volatile uint8_t *)UINT64_C(0xa03243d22)!=1 ||
        *(const volatile uint8_t *)UINT64_C(0xa03243d21)>1 ||
        g!=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE) ||
        p->half || p->full || p->queued_full || p->trigger_us!=cut)return;
    /* Use the same native release method as the original mode tables.
     * Both source flags are consumed by its own guarded branches.
     * Original key dispatch, including the deferred 1c/19, stays intact. */
    M8_DIRECT(0x40d5f864,void (*)(void))();
    p->cancel_call_us=mark;
    p->cancel_focus_calls++;
    p->cancel_focus_last=g;
    p->cancel_focus_sources=read32(UINT64_C(0xa03242c84));
    __atomic_store_n(&p->cancel_finish_pending,g,__ATOMIC_RELEASE);
    m82_event(p,cut?48:44);
}


/* Early AF teardown can run 40fdaa90 while the authored full source is
 * still pending. The same native finalizer sends 20 only for an outstanding
 * train with both source words clear. Retry once in the real release task
 * after the original 1C body, before publishing its ACK or reopening input.
 * A queued re-press has not received its native half yet. Do not bind this
 * obligation to the newer physical generation or clear any native field. */
static __attribute__((noinline)) void m81_finish_cancel(struct runtime *p)
{
    uint32_t g=__atomic_exchange_n(&p->cancel_finish_pending,0,__ATOMIC_ACQ_REL);
    if (!g || g!=p->cancel_focus_last || p->half_close_ack!=2 ||
        !p->pending_half_release || p->synthetic || p->replay_state!=3 ||
        !m82_sources_idle(p) ||
        read32(UINT64_C(0xa03da6ab4)) || read32(UINT64_C(0xa03da6ab8)))return;
    M8_DIRECT(0x40fdaa90,void (*)(void))();
    p->cancel_finish_checks++;
    m82_event(p,45);
}

/* One ticket per fresh physical half. A real full can reserve replay
 * until the worker claims the same ticket. A half-up either withdraws
 * it or hands the up edge to the worker currently issuing full-down.
 * No spin or native wait from the GPIO handler. */
#define M82_ISSUING UINT32_MAX
static __attribute__((noinline)) void m82_new_half(struct runtime *p,uint32_t line)
{
    __atomic_store_n(&p->cancel_focus_generation,0,__ATOMIC_RELEASE);
    /* Incrementing generation revokes the old key. Retain the last
     * successfully numbered generation solely for one adjacent re-press. */
    uint32_t next=__atomic_add_fetch(&p->generation,1,__ATOMIC_ACQ_REL);
    if(next==M82_ISSUING || !next) {
        next=1;
        __atomic_store_n(&p->generation,next,__ATOMIC_RELEASE);
    }
    p->window_us=native_window_us();
    p->icon.generation=p->generation;
    __atomic_store_n(&p->icon.expired,0,__ATOMIC_RELEASE);
    __atomic_store_n(&p->icon.admission,M81_OPEN,__ATOMIC_RELEASE);
    __atomic_store_n(&p->icon.half_since_us,now_us(),__ATOMIC_RELEASE);
    p->raw_epoch=M8_DIRECT(0x406a3f54,uint32_t (*)(uint32_t))(0x1c1a)!=3;
    __atomic_store_n(&p->trigger_us,0,__ATOMIC_RELEASE);
    /* Publish the launch only after the original half-down has
     * submitted its event. This does not assert that Key1A has run. */
    p->native_half_closed=0;
    m8_original_GPIO_input(line,1);
    __atomic_store_n(&p->start_ticket,p->window_us ? next : 0,__ATOMIC_RELEASE);
}
/* Only this worker can move 1 -> 4. Full-up may revoke either
 * state before the final CAS. Never requeue over a newer down.
 * Queue and physical edges are serialized by the input task.
 * Only the worker publishes a commitment (4 -> 2) and retires 2. */
enum { M82_CHECKING=4, M82_COMMITTED=2, M82_REVOCABLE=1|M82_CHECKING, M82_RENEWING=8 };
/* R2. First valid down wins until expiry. Retain only the most recent
 * later edge as fallback, not an additional command or extended TTL.
 * Acquire the two private words under CHECKING (worker) or RENEWING
 * (GPIO). A CHECKING reader must win its final CAS before using them. */
static __attribute__((noinline)) uint64_t m82_press(struct runtime *p,uint64_t at)
{
    uint64_t first=__atomic_load_n(&p->queued_trigger_us,__ATOMIC_ACQUIRE);
    if(at-first>=UINT64_C(2000000))
        first+=__atomic_load_n(&p->log[0].followup_delta_us,__ATOMIC_ACQUIRE);
    return first;
}
/* The old press can expire *between* up and the next down.
 * Own its slot before the worker can see a new full level. A nonzero
 * reservation excludes both replay and automatic half reopening until
 * the new timestamp has been published. No native state is retired here.
 * On up only, preserve the requirement for a returned Key1C.
 * On down we replace one pending request by another even if 1C is late.
 * The same worker still owes the original 1C and all native checks. */
static __attribute__((noinline)) int m82_claim(struct runtime *p,uint32_t replacement)
{
    uint32_t q=__atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE);
    if(!(q&M82_REVOCABLE))return 0;
    if(!replacement) {
        if(!__atomic_load_n(&p->native_half_closed,__ATOMIC_ACQUIRE) ||
           __atomic_load_n(&p->half_close_ack,__ATOMIC_ACQUIRE))return 0;
        uint64_t at=now_us();
        if(at-m82_press(p,at)<UINT64_C(2000000))return 0;
    }
    /* One worker attempt may visit waiting -> checking -> waiting.
     * Retry only observed state changes, never wait for a worker tick. */
    for(unsigned i=0;i<3 && (q&M82_REVOCABLE);i++)
        if(__atomic_compare_exchange_n(&p->queued_full,&q,replacement,0,
                                       __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
            m82_increment(&p->overflow);
            return 1;
        }
    return 0;
}
static __attribute__((noinline)) int m82_replay_ready(struct runtime *p,int permit)
{
    uint32_t expect=M82_CHECKING;
    uint32_t next=0;
    uint64_t at=now_us();
    uint64_t trigger=m82_press(p,at);
    if (__atomic_load_n(&p->full,__ATOMIC_ACQUIRE) || at-trigger<UINT64_C(2000000))
        next=permit && m82_engine_idle() ? M82_COMMITTED : 1;
    if (!__atomic_compare_exchange_n(&p->queued_full,&expect,next,0,
                                     __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return 0;
    if (!next) {
        m82_increment(&p->overflow);
        m82_event(p,49);
    }
    if(next!=M82_COMMITTED)return 0;
    __atomic_store_n(&p->queued_trigger_us,trigger,__ATOMIC_RELEASE);
    return 1;
}
static __attribute__((noinline)) int m82_take_full(struct runtime *p,int permit)
{
    uint32_t q=1;
    return __atomic_compare_exchange_n(&p->queued_full,&q,M82_CHECKING,0,
                                       __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE) &&
           m82_replay_ready(p,permit);
}
/* Counts and delay are diagnostic, never completion. Observe a sustained
 * phase-4 wait twice with unchanged registration progress. No threshold
 * is permission to close a native slot, stop a real hold or replay a key. */
static int m82_stalled(struct runtime *p,uint32_t *previous)
{
    const uintptr_t db=UINT64_C(0xa03d9db10);
    /* A silent stream can strand a request before physical full.
     * Require the same two observations and the native pending signature. */
    if(p->precycle &&
       read32(UINT64_C(0xa03da6bc4))+1u==read32(UINT64_C(0xa03da6bd0)) &&
       read32(UINT64_C(0xa03d9912c))==4 && read32(db+0x20)==4 &&
       read32(db+0x24)==0x8000 && read32(db+0x2c)==10100 &&
       read32(db+0x28)-2000u<8100u) {
        uint32_t mark=__atomic_load_n(&p->deferred,__ATOMIC_RELAXED);
        if(mark!=UINT32_MAX && mark==*previous)return 1;
        *previous=mark;
    } else *previous=UINT32_MAX;
    return 0;
}
/* The last word of each log record after log[0] was unused.
 * receipt() never touches that word. Keep every ABI offset, including the
 * first release delta, unchanged. Diagnostic words never authorize a shot. */
#define M82_BUDGET(p,i) ((p)->log[i].followup_delta_us)
_Static_assert(offsetof(struct runtime, log[1].followup_delta_us)==7076, "budget ABI");
#define SLOW_CODE __attribute__((noinline,section(".slow")))
/* Ordered r2. Passive watch around original refresh. Do not hold any
 * private resource across a native callback. A refresh straddling a
 * threshold change asks the worker for one later factory re-evaluation.
 * No firmware gate bits are accessed here. Keep original x0 result. */
__asm__(".pushsection .slow,\"ax\",%progbits\n"
        ".p2align 2\n"
        ".global m82_factory_refresh\n"
        "m82_factory_refresh:\n"
        "  sub sp, sp, #0x30\n"
        "  b m82_resume_refresh\n"
        ".popsection\n");
extern uint64_t m82_factory_refresh(uint64_t);
SLOW_CODE uint64_t m82_refresh_watch(uint64_t arg)
{
    struct runtime *p=counter_runtime();
    if (!p || ANCHOR->bytes!=sizeof *p) return m82_factory_refresh(arg);
    uint32_t before=__atomic_load_n(&M82_BUDGET(p,9),__ATOMIC_ACQUIRE);
    uint64_t ret=m82_factory_refresh(arg);
    if(before!=__atomic_load_n(&M82_BUDGET(p,9),__ATOMIC_ACQUIRE))
        __atomic_store_n(&M82_BUDGET(p,10),1,__ATOMIC_RELEASE);
    return ret;
}
/* R6. The native AF handler has already run. Decline only NEW AF
 * aliases into PRE once quarantined. The AF release path must still
 * drain pre-existing sources and true GPIO contacts retain both edges.
 * Check after CH_scope, which can call out to the setting services. */
SLOW_CODE int m82_af_live(void)
{
    struct runtime *p=counter_runtime();
    if(!p)return 1;
    uint32_t t=__atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE);
    return t<=2 && !__atomic_load_n(&p->blocked_contacts,__ATOMIC_ACQUIRE);
}
SLOW_CODE int m82_af_scope(void)
{
    return CH_scope() && m82_af_live();
}
/* A previously owned generation must consume its paired edges
 * and finish its writers, even if the menu or release mode changed.
 * No unowned OFF edge enters contact coalescing or runtime allocation. */
SLOW_CODE int m82_gpio_direct(uint64_t level)
{
    if(level && CH_scope())return 0;
    struct runtime *p=counter_runtime();
    return !p || (!p->blocked_contacts && !M82_BUDGET(p,11) &&
                  !p->start_ticket && !m81_capture_owned(p));
}
/* Called outside factory resource locks, before a new full or on tick. A real
 * full-down that won the admission CAS owns the release and the cut.
 * Revoke only an uncommitted rolling hold. Never edit slot disposition
 * or issue a synthetic half-up before the real owners have drained. */
static SLOW_CODE void m82_recheck_scope(struct runtime *p)
{
    if((p->queued_full!=1 && (!p->synthetic || p->full ||
           !p->precycle || p->pending_half_release)) || CH_scope())return;
    uint32_t q=1;
    if(__atomic_compare_exchange_n(&p->queued_full,&q,0,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
        m82_event(p,50);
        return;
    }
    if(!p->synthetic || !p->precycle || p->full || p->pending_half_release ||
       !m81_decide(&p->icon.admission,M81_REVOKED))return;
    uint32_t expected=0;
    if(!__atomic_compare_exchange_n(&p->pending_half_release,&expected,2,0,
                                   __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return;
    m82_event(p,51);
    m8_original_GPIO_input(read32(UINT64_C(0xa03da6a5c)),0);
    __atomic_store_n(&p->pending_half_release,1,__ATOMIC_RELEASE);
}
static SLOW_CODE uint32_t m82_owned_hold(struct runtime *p)
{
    if(__atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE)!=2 ||
       !__atomic_load_n(&p->full,__ATOMIC_ACQUIRE) ||
       !__atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE) ||
       !__atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE) ||
       !__atomic_load_n(&p->native_started,__ATOMIC_ACQUIRE) ||
       !(__atomic_load_n(&p->raw_epoch,__ATOMIC_ACQUIRE)&1) ||
       __atomic_load_n(&p->start_ticket,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE) ||
       !__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE))return 0;
    return __atomic_load_n(&p->generation,__ATOMIC_ACQUIRE);
}
static SLOW_CODE int m82_raw_pool(void)
{
    return !read32(UINT64_C(0xa041cecf0)) && !read32(UINT64_C(0xa03d9d228)) &&
           !read32(UINT64_C(0xa03d9d24c)) &&
           *(volatile uint8_t *)UINT64_C(0xa03d9d220) &&
           *(volatile uint8_t *)UINT64_C(0xa03d9d065);
}
/* R8 experiment. An in-flight next request can outlive the last
 * descriptor. Leave factory free-space arithmetic alone in this narrow
 * phase. No permission to close, resume or retire anything is inferred.
 * Sample the serial and engine again. No lock or service in this probe. */
static SLOW_CODE int m82_pending_frame(void)
{
    const uintptr_t db=UINT64_C(0xa03d9db10);
    if(read32(UINT64_C(0xa03d9912c))!=4)return 0;
    uint32_t current=read32(UINT64_C(0xa03da6bc4));
    return current!=UINT32_MAX && current+1==read32(UINT64_C(0xa03da6bd0)) &&
           read32(db+0x20)==4 && read32(db+0x24)==0x8000 &&
           read32(db+0x2c)==10100 &&
           *(const volatile uint64_t *)UINT64_C(0xa03d9ce18)==UINT64_C(0x40faddc0) &&
           current==read32(UINT64_C(0xa03da6bc4)) &&
           read32(UINT64_C(0xa03d9912c))==4;
}
/* Only the BL at 40F9D158. Keep the factory arithmetic and do not modify
 * the other caller (remaining count). The private side may REDUCE this
 * local availability value only. Original 40F9D15C..1D8 owns dispatch.
 * No writes to permits, event masks, R, writer or contact state. */
SLOW_CODE void m82_raw_budget(uint32_t *pair)
{
    M8_DIRECT(0x40f9d344,void (*)(uint32_t *))(pair);
    struct runtime *p=counter_runtime();
    if(!p || ANCHOR->bytes!=sizeof *p)return;
    uint32_t g=__atomic_load_n(&M82_BUDGET(p,1),__ATOMIC_ACQUIRE);
    if(g && g==m82_owned_hold(p) && m82_raw_pool() &&
       g==__atomic_load_n(&M82_BUDGET(p,1),__ATOMIC_ACQUIRE)) {
        if(m82_pending_frame()) {
            /* The worker may have observed a different phase. Recheck
             * the request on its next tick even if slot pressure persists. */
            m82_increment(&M82_BUDGET(p,14));
            __atomic_store_n(&M82_BUDGET(p,10),1,__ATOMIC_RELEASE);
        } else if(*pair) {
            *pair=0;
            __atomic_store_n(&M82_BUDGET(p,8),1,__ATOMIC_RELEASE);
            m82_increment(&M82_BUDGET(p,3));
        }
        m82_increment(&M82_BUDGET(p,5));
    }
    /* A raw mode input may go away between observation and the
     * original entry guard. Only acknowledge actual arithmetic in
     * this pool. Concurrent native evaluation may also consume it. */
    if(__atomic_load_n(&M82_BUDGET(p,12),__ATOMIC_ACQUIRE) && m82_raw_pool())
        __atomic_store_n(&M82_BUDGET(p,12),0,__ATOMIC_RELEASE);
}
/* Only the PRE worker changes the pressure request. Crossing the high or
 * low mark asks the factory service to re-evaluate its own pools, even
 * when the last write completed without another RAW allocation. No waits
 * in the producer, file service, GPIO, or original budget hook. */
static SLOW_CODE void m82_pressure_stop(struct runtime *p)
{
    uint32_t old=__atomic_load_n(&M82_BUDGET(p,1),__ATOMIC_ACQUIRE);
    uint32_t g=m82_owned_hold(p);
    /* sustained write pressure. One writer, the PRE worker. Use only the unused
     * tails of receipt[15] and [16], never the press timestamp in [0].
     * Start each owned hold at the original threshold. On an observed
     * low crossing after actual private throttling, try one smaller
     * reserve on the NEXT rise. No writer retirement or permission here. */
    _Static_assert(offsetof(struct runtime, log[15].followup_delta_us)==7636,"tier ABI");
    uint32_t tier=M82_BUDGET(p,15);
    if(!g || g!=M82_BUDGET(p,16) || tier>4) {
        M82_BUDGET(p,16)=g;
        M82_BUDGET(p,15)=tier=0;
    }
    if(!g && !old && !__atomic_load_n(&M82_BUDGET(p,8),__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&M82_BUDGET(p,10),__ATOMIC_ACQUIRE))return;
    uint64_t trigger=__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE);
    unsigned busy=0,writing=0;
    if(g)for(unsigned i=0;i<SLOTS;i++){
        unsigned phase=__atomic_load_n(&p->pending[i].phase,__ATOMIC_ACQUIRE);
        busy+=phase!=0;
        writing|=phase==5;
    }
    if(busy>M82_BUDGET(p,7))M82_BUDGET(p,7)=busy;
    /* Only shrink after the preceding request really reduced the
     * native result and drained to its low mark. Keep the first high
     * mark above a full one-second PRE window. At sustained pressure
     * keep one writer supplied while making room for a re-press. */
    static const uint8_t high_at[6]={22,14,8,4,3},low_at[6]={19,10,5,2,1};
    uint32_t high=high_at[tier],low=low_at[tier];
    /* No settings service under the original pool lock. Re-evaluate on
     * the worker, withdraw via the factory recomputation; keep the final
     * slot fence for work already submitted by a real held release. */
    uint32_t want=(g && busy>low && (old==g || (writing && busy>=high) || busy>=25)
                   && CH_scope()) ? g : 0;
    if(g && old==g && tier<4 && busy<=low && m82_raw_pool() &&
       __atomic_load_n(&M82_BUDGET(p,8),__ATOMIC_ACQUIRE) &&
       !m82_pending_frame() && g==m82_owned_hold(p))
        M82_BUDGET(p,15)=tier+1;
    if(want && !m82_raw_pool())want=0;
    if(want && m82_pending_frame()) {
        m82_increment(&M82_BUDGET(p,13));
        want=0; /* release an existing private reduction via factory only */
    }
    if(want!=old){
        __atomic_store_n(&M82_BUDGET(p,1),want,__ATOMIC_RELEASE);
        __atomic_fetch_add(&M82_BUDGET(p,9),1,__ATOMIC_RELEASE);
        m82_increment(&M82_BUDGET(p,want ? 2 : 4));
    }
    /* If the factory path was disabled during release, retain the debt.
     * Retry with the pool enabled. Only a real recomputation can unblock. */
    if((__atomic_load_n(&M82_BUDGET(p,10),__ATOMIC_ACQUIRE) || (want && want!=old) || (!want && __atomic_load_n(&M82_BUDGET(p,8),__ATOMIC_ACQUIRE))) &&
       m82_raw_pool()) {
        __atomic_exchange_n(&M82_BUDGET(p,10),0,__ATOMIC_ACQ_REL);
        if(!want)__atomic_store_n(&M82_BUDGET(p,8),0,__ATOMIC_RELEASE);
        __atomic_store_n(&M82_BUDGET(p,12),1,__ATOMIC_RELEASE);
        M8_DIRECT(0x40f9d0f4,void (*)(void))();
        if(__atomic_exchange_n(&M82_BUDGET(p,12),0,__ATOMIC_ACQ_REL) || !m82_raw_pool())
            __atomic_store_n(&M82_BUDGET(p,10),1,__ATOMIC_RELEASE);
        m82_increment(&M82_BUDGET(p,6));
    }
    /* Last resort. A run which reaches this branch
     * cannot qualify as continuous throttling. Never issue a restart. */
    if(busy<29 || g!=m82_owned_hold(p) ||
       trigger!=__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE))return;
    uint32_t expected=0;
    if(!__atomic_compare_exchange_n(&p->pending_half_release,&expected,2,0,
                                    __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return;
    __atomic_store_n(&p->stop_slots,busy,__ATOMIC_RELEASE);
    __atomic_fetch_add(&p->pressure_stops,1,__ATOMIC_RELAXED);
    m8_original_GPIO_input(read32(UINT64_C(0xa03da6a5c)),0);
    __atomic_store_n(&p->pending_half_release,1,__ATOMIC_RELEASE);
}
/* No timeout or permission mask proves engine retirement. Check
 * the actual input levels, native R, engine, callback and request words.
 * Call this again after the settings read, with registration sealed. */
static SLOW_CODE int m82_release_clear(void)
{
    return !read32(UINT64_C(0xa03da6ab4)) && !read32(UINT64_C(0xa03da6ab8)) &&
           !read32(UINT64_C(0xa03d99160)) && m82_native_idle();
}
/* A quarantine is still terminal for PRE. The next independent edge
 * belongs to stock. Never use this predicate for a PRE offer, a replay,
 * or a live full. Retain all refused contacts across the handback. */
static SLOW_CODE int m82_handback(struct runtime *p)
{
    if(m81_capture_owned(p) || p->start_ticket || !m82_sources_idle(p) ||
       !m82_release_clear() ||
       __atomic_load_n(&M82_BUDGET(p,1),__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&M82_BUDGET(p,8),__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&M82_BUDGET(p,10),__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&M82_BUDGET(p,12),__ATOMIC_ACQUIRE) ||
       !native_budget_restore(p))return 0;
    uint32_t expected=0;
    if(!__atomic_compare_exchange_n(&p->registering,&expected,UINT32_C(0x80000000),0,
                                    __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return 0;
    int ok=!m81_capture_owned(p) && !p->start_ticket &&
           m82_gate_scan(__atomic_load_n(&p->native_half_closed,__ATOMIC_ACQUIRE)==1) &&
           m82_release_clear();
    if(ok)__atomic_store_n(&p->task_state,5,__ATOMIC_RELEASE);
    __atomic_fetch_and(&p->registering,UINT32_C(0x7fffffff),__ATOMIC_RELEASE);
    return ok;
}
/* Idle retirement has no authority to start a new exposure.
 * Entry is after real 1C acknowledgement only. The menu itself can
 * veto new exposures. It cannot own a retired PRE generation forever.
 * Check contacts, counter ownership and actual engine/descriptor state.
 * Do not consume a live request on this branch. */
static __attribute__((noinline,section(".slow"))) int m82_retire_only(struct runtime *p)
{
    uint32_t task=__atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE);
    return (task==2 || task==4) &&
       /* A later half may have had no permission to create PRE.
        * Its 1C still owes a handback. Keep direct authored exposures
        * and live counter publication outside this extra case. */
       (task==4 || __atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE) ||
        ((!__atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE) ||
          __atomic_load_n(&M82_NATIVE_RECONTACT(p),__ATOMIC_ACQUIRE)) &&
         !__atomic_load_n(&p->counter_active,__ATOMIC_ACQUIRE))) &&
       __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE)==1 &&
       !__atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p->start_ticket,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p->counter_busy,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p->half,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p->full,__ATOMIC_ACQUIRE) &&
       m82_sources_idle(p) && m82_release_clear();
}

static __attribute__((noinline,section(".slow"))) int m82_adjacent(struct runtime *p)
{
    uint32_t prev=__atomic_load_n(&M82_POST(p),__ATOMIC_ACQUIRE);
    return prev && p->generation==prev+1;
}
/* Caller holds the registration seal after the old native 1C and
 * m82_auto_ready. Renew only a committed, still-held full after real PRE.
 * Already released taps and other replays retain finite writer handling. */
static SLOW_CODE void m82_recontact_route(struct runtime *p,int issue_full)
{
    uint32_t route=0;
    if(issue_full && (p->precycle || m82_adjacent(p)) && __atomic_load_n(&p->half,__ATOMIC_ACQUIRE)==1 &&
       __atomic_load_n(&p->full,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p->counter_busy,__ATOMIC_ACQUIRE)) {
        __atomic_store_n(&p->counter_active,0,__ATOMIC_RELEASE);
        route=1;
    }
    __atomic_store_n(&M82_NATIVE_RECONTACT(p),route,__ATOMIC_RELEASE);
}
/* The kernel serializes a queued activation after actual exit.
 * An extra entry is only for retirement. A fresh stack never reopens PRE.
 * At most one additional reservation after the first re-entry, before
 * another wait can fail. Neither return code substitutes for an exit. */
static SLOW_CODE void m82_reserve_exit(struct runtime *p, unsigned slot)
{
    int32_t rc=M8_DIRECT(0x401855e0,int32_t (*)(int32_t))((int32_t)p->task_id);
    __atomic_store_n(&M82_BUDGET(p,slot),rc?(uint32_t)rc:1u,__ATOMIC_RELEASE);
}
static SLOW_CODE int m82_worker_entry(struct runtime *p)
{
    uint32_t t=__atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE);
    if(t!=4)return t==1 || t==2;
    if(!__atomic_exchange_n(&M82_BUDGET(p,18),1,__ATOMIC_ACQ_REL))
        m82_reserve_exit(p,19);
    return 1;
}
static void preacquire_worker(void *context)
{
    struct runtime *p=context;
    if(!m82_worker_entry(p))return;
    uint32_t retire_waits=0;
    uint32_t qualified=0,previous_count=UINT32_MAX,wait_failed=0;
    uint64_t qualify_at=0;
    for(;;) {
        m82_recheck_scope(p);
        if(p->task_state==4 || __atomic_load_n(&p->half_close_ack,__ATOMIC_ACQUIRE)==3 ||
           (!(p->gate_count&15) && m82_stalled(p,&previous_count))) {
            __atomic_store_n(&p->task_state,4,__ATOMIC_RELEASE);
            /* Only a waiting request is revocable here. Do not touch
             * CHECKING, COMMITTED, RENEWING, or any native resource. */
            uint32_t waiting=1;
            if(p->pending_half_release || p->native_half_closed)
                __atomic_compare_exchange_n(&p->queued_full,&waiting,0,0,
                                        __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
            if(m82_handback(p))return;
        }
        /* Physical full-up and half-up can arrive in either order.
         * Keep the ordinary cancel mailbox unchanged. Re-check only on
         * worker ticks while the original half release is pending. */
        if (p->pending_half_release && p->trigger_us && !p->half && !p->full &&
            !p->queued_full && !p->replay_state && !read32(UINT64_C(0xa03da6ab8))) {
            uint32_t g=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE);
            if(p->cancel_probe_pad!=g) {
                p->cancel_probe_pad=g;
                __atomic_store_n(&p->cancel_focus_generation,g,__ATOMIC_RELEASE);
            }
        }
        if (__atomic_load_n(&p->cancel_focus_generation,__ATOMIC_ACQUIRE))m81_cancel_focus(p);
        /* Physical half-up already stops the authored native full level.
         * Native half-up cancels construction tasks: keep that logical half
         * only until original writer/descriptor callbacks and original gates
         * really join. No native completion/ownership state is edited. */
        /* Close the actual old half after private descriptors and native R
         * retire. AF-C permission may require that very half-stop; admission
         * is still required after1C and before replay/new capture. */
        /* Pending 2 still fences re-entry and retires the old writer,
         * but the GPIO producer has not returned from native full-up yet.
         * Native half-up must not race that call's deferred-edge check. */
        /* Never re-arm or close the native half under a still-held
         * original full. A queued new full is a distinct contact. */
        if(__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE)==1 &&
           !(p->half && !p->icon.expired && p->icon.admission==M81_REVOKED) &&
           (!__atomic_load_n(&p->full,__ATOMIC_ACQUIRE) ||
            __atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE) ||
            !__atomic_load_n(&p->half,__ATOMIC_ACQUIRE)) &&
           __atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE)!=3 &&
           m82_sources_idle(p) &&
           native_budget_restore(p)) {
            goto close_half;
        }
        /* A full can arrive before any PRE source/config view exists. Retire
         * the original half through its original input service, as a normal
         * half-up would. Capture still waits for actual native gates below. */
        if(__atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE)==1 &&
           !__atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->native_half_closed,__ATOMIC_ACQUIRE) &&
           m82_sources_idle(p) && native_budget_restore(p)) {
            __atomic_store_n(&p->pending_half_release,1,__ATOMIC_RELEASE);
close_half:
            /* A physical full can win inside the worker's native half-down
             * call, before m82_new_half publishes its ticket. The old half
             * is now fenced by pending_half_release. Retire its offer too.
             * No other worker can be issuing at this point. */
            __atomic_store_n(&p->start_ticket,0,__ATOMIC_RELEASE);
            __atomic_store_n(&p->replay_state,3,__ATOMIC_RELEASE);
            __atomic_store_n(&p->synthetic,0,__ATOMIC_RELEASE);
            p->native_half_closed=0;
            p->half_close_deadline_us=now_us()+UINT64_C(2000000);
            __atomic_store_n(&p->half_close_ack,1,__ATOMIC_RELEASE);
            if(__atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE))p->precycle=0;
            m82_event(p,28);
            m8_original_GPIO_input(read32(UINT64_C(0xa03da6a58)),0);
        }
        /* Snapshot only a previously published, still withdrawable PRE
         * offer. A new half reopened by the handoff below gets its native
         * half immediately. Let the worker revisit automatic PRE after a
         * wait and a fresh check. Never defer the real full or Key1C. */
        uint32_t ticket=__atomic_load_n(&p->start_ticket,__ATOMIC_ACQUIRE);
        int issue_full=0;
        if(__atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE)==3) {
            if(now_us()>=p->half_close_deadline_us) {
                uint32_t requested=1;
                if(__atomic_compare_exchange_n(&p->half_close_ack,&requested,3,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
                    p->faults++;m82_event(p,30); /* only a late actual key1C may finish */
                }
            }
            int permit=0;
            if(!__atomic_load_n(&p->half_close_ack,__ATOMIC_ACQUIRE) &&
               __atomic_load_n(&p->native_half_closed,__ATOMIC_ACQUIRE) &&
               /* The real 1C has already run. A drained writer is not an
                * idle capture engine. Keep the previous PRE generation
                * until DB10, engine and the callback slot have retired.
                * A plain tap still takes the original close path. */
               ((p->task_state!=4 &&
                 (permit=((p->precycle || m82_adjacent(p) || __atomic_load_n(&M82_NATIVE_RECONTACT(p),__ATOMIC_ACQUIRE)) ? m82_auto_ready(p) : m82_joined(p)))) ||
                m82_retire_only(p)) &&
               native_budget_restore(p)) {
                /* A fresh producer could have entered during the slot scan.
                 * Seal the last check and verify the entire table again.
                 * No spinning. Late CH admissions get the existing explicit
                 * unavailable result and never acquire the next generation. */
                uint32_t free_count=0;
                if(__atomic_compare_exchange_n(&p->registering,&free_count,UINT32_C(0x80000000),0,
                                               __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
                    if(slots_idle(p)) {
                        /* Keep the returned 1C fenced while arbitrating
                         * the old full. Expiry yields this handoff to the held
                         * half. A renewal or busy engine retries next tick.
                         * Only the worker can own a committed full. */
                        if(p->task_state!=4 &&
                           __atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE)) {
                            issue_full=m82_take_full(p,permit);
                            if(!issue_full && __atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE))
                                goto unseal;
                        }
                        if(!permit){
                            /* Never pass ownership across an incoming edge.
                             * In-flight registrations remain fenced. */
                            if(__atomic_load_n(&p->half,__ATOMIC_ACQUIRE) ||
                               __atomic_load_n(&p->full,__ATOMIC_ACQUIRE) ||
                               __atomic_load_n(&p->counter_busy,__ATOMIC_ACQUIRE) ||
                               __atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE) ||
                               !m82_release_clear())goto unseal;
                            __atomic_store_n(&p->counter_active,0,__ATOMIC_RELEASE);
                        }
                        /* Still under the registration seal after native 1C. */
                        m82_recontact_route(p,issue_full);
                        __atomic_store_n(&p->precycle,0,__ATOMIC_RELEASE);
                        /* Own the handoff before opening the physical contact path.
                         * Bit 0 is physical half. Bit 1 is private to this very short
                         * handoff. GPIO only changes bit 0 until the owner drops 1.
                         * A new real full is still queued by its original consumer. */
                        __atomic_fetch_or(&p->half,2,__ATOMIC_ACQ_REL);
                        __atomic_store_n(&p->pending_half_release,0,__ATOMIC_RELEASE);
                        __atomic_store_n(&p->replay_state,0,__ATOMIC_RELEASE);
                        /* The next generation requires two observations of its own. */
                        previous_count=UINT32_MAX;
                        m82_event(p,14);
                        uint32_t up=2;
                        if(p->task_state==4 || __atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE) ||
                           __atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE)) {
                            __atomic_fetch_and(&p->half,1,__ATOMIC_ACQ_REL);
                        } else if(!__atomic_compare_exchange_n(&p->half,&up,0,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
                            m82_new_half(p,read32(UINT64_C(0xa03da6a58)));
                            uint32_t down=3;
                            if(!__atomic_compare_exchange_n(&p->half,&down,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
                                /* A release inside the native down call must follow
                                 * it, with a fresh actual Key1C return, never precede it. */
                                __atomic_store_n(&p->start_ticket,0,__ATOMIC_RELEASE);
                                __atomic_store_n(&p->pending_half_release,1,__ATOMIC_RELEASE);
                                __atomic_fetch_and(&p->half,1,__ATOMIC_ACQ_REL);
                            }
                        }
                    }
unseal:
                    __atomic_fetch_and(&p->registering,UINT32_C(0x7fffffff),__ATOMIC_RELEASE);
                }
            }
        }
        /* A real short full can finish before the old native epoch joins.
         * Retain one pending press, then use the original finite-limit path.
         * No synthetic RAW-ready, key acknowledgment or owner transition. */
        if(issue_full || (p->task_state!=4 && __atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE)==1 &&
           !__atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) &&
           __atomic_load_n(&p->native_half_closed,__ATOMIC_ACQUIRE) &&
           m82_joined(p) &&
           native_budget_restore(p))) {
            if(issue_full || m82_take_full(p,1)) {
                uint64_t trigger=__atomic_load_n(&p->queued_trigger_us,__ATOMIC_ACQUIRE);
                if(!__atomic_load_n(&M82_NATIVE_RECONTACT(p),__ATOMIC_ACQUIRE))counter_begin(p);
                p->precycle=0;
                p->replay_baseline=__atomic_load_n(&p->deferred,__ATOMIC_ACQUIRE);
                p->replay_ack=0;p->replay_deadline_us=0;
                p->replay_hard_deadline_us=now_us()+UINT64_C(2000000);
                __atomic_store_n(&p->trigger_us,trigger,__ATOMIC_RELEASE);
                __atomic_store_n(&p->replay_state,1,__ATOMIC_RELEASE);
                __atomic_store_n(&p->queued_full,0,__ATOMIC_RELEASE);
                m82_event(p,24);
                p->native_half_closed=0;
                m8_original_GPIO_input(read32(UINT64_C(0xa03da6a58)),1);
                m8_original_GPIO_input(read32(UINT64_C(0xa03da6a5c)),1);
            }
        }
        if(__atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE)==1 &&
           !__atomic_load_n(&p->full,__ATOMIC_ACQUIRE)) {
            uint64_t at=now_us();
            unsigned route=__atomic_load_n(&M82_NATIVE_RECONTACT(p),__ATOMIC_ACQUIRE);
            int produced=route ? route==2 : __atomic_load_n(&p->deferred,__ATOMIC_ACQUIRE)>p->replay_baseline;
            int ack=__atomic_load_n(&p->replay_ack,__ATOMIC_ACQUIRE);
            int timeout=at>=p->replay_hard_deadline_us;
            if((ack && produced && p->replay_deadline_us && at>=p->replay_deadline_us) || timeout) {
                if(timeout && !(ack && produced)){p->faults++;m82_event(p,26);}
                __atomic_store_n(&p->replay_state,2,__ATOMIC_RELEASE);
                __atomic_store_n(&p->pending_half_release,1,__ATOMIC_RELEASE);
                m82_event(p,25);
                m8_original_GPIO_input(read32(UINT64_C(0xa03da6a5c)),0);
            }
        }
        /* CH20 has no HSFC object ring to discard an ineligible object.
         * Qualify the revocable offer instead, before creating a train.
         * Two nominal CH periods for a fresh hold. A contact inside the
         * three-period re-arm band needs the shortest d4 history (six).
         * These are CH policy choices, not the native HSFC budget. */
        uint32_t previous=qualified;
        qualified=0;
        if(p->task_state!=4 && ticket && ticket!=M82_ISSUING &&
           !__atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) &&
           __atomic_load_n(&p->half,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->full,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE) && native_window_us()==p->window_us && p->window_us &&
           m82_auto_ready(p)) {
            /* A failed observation or a new generation restarts the
             * interval. Only the worker owns this clock. No busy waits. */
            uint64_t stamp=now_us();
            if(previous!=ticket){
                uint64_t since=__atomic_load_n(&p->icon.half_since_us,__ATOMIC_ACQUIRE);
                int recent=since+UINT64_C(1850000)<p->half_close_deadline_us;
                /* No previous close: preserve cold-start filtering.
                 * A previous, settled 1C and fresh ownership checks let
                 * the next hold qualify in one CH20 period. A rapid
                 * recontact still needs the entire six-period interval. */
                qualify_at=stamp+(recent?300000u:p->half_close_deadline_us?50000u:100000u);
            }
            if(stamp<qualify_at){qualified=ticket;goto worker_tick;}
            /* A configuration-stage view must reach the original derived
             * apply before capture starts. Never write its caches or ready bits. */
            /* Preparation may yield. Leave the generation ticket withdrawable
             * until after a second read, without spinning on either task. */
            if(!native_budget_prepare(p) || native_window_us()!=p->window_us ||
               !m82_auto_ready(p))goto worker_tick;
            m82_event(p,18);
            if(__atomic_compare_exchange_n(&p->start_ticket,&ticket,M82_ISSUING,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
                __atomic_store_n(&p->synthetic,1,__ATOMIC_RELEASE);
                counter_begin(p);
                __atomic_store_n(&p->precycle,1,__ATOMIC_RELEASE);
                __atomic_store_n(&p->native_started,0,__ATOMIC_RELEASE);
                m82_increment(&p->start_count);
                __atomic_store_n(&p->icon.half_since_us,now_us(),__ATOMIC_RELEASE);
                /* An uncommitted cancellation during setup requires only
                 * the real half-up. A release during the call is delivered
                 * once by this worker after the native down call returns. */
                if(__atomic_load_n(&p->start_ticket,__ATOMIC_ACQUIRE)==M82_ISSUING ||
                   __atomic_load_n(&p->trigger_us,__ATOMIC_ACQUIRE)) {
                    m82_event(p,5);
                    uint32_t line=read32(UINT64_C(0xa03da6a5c));
                    m8_original_GPIO_input(line,1);
                    uint32_t busy=M82_ISSUING;
                    if(!__atomic_compare_exchange_n(&p->start_ticket,&busy,0,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))
                        m8_original_GPIO_input(line,0);
                }
            }
        }
        /* No native gate scan merely to clear an inactive counter. */
        if(__atomic_load_n(&p->counter_active,__ATOMIC_ACQUIRE) && m81_restore_ready(p))
            __atomic_store_n(&p->counter_active,0,__ATOMIC_RELEASE);
        /* No temporary d2 override exists. Avoid a second
         * unused d2 query on every idle tick. The mandatory checks
         * before closing, handing back or replaying remain above. */
worker_tick:;
        /* Expiration only applies to PRE. During a committed real hold
         * GPIO still controls both contacts. The committed PRE worker
         * has no frame work. Poll twice per nominal CH20 frame while
         * the physical full is held. Keep the original short intervals
         * during PRE, key replay and release. The first background
         * cleanup after an asynchronous up can be 15 ticks later. */
        uint32_t committed=__atomic_load_n(&p->full,__ATOMIC_ACQUIRE);
        /* Expiry already requires half. Avoid its clock call when idle. */
        if(!committed && __atomic_load_n(&p->half,__ATOMIC_ACQUIRE))m8_icon_tick(p);
        m82_pressure_stop(p); /* also repay a budget recheck after physical release */
        p->gate_count++;
        /* A post-cut half-up does not directly set the AF mailbox.
         * Observe that private edge between waits, also during a real full.
         * For the first 32 retirement waits, poll the original owner and
         * 1C gates each tick. A re-press while draining
         * can miss both final writer retirement and the subsequent 1C
         * by a slow interval each. Extend the same one-tick waits
         * only while the contact is held. Cap at 128 total fast waits.
         * Long drains then resume the usual cadence.
         * No GPIO task call, UI state write, or synthetic completion. */
        uint32_t retiring=__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE);
        if(!retiring)retire_waits=0;
        uint32_t fast=retiring && retire_waits<(p->half ? 128u : 32u);
        if(fast)retire_waits++;
        uint32_t active=!retiring && p->synthetic && p->precycle;
        uint32_t held=active && !committed && p->half && (p->raw_epoch&1) && !p->replay_state;
        uint32_t slice=held?2:active && committed?25:fast?1:10;
        for(uint32_t left=held?10:slice;left;left-=slice) {
            if(__atomic_load_n(&p->cancel_focus_generation,__ATOMIC_ACQUIRE) ||
               (!retiring && __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE)))break;
            int32_t rc=m8_native_wait_tick(slice);
            if(rc){
                p->worker_error=(uint32_t)rc;
                __atomic_store_n(&p->task_state,4,__ATOMIC_RELEASE);
                /* Give the next iteration a chance to return to native
                 * if idle. Never busy-loop on a broken wait service. */
                if(wait_failed)return;
                wait_failed=1;break;
            }
            wait_failed=0;
        }
    }
}
static void start_worker(struct runtime *p)
{
    uint32_t expected=0;
    if(!__atomic_compare_exchange_n(&p->task_state,&expected,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return;
    void *stack=M8_DIRECT(0x40d30458,void *(*)(uint32_t,uint32_t))(8192,0);
    if(!stack){p->worker_error=1;__atomic_store_n(&p->task_state,3,__ATOMIC_RELEASE);return;}
    struct native_task {
        uint32_t attributes,reserved;uintptr_t context,entry;
        uint32_t priority,reserved2;uint64_t stack_bytes;uintptr_t stack;
        uint32_t processor,affinity;
    } task={0,0,(uintptr_t)p,(uintptr_t)preacquire_worker,28,0,8192,(uintptr_t)stack,1,UINT32_MAX};
    _Static_assert(sizeof task==56,"Original native task ABI");
    int32_t id=M8_DIRECT(0x40185064,int32_t (*)(const void *))(&task);
    if(id<1){p->worker_error=(uint32_t)id;__atomic_store_n(&p->task_state,3,__ATOMIC_RELEASE);
        M8_DIRECT(0x40d30498,void (*)(void *))(stack);return;}
    p->task_id=(uint32_t)id;p->worker_stack=(uintptr_t)stack;
    int32_t rc=M8_DIRECT(0x401855e0,int32_t (*)(int32_t))(id);
    if(rc)p->worker_error=(uint32_t)rc;
    expected=1;
    __atomic_compare_exchange_n(&p->task_state,&expected,rc?3u:2u,0,
                                __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
    if(!rc && __atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE)!=5)
        m82_reserve_exit(p,17);
}
void m8_key_dispatch(uint32_t message,const void *argument)
{
    struct runtime *p=0;
    p=m82_active_runtime();
    if(message==0x1a) {
        /* Retain the pre-dispatch scope check for existing owners. An
         * idle late Key1A needs only its native body. Detect a new owner
         * arriving inside that body and qualify it before activation. */
        int cold=p && !__atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE);
        int owned=cold && m81_capture_owned(p);
        int scoped=owned && CH_scope();
        m8_original_key_dispatch(message,argument);
        /* Key1A may return after the entire physical tap. A queued
         * full still needs its consumer. start_worker has a one-shot CAS. */
        if(cold && (scoped || (!owned && m81_capture_owned(p) && CH_scope())) &&
           m81_capture_owned(p))
            start_worker(p);
        return;
    }
    if(p && !m81_capture_owned(p)){m8_original_key_dispatch(message,argument);return;}
    if(p && message==0x1b) {
        if(__atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE)==1 &&
           !__atomic_exchange_n(&p->replay_ack,1,__ATOMIC_ACQ_REL))
            __atomic_store_n(&p->replay_deadline_us,now_us()+UINT64_C(150000),__ATOMIC_RELEASE);
        if(__atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE) &&
           __atomic_exchange_n(&p->native_started,1,__ATOMIC_ACQ_REL))m82_event(p,33);
    }
    if(p && message==0x1c) {
        m82_event(p,8);
        /* Claim only the real 1C. The timeout may promote 1 to 3 at
         * any instruction. A failed strong CAS returns that new value.
         * A second attempt is legal only for 3, never idle or in-flight. */
        uint32_t ack=1;
        if(__atomic_compare_exchange_n(&p->half_close_ack,&ack,2,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE) ||
           (ack==3 && __atomic_compare_exchange_n(&p->half_close_ack,&ack,2,0,
                                                   __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))) {
            /* This original key is the asynchronous consumer of our real
             * original half-up. It must run even if a newer physical half
             * is held. Do not acknowledge until that native body returns. */
            m8_original_key_dispatch(message,argument);
            if (__atomic_load_n(&p->cancel_finish_pending,__ATOMIC_ACQUIRE))m81_finish_cancel(p);
            __atomic_store_n(&p->native_half_closed,1,__ATOMIC_RELEASE);
            __atomic_store_n(&p->half_close_ack,0,__ATOMIC_RELEASE);
            m82_event(p,29);return;
        }
        /* The merged logical full contact stays held while physically half
         * pressed. A late physical/native key-up cannot retire this epoch.
         * A genuine half release clears synthetic before publishing full-up. */
        if(__atomic_load_n(&p->half,__ATOMIC_ACQUIRE) &&
           !__atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE) &&
           __atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE))return;
    }
    if(p && message==0x19) {
        m82_event(p,7);
        uint32_t ack=__atomic_load_n(&p->half_close_ack,__ATOMIC_ACQUIRE);
        if(ack==1 || ack==3 || (ack==2 && __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE))){m8_original_key_dispatch(message,argument);return;}
        if(__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE))return;
        if(__atomic_load_n(&p->half,__ATOMIC_ACQUIRE) &&
           (__atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE)||CH_scope()))return;
    }
    m8_original_key_dispatch(message,argument);
}
/* The dispatcher serializes all physical GPIO and AF aliases. Reserve
 * bit 0 first so a new AF-only down cannot slip into stock during a
 * late 1C. Refuse that alias without publishing a blocked real edge.
 * Never undo bit 1 (worker handoff) or another producer's held level. */
static SLOW_CODE int m82_submit_half(struct runtime *p,uint32_t line,int alias)
{
    uint32_t before=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE);
    uint32_t held=__atomic_fetch_or(&p->half,1,__ATOMIC_ACQ_REL);
    if(alias && (__atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE)>2 ||
                 __atomic_load_n(&p->blocked_contacts,__ATOMIC_ACQUIRE))) {
        if(!(held&1))__atomic_fetch_and(&p->half,~1u,__ATOMIC_ACQ_REL);
        return 0;
    }
    if(!held && !__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE) &&
       __atomic_load_n(&p->half,__ATOMIC_ACQUIRE)==1 &&
       __atomic_load_n(&p->generation,__ATOMIC_ACQUIRE)==before)
        m82_new_half(p,line);
    return 1;
}
SLOW_CODE int m82_af_half(uint32_t line)
{
    if(!CH_scope())return 0;
    struct runtime *p=runtime();
    return p && m82_submit_half(p,line,1);
}
/* Evaluate while the real old level is still present, prior to
 * claiming its release. Never enter a drain without winning the claim.
 * An ordinary half-up still owns its original cancellation duties. */
static __attribute__((noinline)) int m82_reserve_release(struct runtime *p,int full_up)
{
    uint32_t drain=m82_owned_hold(p);
    uint64_t key=p->trigger_us;
    if(!drain || !key || m82_post_key(p)!=key ||
       !pending_resolved(p) || !m82_live_key(p,key)){
        if(full_up)return 0;
        drain=0;
    }
    uint32_t free=0;
    if(!__atomic_compare_exchange_n(&p->pending_half_release,&free,2,0,
                                    __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return 0;
    if(drain)__atomic_store_n(&M82_DRAIN(p),drain,__ATOMIC_RELEASE);
    return 1;
}
__attribute__((optimize("no-tree-ter"))) void m8_GPIO_input(uint32_t logical,uint64_t level)
{
    uint32_t half=read32(UINT64_C(0xa03da6a58));
    uint32_t full=read32(UINT64_C(0xa03da6a5c));
    /* PRE owns only physical shutter contacts. Forward all other GPIO
     * events unchanged, including while a PRE generation is retiring. */
    if(logical!=half && logical!=full){m8_original_GPIO_input(logical,level);return;}
    struct runtime *p=0;
    p=m82_active_runtime();
    /* Ordered r4. GPIO serializes contact edges. Only a full-up already
     * delivered by our half-up can leave this single-use token. Its
     * physical tail must not close a new PRE window after handoff.
     * The old cut was already closed on the half-up path. */
    if(p && logical==full && !level &&
       __atomic_exchange_n(&M82_BUDGET(p,11),0,__ATOMIC_ACQ_REL)) {
        __atomic_store_n(&p->full,0,__ATOMIC_RELEASE);
        return;
    }
    if(p && (p->blocked_contacts || __atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE)==4)){
        /* Input task is serialized. A refused half may straddle handback.
         * Consume the rest of that physical press, even after native idle. */
        uint32_t *held=logical==half ? &p->half : &p->full;
        /* Bit 1 is the worker's handoff fence, never a physical half.
         * A refused down on that instruction must consume its up too. */
        if(!(__atomic_load_n(held,__ATOMIC_ACQUIRE)&1)){
            uint32_t bit=logical==half ? 1u : 2u;
            if(level)p->blocked_contacts|=bit;else p->blocked_contacts&=~bit;
            return;
        }
        if(level)return;
        if(p->native_half_closed && !p->replay_state && !p->synthetic){
            *held=0;return;
        }
    }
    /* R14. A closed epoch does not own a later full. An OFF half
     * already sent to stock can straddle a switch to ON. Pass the
     * paired full straight through when no PRE contacts, outstanding
     * slots, pending close or replay can claim it. The quarantine and
     * one-use release fences above retain their original priority. */
    if(!m81_capture_owned(p) && (logical==full || !CH_scope())){
        m8_original_GPIO_input(logical,level);return;
    }
    /* A closing generation owns both edges of a physical half.
     * The transient scope query can change as AF / menu state changes.
     * A raw forwarded down here would lose its up in the pending path. */
    if(level<=1 && logical==half && level &&
       ((p && __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE)) ||
         CH_scope())) {
        if(!p)p=runtime();
        if(p){
            (void)m82_submit_half(p,logical,0);
            return;
        }
    }
    if(p && level<=1 && logical==full) {
        /* Expiry owns both edges until a fresh physical half-down.
         * Never feed a stale full into the pending-epoch replay queue. */
        if(level) {
            /* No consumer yet. Withdraw only a still-open ticket. A worker
             * which already won ISSUING keeps all its original obligations. */
            if(__atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE)!=2){
                uint32_t g=p->generation;
                if(g && __atomic_compare_exchange_n(&p->start_ticket,&g,0,0,
                              __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
                    __atomic_store_n(&p->half,0,__ATOMIC_RELEASE);
                    m8_original_GPIO_input(logical,level);return;
                }
            }
            if(p->synthetic && !p->full && !p->pending_half_release && !p->queued_full)
                m82_recheck_scope(p);
            if(!m81_decide(&p->icon.admission,M81_COMMITTED))return;
            if(__atomic_load_n(&p->full,__ATOMIC_ACQUIRE))return;
            m82_claim(p,M82_RENEWING);
            __atomic_store_n(&p->full,1,__ATOMIC_RELEASE);
            uint32_t offer=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE);
            __atomic_compare_exchange_n(&p->start_ticket,&offer,0,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
            uint32_t authored=offer==M82_ISSUING || __atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE);
            uint32_t queued=__atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE);
            if(queued==M82_RENEWING ||
               __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) ||
               __atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE) ||
               (!authored && CH_scope())) {
                /* Never replace a valid or committed request. */
                if(queued && queued!=M82_RENEWING) {
                    m82_increment(&p->overflow);
                    return;
                }
                uint64_t at=now_us();
                uint64_t first=queued ? m82_press(p,at) : at;
                if(at-first>=UINT64_C(2000000))first=at;
                __atomic_store_n(&p->queued_trigger_us,first,__ATOMIC_RELEASE);
                __atomic_store_n(&p->log[0].followup_delta_us,(uint32_t)(at-first),__ATOMIC_RELEASE);
                __atomic_store_n(&p->queued_full,1,__ATOMIC_RELEASE);
                m82_event(p,27);return;
            }
            if(!authored)p->precycle=0;
            /* GPIO serializes real edges. Publish intent
             * before sampling time, so a writer cannot expire a frame
             * while its inclusive cut is still being assembled. */
            __atomic_fetch_add(&p->cut_publication,1,__ATOMIC_ACQ_REL);
            uint64_t trigger=now_us();
            if(authored && (offer==M82_ISSUING || p->precycle))limit_begin(p,trigger);
            __atomic_store_n(&p->trigger_us,trigger,__ATOMIC_RELEASE);
            __atomic_fetch_add(&p->cut_publication,1,__ATOMIC_RELEASE);
            for(unsigned i=0;i<SLOTS;i++) {
                struct pending_plan *e=&p->pending[i];
                if(__atomic_load_n(&e->phase,__ATOMIC_ACQUIRE)!=2 || e->generation!=p->generation)continue;
                if(m82_selected_time(e->requested_us,p->trigger_us,p->window_us)) {
                    if(authored && p->precycle) {
                        /* No GPIO wait or repeated scan while a publisher is active.
                         * Compose/writer callbacks resolve pending entries. */
                        if(m81_bind_at(p,e,0)<0)break;
                    } else (void)commit_entry(p,e,p->trigger_us);
                }
            }
            __atomic_store_n(&p->full,1,__ATOMIC_RELEASE);
            m82_event(p,6);
            /* In-flight registered requests are committed too; producer/
             * encoder completion can follow physical full-up. Their original
             * native owners, writer and completion callbacks still retire. */
            /* The authored native held level is already1. A real full edge
             * commits our cache, without submitting a second native press. */
            if(authored)return;
        }else {
            if(__atomic_load_n(&p->icon.admission,__ATOMIC_ACQUIRE)==M81_REVOKED)return;
            m81_close_cut(p,now_us());
            /* When a real full-up ends a committed single-RAW train with
             * its own outstanding native writes, end that level now.
             * Do not restart rolling acquisition in the intervening gap.
             * The worker still owns 1C and a renewed physical half.
             * Never synthesize completion of pending RAW or native work. */
            int close=m82_reserve_release(p,1);
            if(__atomic_load_n(&p->full,__ATOMIC_ACQUIRE) && !__atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE))
                __atomic_store_n(&p->icon.half_since_us,now_us(),__ATOMIC_RELEASE);
            __atomic_store_n(&p->full,0,__ATOMIC_RELEASE);
            __atomic_store_n(&p->icon.admission,M81_OPEN,__ATOMIC_RELEASE);
            if(close){
                m8_original_GPIO_input(full,0);
                __atomic_store_n(&p->pending_half_release,1,__ATOMIC_RELEASE);
                return;
            }
            if(m82_claim(p,0))return;
            if(__atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE) ||
               __atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE))return;

            /* One native acquisition epoch spans the whole physical half.
             * Keep its original held level across real full releases; the
             * same owned stream returns to rolling preacquisition. Releasing
             * and immediately restarting a stream races its plane consumers. */
            if(__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) ||
               __atomic_load_n(&p->start_ticket,__ATOMIC_ACQUIRE)==M82_ISSUING ||
               __atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE))return;
        }
    }
    if(p && logical==half && level==0) {
        uint32_t held=__atomic_fetch_and(&p->half,2,__ATOMIC_ACQ_REL);
        if(held&1)m82_increment(&p->cancellations);
        /* A transient up while reopening may be followed by another
         * physical down before the worker returns. The worker still
         * owns this ticket and reconciles the final held level. */
        if(held&2)return;
        uint32_t offered=__atomic_exchange_n(&p->start_ticket,0,__ATOMIC_ACQ_REL);
        uint32_t issuing=offered==M82_ISSUING;
        if(!issuing && __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE))return;
        m81_close_cut(p,now_us());
        if(__atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE) ||
           __atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE))return;
        /* A tap may withdraw the ticket before PRE ever issues a full.
         * If the worker exists, join the real Key1C just as for a submitted
         * cycle. Never send a full-up for a full that was not issued. */
        if(offered && !issuing && __atomic_load_n(&p->task_state,__ATOMIC_ACQUIRE)==2 &&
           !__atomic_load_n(&p->worker_error,__ATOMIC_ACQUIRE)) {
            __atomic_store_n(&p->pending_half_release,1,__ATOMIC_RELEASE);
            return;
        }
        if((issuing || __atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE)) && ((p->raw_epoch&1) || __atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE))) {
            /* A half-up can be delivered before its physical full-up.
             * It must publish the same old-group drain when eligible.
             * The old token still consumes exactly one trailing full-up. */
            if(m82_reserve_release(p,0)) {
                uint32_t cancelled_generation=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE);
                m82_event(p,13);
                if(!issuing) {
                    if(__atomic_load_n(&p->full,__ATOMIC_ACQUIRE)) {
                        /* The old cut is sealed, this GPIO task owns the
                         * cancellation and pending==2 excludes handoff.
                         * Reopen only a committed admission. A later
                         * physical up cannot change a new admission. */
                        uint32_t commit=M81_COMMITTED;
                        __atomic_compare_exchange_n(&p->icon.admission,&commit,
                                M81_OPEN,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
                        __atomic_store_n(&M82_BUDGET(p,11),1,__ATOMIC_RELEASE);
                    }
                    m8_original_GPIO_input(full,0);
                }
                __atomic_store_n(&p->pending_half_release,1,__ATOMIC_RELEASE);
                if (!p->trigger_us && !p->full && !p->half && !p->icon.expired)
                    __atomic_store_n(&p->cancel_focus_generation,cancelled_generation,__ATOMIC_RELEASE);
            }
            return;
        }
        if(__atomic_exchange_n(&p->synthetic,0,__ATOMIC_ACQ_REL))
            m8_original_GPIO_input(full,0);
    }
    m8_original_GPIO_input(logical,level);
}
void m8_SOD_request(const void *request)
{
    /* Original40F9F794 branches on byte8 to its silent path40F9F85C.
     * Keep its request, timer and scheduling consumers; do not synthesize an
     * audio completion or touch the user's persisted sound/volume setting. */
    /* A real half-up clears synthetic before a queued SOD request can run.
     * Keep that request quiet while its owned precycle is still uncommitted.
     * A direct real full resets precycle when unauthored, and full/CH scope
     * retain the original audible path. No PCM completion or native flag write. */
    struct runtime *p=0;
    p=m82_active_runtime();
    if(p && __atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p->full,__ATOMIC_ACQUIRE) && CH_scope()) {
        uint64_t quiet[3];copy(quiet,request,sizeof quiet);
        ((uint8_t *)quiet)[8]=0;
        m82_event(p,9);
        /* A silent request cancels the native fast timer and sets D63E.
         * Its phase4 then skips the audible tail. Stop a preceding real
         * voice through the SOD task's original bit0 consumer first; that
         * task and the original audio callback own actual retirement. */
        /* Other factory kinds and selected custom PCM keep their existing behavior.
         * Only an active native Type-A voice needs the missing stop. */
        if(native_TypeA_active())
            M8_DIRECT(0x40c002a0,void (*)(uintptr_t,uint32_t))(UINT64_C(0xa03d9d570),1);
        M8_DIRECT(0x40f9fe58,void (*)(const void *))(quiet);
        return;
    }
    M8_DIRECT(0x40f9fe58,void (*)(const void *))(request);
}

/* Called only by the two release-indicator readers in CaptureBlackoutControl.
 * Preserve the original settings service and its source/line arguments.
 * A worker-owned half press may acquire an image while the user is still
 * composing. Select the native indicator-off branch for that interval. */
static int suppress_release_indicator(void)
{
    struct runtime *p=counter_runtime();
    if(p && __atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE) &&
       !__atomic_load_n(&p->full,__ATOMIC_ACQUIRE)) {
        /* A queued indication can arrive after half-up. Keep a cancelled
         * generation quiet, but let a completed physical press drain. */
        uint32_t half = __atomic_load_n(&p->half, __ATOMIC_ACQUIRE);
        int untriggered = !__atomic_load_n(&p->trigger_us, __ATOMIC_ACQUIRE);
        if ((half || untriggered) && CH_scope())
            return 1;
    }
    return 0;
}

uint32_t m8_release_indicator(uint32_t property, const char *source, uint32_t line)
{
    uint32_t configured = M8_DIRECT(0x41016980, uint32_t (*)(uint32_t, const char *, uint32_t))
                              (property, source, line);
    if (property == UINT32_C(0x0200178c) && configured && suppress_release_indicator())
        return 0;
    return configured;
}

uint32_t m8_release_indicator_result(const void *request)
{
    uint32_t selected = M8_DIRECT(0x40f9e914, uint32_t (*)(const void *))(request);
    return suppress_release_indicator() ? 0 : selected;
}

__attribute__((section(".slow"),noinline))
uint32_t m8_cache_reuse_guard(const void *request)
{
    uint32_t reuse=((const uint8_t *)request)[0x14];
    if(!reuse)return reuse;
    /* Do not read the factory cache, inspect F/M or force a new
     * allocation for an ordinary request, including first CH and single
     * after CH. The metadata mutex is no place for a settings service.
     * Scope was checked at issue. Only an owned precycle can use this
     * guard until the original callbacks retire. */
    struct runtime *p=counter_runtime();
    if(!p || !__atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE) ||
       read32(UINT64_C(0xa03f493c4))!=1 ||
       read32(UINT64_C(0xa03f5206c))!=1 ||
       read32(UINT64_C(0xa03d9d218))!=1)return reuse;
    uintptr_t F=*(const uintptr_t *)request;
    if(!F || !*(const uintptr_t *)(F+0x9e0))return reuse;
    if((__atomic_load_n(&p->half,__ATOMIC_ACQUIRE) ||
              __atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE) ||
              __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE)))return 0;
    const volatile uint8_t *cache=(const volatile uint8_t *)UINT64_C(0xa0400e6d8);
    for(unsigned i=0;i<88;i++)if(cache[i])return reuse;
    /* Empty cache cannot supply a native plane. Use the original fresh
     * F/M service and its real result. No descriptor/ready/completion writes. */
    if(p)m82_event(p,11);
    return 0;
}

#endif

void m8_plan_notification(uint32_t slot, uint32_t *plan, uintptr_t provider,
                           const void *directory)
{
    struct runtime *p = counter_runtime();
    if (p) for (unsigned i = 0; i < SLOTS; i++) {
        struct pending_plan *entry = &p->pending[i];
        if (__atomic_load_n(&entry->phase, __ATOMIC_ACQUIRE) == 2 &&
            entry->plan == (uintptr_t)plan) {
            return;
        }
    }
    M8_DIRECT(0x408699c8, void (*)(uint32_t, void *, uintptr_t, const void *))
        (slot, plan, provider, directory);
}


/* Optional observers read the bounded native anchor/log through a separate,
 * version-bound read-only interface. Capture never calls an SDK/WLM service. */
