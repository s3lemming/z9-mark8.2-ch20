/* A pending registration does not veto a held RAW. Only a newer set
 * large enough to evict it from the stock cut can do so. Never pin R or
 * advance the serialized writer from a UI query. */
static int m81_icon_ready(const struct runtime *p,uint32_t generation,uint64_t at,int live)
{
    uint64_t window=__atomic_load_n(&p->window_us,__ATOMIC_ACQUIRE);
    uint64_t start=__atomic_load_n(&p->icon.half_since_us,__ATOMIC_ACQUIRE);
    if((window!=300000 && window!=500000 && window!=1000000) ||
       !__atomic_load_n(&p->precycle,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p->replay_state,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p->queued_full,__ATOMIC_ACQUIRE))return 0;
    uint64_t best_time=0;
    uint32_t best_seq=0;
    unsigned best=SLOTS;
    for(unsigned i=0;i<SLOTS;i++) {
        const struct pending_plan *e=&p->pending[i];
        if(__atomic_load_n(&e->phase,__ATOMIC_ACQUIRE)!=2 ||
           __atomic_load_n(&e->generation,__ATOMIC_ACQUIRE)!=generation ||
           __atomic_load_n(&e->disposition,__ATOMIC_ACQUIRE))continue;
        uint64_t t=__atomic_load_n(&e->requested_us,__ATOMIC_ACQUIRE);
        uint32_t seq=__atomic_load_n(&e->sequence,__ATOMIC_ACQUIRE);
        if(!t || t<start || !m82_selected_time(t,at,window) ||
           __atomic_load_n(&e->writer_ready,__ATOMIC_ACQUIRE)!=1 ||
           __atomic_load_n(&e->source_valid,__ATOMIC_ACQUIRE)!=1)continue;
        uint32_t low=__atomic_load_n(&p->header_low[i],__ATOMIC_ACQUIRE);
        if(low) {
            uint64_t packet=((uint64_t)__atomic_load_n(&p->header_high[i],__ATOMIC_ACQUIRE)<<32)|low;
            if(window!=300000 ||
               __atomic_load_n(&p->icon.deferred_writer[i],__ATOMIC_ACQUIRE)!=packet)continue;
        }
        if(best==SLOTS || t>best_time || (t==best_time && seq>best_seq)) {
            best=i;best_time=t;best_seq=seq;
        }
    }
    if(best==SLOTS)return 0;
    unsigned newer=0;
    for(unsigned i=0;i<SLOTS;i++) {
        const struct pending_plan *x=&p->pending[i];
        if(i==best || __atomic_load_n(&x->phase,__ATOMIC_ACQUIRE)!=2 ||
           __atomic_load_n(&x->generation,__ATOMIC_ACQUIRE)!=generation ||
           __atomic_load_n(&x->disposition,__ATOMIC_ACQUIRE))continue;
        uint64_t t=__atomic_load_n(&x->requested_us,__ATOMIC_ACQUIRE);
        uint32_t seq=__atomic_load_n(&x->sequence,__ATOMIC_ACQUIRE);
        if(t<at && (t>best_time || (t==best_time &&
           (seq>best_seq || (seq==best_seq && i<best)))))newer++;
    }
    const struct pending_plan *e=&p->pending[best];
    /* Expiry may be crossed while scanning or preempted. Sample again
     * before the final owner/identity checks. A frozen test uses only at. */
    if(live && now_us()-best_time>window)return -1;
    if(newer>=window/50000u)return 0;
    return
           __atomic_load_n(&e->phase,__ATOMIC_ACQUIRE)==2 &&
           __atomic_load_n(&e->sequence,__ATOMIC_ACQUIRE)==best_seq &&
           __atomic_load_n(&e->requested_us,__ATOMIC_ACQUIRE)==best_time &&
           __atomic_load_n(&e->generation,__ATOMIC_ACQUIRE)==generation &&
           !__atomic_load_n(&e->disposition,__ATOMIC_ACQUIRE) &&
           __atomic_load_n(&p->icon.half_since_us,__ATOMIC_ACQUIRE)==start ? 1 : -1;
}

/* Original5.32 group4A/cache+279 owns base image, green dot and blinking.
 * Call the original getter first, retaining its normal query/cache side effects.
 * Extend only the two native UI consumers to ordinary supported CH. */
#define M8_PRE_WARNING_US UINT64_C(270000000)
#define M8_PRE_LIMIT_US UINT64_C(300000000)
static __attribute__((noinline)) uint32_t m82_icon_at(struct runtime *p,uint64_t at,int live){
    if(!p || !__atomic_load_n(&p->half,__ATOMIC_ACQUIRE))return 2;
    if(__atomic_load_n(&p->full,__ATOMIC_ACQUIRE))return 0;
    if(__atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE))return 1;
    if(!__atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE) ||
       !__atomic_load_n(&p->native_started,__ATOMIC_ACQUIRE))return 2;
    uint32_t generation=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE);
    uint64_t start=__atomic_load_n(&p->icon.half_since_us,__ATOMIC_ACQUIRE);
    if(generation!=p->icon.generation)return 2;
    /* A frame can be retired while this live GUI call is descheduled.
     * Retry a lost candidate once, retaining this contact's generation.
     * A genuinely empty scan and a frozen diagnostic never retry. */
    int retry=live;
