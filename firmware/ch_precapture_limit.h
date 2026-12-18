/* An exact-trigger registration is POST and cannot displace a PRE slot.
 * A separate per-real-full quota admits each R once, before DCF allocation.
 * Keep the latest CH20 registrations within each PRE interval;
 * d2 bounds only post-trigger registered requests. Existing native callbacks retire every descriptor.
 */
static struct m8_release_budget *limit_find(struct runtime *p,uint64_t trigger)
{
    if(!trigger)return 0;
    for(unsigned n=0;n<SLOTS;n++)
        if(__atomic_load_n(&p->release_budget[n].trigger,__ATOMIC_ACQUIRE)==trigger)
            return &p->release_budget[n];
    return 0;
}
/* CH20 PRE admits unlimited d2 only, both at scope and at prepare.
 * No private finite quota is created. Keep all cut and descriptor ownership. */
static void limit_begin(struct runtime *p,uint64_t trigger)
{
    if(__atomic_load_n(&p->release_config,__ATOMIC_ACQUIRE)!=UINT32_MAX){p->faults++;return;}
    for(unsigned n=0;n<SLOTS;n++) {
        struct m8_release_budget *g=&p->release_budget[n];
        uint64_t old=__atomic_load_n(&g->trigger,__ATOMIC_ACQUIRE);int live=0;
        for(unsigned k=0;old && k<SLOTS;k++) {
            const struct pending_plan *e=&p->pending[k];
            uint32_t phase=__atomic_load_n(&e->phase,__ATOMIC_ACQUIRE);
            if(phase && (phase==1 ||
               __atomic_load_n(&p->series_frame[k].trigger,__ATOMIC_ACQUIRE)==old ||
               (!e->disposition && m81_cut_matches(&p->cuts[n],e)))){live=1;break;}
        }
        if(live)continue;
        __atomic_store_n(&p->cuts[n].trigger,0,__ATOMIC_RELEASE);
        __atomic_store_n(&p->selected[n],0,__ATOMIC_RELEASE);
        /* Every budget is zero-initialized before publication. No
         * writer sets a finite limit. Admission still rejects one. */
        __atomic_store_n(&g->trigger,trigger,__ATOMIC_RELEASE);
        p->cuts[n].generation=p->generation;p->cuts[n].closed_us=0;p->cuts[n].window_us=(uint32_t)p->window_us;
        __atomic_store_n(&p->cuts[n].trigger,trigger,__ATOMIC_RELEASE);return;
    }
    p->faults++;
}
/* A cut is sealed before its first PRE disposition changes. No ordering
 * dependency on writer arrivals. A phase-1 owner can still publish an
 * earlier registration, so defer the decision rather than reading its fields.
 * Bit 32 distinguishes a sealed empty selection from an unsealed one. */
static int m81_selection(struct runtime *p,unsigned n,unsigned slot)
{
    const struct m81_registration_cut *c=&p->cuts[n];
    uint64_t key=__atomic_load_n(&c->trigger,__ATOMIC_ACQUIRE);
    uint64_t mask=__atomic_load_n(&p->selected[n],__ATOMIC_ACQUIRE);
    const uint64_t busy=UINT64_C(1)<<63;
    if(!mask && __atomic_compare_exchange_n(&p->selected[n],&mask,busy,0,
                                            __ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)) {
        uint32_t candidates=0,prior=0,count=0;
        for(unsigned j=0;j<SLOTS;j++) {
            uint64_t t=__atomic_load_n(&p->cuts[j].trigger,__ATOMIC_ACQUIRE);
            if(t && t<key)prior|=UINT32_C(1)<<j;
        }
        for(unsigned i=0;i<SLOTS;i++) {
            const struct pending_plan *x=&p->pending[i];
            unsigned phase=__atomic_load_n(&x->phase,__ATOMIC_ACQUIRE);
            if(phase==1) {
                __atomic_store_n(&p->selected[n],0,__ATOMIC_RELEASE);
                return -1;
            }
            if(phase!=2 || __atomic_load_n(&x->disposition,__ATOMIC_ACQUIRE) ||
               !m82_before(x->requested_us,key) || !m81_cut_matches(c,x))continue;
            /* Prior cuts retain ownership even across rapid re-press. */
            uint32_t old=prior;
            while(old) {
                unsigned j=(unsigned)__builtin_ctz(old);
                if(m81_cut_matches(&p->cuts[j],x))break;
                old&=old-1;
            }
            if(!old){candidates|=UINT32_C(1)<<i;count++;}
        }
        uint32_t target=c->window_us/50000u;
        mask=UINT64_C(1)<<32;
        /* Seal once. Under capacity every eligible slot is selected.
         * Ascending bit iteration preserves the old tie order on overflow. */
        if(count<=target)mask|=candidates;
        else while(target--) {
            unsigned best=SLOTS;
            for(uint32_t scan=candidates;scan;scan&=scan-1u) {
                unsigned i=(unsigned)__builtin_ctz(scan);
                const struct pending_plan *x=&p->pending[i];
                if(best==SLOTS || x->requested_us>p->pending[best].requested_us ||
                   (x->requested_us==p->pending[best].requested_us &&
                    x->sequence>p->pending[best].sequence))best=i;
            }
            mask|=UINT64_C(1)<<best;
            candidates&=~(UINT32_C(1)<<best);
        }
        __atomic_store_n(&p->selected[n],mask,__ATOMIC_RELEASE);
    }
    if(mask==busy)return -1;
    return (mask>>slot)&1;
}