recheck:
    if(at<start)return 2;
    uint64_t age=at-start;
    if(!__atomic_load_n(&p->half,__ATOMIC_ACQUIRE))return 2;
    if(__atomic_load_n(&p->full,__ATOMIC_ACQUIRE))return 0;
    if(generation!=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE))return 2;
    if(age>=M8_PRE_LIMIT_US)return 1;
    if(age>=M8_PRE_WARNING_US)return 4;
    int ready=m81_icon_ready(p,generation,at,live);
    if(__atomic_load_n(&p->full,__ATOMIC_ACQUIRE))return 0;
    if(ready<0 && retry) {
        retry=0;
        at=now_us();
        goto recheck;
    }
    if(ready!=1)return 2;
    if(!__atomic_load_n(&p->half,__ATOMIC_ACQUIRE) ||
       !__atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE) ||
       __atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE) ||
       generation!=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE))return 2;
    return __atomic_load_n(&p->icon.expired,__ATOMIC_ACQUIRE)?1:3;
}
#ifdef M82_FROZEN_ICON_TEST
uint32_t m8_stock_icon_state(struct runtime *p,uint64_t at){
    return m82_icon_at(p,at,0);
}
#endif
uint32_t m8_native_pre_icon_state(void){
    uint32_t original=M8_DIRECT(0x403e73ec,uint32_t(*)(void))();
    if(!CH_scope())return original;
    struct runtime *p=counter_runtime();
    if(p && ANCHOR->bytes!=sizeof *p)p=0;
    uint64_t at=now_us();
    uint32_t state=m82_icon_at(p,at,1);
    if(p){
        unsigned secondary=(uintptr_t)__builtin_return_address(0)!=UINT64_C(0x40421bc8);
        unsigned previous=(__atomic_load_n(&p->icon_query[0],__ATOMIC_RELAXED)&7);
        __atomic_store_n(&p->icon_query[secondary],(at<<3)|state,__ATOMIC_RELAXED);
        /* Only request another GUI pass when the primary getter loses
         * real green during a held half. Keep the actual answer, expiry
         * and existing timer intact. No polling from the writer. */
        if(!secondary && state==2 && previous==3 &&
           __atomic_load_n(&p->half,__ATOMIC_ACQUIRE)==1 &&
           !__atomic_load_n(&p->pending_half_release,__ATOMIC_ACQUIRE)) {
            M8_DIRECT(0x404075b4,void (*)(uint32_t,uint32_t))(0x10,1);
        }
        p->icon.state_reads++;p->icon.last_state=state;
    }
    return state;
}
/* Never interrupt a live descriptor, a real cut, or a normal
 * transient wait. Only observe the original dispatch words. */
static int m82_empty_wait(const struct runtime *p,uint64_t age)
{
    const uintptr_t db=UINT64_C(0xa03d9db10);
    if(age<1000000 || p->window_us!=1000000 || !p->precycle ||
       !(p->raw_epoch&1) || p->trigger_us || p->pending_half_release ||
       p->queued_full || p->replay_state || read32(db+0x24)!=0x8000 ||
       read32(db+0x20)!=4 || read32(db+0x2c)!=10100 ||
       read32(db+0x28)-800u>=10100u-800u ||
       read32(UINT64_C(0xa03da6bc4))!=2 || read32(UINT64_C(0xa03d99160)))return 0;
    for(unsigned k=0;k<SLOTS;k++)
        if(__atomic_load_n(&p->pending[k].phase,__ATOMIC_ACQUIRE))return 0;
    return read32(db+0x24)==0x8000;
}
void m8_pre_expire(struct runtime *p,uint64_t at){
    uint32_t generation=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE);
    if(!__atomic_load_n(&p->half,__ATOMIC_ACQUIRE) || __atomic_load_n(&p->full,__ATOMIC_ACQUIRE) ||
       !__atomic_load_n(&p->synthetic,__ATOMIC_ACQUIRE) || !__atomic_load_n(&p->native_started,__ATOMIC_ACQUIRE) ||
       p->icon.generation!=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE) ||
       at<p->icon.half_since_us)return;
    uint64_t age=at-p->icon.half_since_us;
    if(age<M8_PRE_LIMIT_US && !m82_empty_wait(p,age))return;
    if(!p->half || p->full || generation!=__atomic_load_n(&p->generation,__ATOMIC_ACQUIRE) ||
       (age<M8_PRE_LIMIT_US && p->trigger_us))return;
    uint32_t expected=0;
    if(!m81_decide(&p->icon.admission,M81_REVOKED))return;
    __atomic_store_n(&p->icon.expired,1,__ATOMIC_RELEASE);
    p->icon.expiry_count++;receipt(p,0,age<M8_PRE_LIMIT_US?46:21);
    for(unsigned k=0;k<SLOTS;k++){
        struct pending_plan *e=&p->pending[k];
        if(__atomic_load_n(&e->phase,__ATOMIC_ACQUIRE)==2 && e->generation==p->generation){
            uint32_t uncommitted=0;__atomic_compare_exchange_n(&e->disposition,&uncommitted,2,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE);
        }
    }
    expected=0;
    if(__atomic_compare_exchange_n(&p->pending_half_release,&expected,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE)){
        receipt(p,0,13);m8_original_GPIO_input(read32(UINT64_C(0xa03da6a5c)),0);
    }
}
static void m8_icon_tick(struct runtime *p){m8_pre_expire(p,now_us());}