/* Negative means pending. Neither writer nor input task can commit yet. */
static int limit_reject_cache(struct runtime *p,struct pending_plan *e,uint64_t trigger)
{
    if(!p->precycle || !m82_before(e->requested_us,trigger) || e->disposition)return 0;
    struct m8_release_budget *g=limit_find(p,trigger);
    if(!g)return 1;
    unsigned n=(unsigned)(g-p->release_budget);
    if(__atomic_load_n(&p->cuts[n].trigger,__ATOMIC_ACQUIRE)!=trigger)return -1;
    int keep=m81_selection(p,n,(unsigned)(e-p->pending));
    return keep<0?-1:!keep;
}
int m8_limit_admit(struct runtime *p,struct pending_plan *e)
{
    uint64_t trigger=__atomic_load_n(&p->series_frame[e-p->pending].trigger,__ATOMIC_ACQUIRE);
    struct m8_release_budget *g=limit_find(p,trigger);
    return g ? !g->limit : !p->precycle;
}

static int native_TypeA_active(void)
{
    if(read32(UINT64_C(0xa03d9d638))!=1 || read32(UINT64_C(0xa03d9d634))>2)return 0;
    const struct anchor *a=(const struct anchor *)(uintptr_t)UINT64_C(0xa04e3dfe0);
    if(__atomic_load_n(&a->initialization,__ATOMIC_ACQUIRE)==2 &&
       a->magic==UINT32_C(0x4d323333) && a->bytes==10240) {
        uintptr_t audio=__atomic_load_n(&a->allocation,__ATOMIC_ACQUIRE);
        /* Integrated adapter's selected offset is independently compiled
         * from its frozen source; this is a read, never an audio-state write. */
        if(audio && read32(audio+1476))return 0;
    }
    return 1;
}


/* Leave both native d2 callers intact. There is no finite
 * PRE override to apply or restore. A pending setting change must not
 * become an unlimited capture via a temporary private view. */
static uint32_t native_user_d2(void)
{
    return M8_DIRECT(0x41016980,uint32_t (*)(uint32_t,const char *,uint32_t))(
        0x06001422,(const char *)(uintptr_t)UINT64_C(0xa029e270c),0x165f);
}
static int native_budget_prepare(struct runtime *p)
{
    if(native_user_d2()!=UINT32_MAX ||
       read32(UINT64_C(0xa03d7330c))!=UINT32_MAX ||
       read32(UINT64_C(0xa03d73310))!=UINT32_MAX ||
       read32(UINT64_C(0xa03f52284))!=UINT32_MAX)return 0;
    __atomic_store_n(&p->release_config,UINT32_MAX,__ATOMIC_RELEASE);
    return 1;
}
static int native_budget_restore(struct runtime *p)
{
    (void)p;
    uint32_t configured=native_user_d2();
    uint32_t applied=read32(UINT64_C(0xa03d73310));
    /* In native CH mode1, a finite user limit must no longer have an old
     * unlimited derived value. Native smaller constrained values are valid.
     * Other release modes retain their own original derived-limit policy. */
    int restored=read32(UINT64_C(0xa03d7330c))==configured &&
           applied==read32(UINT64_C(0xa03f52284)) &&
           (read32(UINT64_C(0xa03d72b00))!=1 || configured==UINT32_MAX ||
            (applied>=1 && applied<=configured));
    return restored;
}
