/* Native photo count and hardware request identity are separate domains.
 * Cancelled PRE may reuse a logical unpublished photo count, but must never
 * rewind the request serial carried to the native low-byte request fields. */
static uint32_t counter_native_read(void)
{return M8_DIRECT(0x40ec7ca0,uint32_t (*)(uint32_t))(0x4505);}
static uint32_t counter_native_write(uint32_t n)
{return M8_DIRECT(0x40ec7cd8,uint32_t (*)(uint32_t,uint32_t))(0x4505,n);}
static struct runtime *counter_runtime(void)
{
    if(__atomic_load_n(&ANCHOR->initialization,__ATOMIC_ACQUIRE)!=2 || ANCHOR->magic!=0x4d384a31)return 0;
    return (struct runtime *)ANCHOR->allocation;
}
static void counter_begin(struct runtime *p)
{
    uint32_t native=counter_native_read();
    if(p->counter_request_shadow<native)
        p->counter_request_shadow=native;
    p->counter_shadow=native;
    __atomic_store_n(&p->counter_active,1,__ATOMIC_RELEASE);
}
static int counter_lock(struct runtime *p)
{
    for(unsigned n=0;n<1000;n++) {
        uint32_t empty=0;
        if(__atomic_compare_exchange_n(&p->counter_busy,&empty,1,0,__ATOMIC_ACQ_REL,__ATOMIC_ACQUIRE))return 1;
        if(m8_native_wait_tick(1))break;
    }
    p->faults++;return 0;
}
static uint32_t counter_publish_locked(struct runtime *p,uint32_t value)
{
    uint32_t native=counter_native_read();
    if(value<=native)return 1;
    uint32_t rc=counter_native_write(value);
    if(rc)receipt(p,0,22);else p->faults++;
    return rc;
}
uint32_t m8_counter_read(uint32_t property)
{
    uint32_t native=M8_DIRECT(0x40ec7ca0,uint32_t (*)(uint32_t))(property);
    struct runtime *p=counter_runtime();
    if(property==0x4505 && p && __atomic_load_n(&p->counter_active,__ATOMIC_ACQUIRE)) {
        uint32_t shadow=__atomic_load_n(&p->counter_shadow,__ATOMIC_ACQUIRE);
        if(shadow>native)return shadow;
    }
    return native;
}
uint32_t m8_counter_request_read(uint32_t property)
{
    uint32_t native=m8_counter_read(property);
    struct runtime *p=counter_runtime();
    if(property==0x4505 && p && __atomic_load_n(&p->counter_active,__ATOMIC_ACQUIRE)) {
        uint32_t serial=__atomic_load_n(&p->counter_request_shadow,__ATOMIC_ACQUIRE);
        if(serial>native)return serial;
    }
    return native;
}
uint32_t m8_counter_write(uint32_t property,uint32_t value)
{
    struct runtime *p=counter_runtime();
    /* The private serial is valid only during an owned PRE/replay.
     * Next counter_begin still takes max(previous serial,native).
     * Native requests outside ownership see the real native serial. */
    if(property!=0x4505 || !p || !__atomic_load_n(&p->counter_active,__ATOMIC_ACQUIRE))
        return M8_DIRECT(0x40ec7cd8,uint32_t (*)(uint32_t,uint32_t))(property,value);
    if(!counter_lock(p))return 0;
    uint32_t before=__atomic_load_n(&p->counter_shadow,__ATOMIC_ACQUIRE);
    if(value>before) {
        __atomic_fetch_add(&p->counter_request_shadow,value-before,__ATOMIC_ACQ_REL);
        __atomic_store_n(&p->counter_shadow,value,__ATOMIC_RELEASE);
    }
    uint32_t rc=1;
    /* Owned PRE publishes only when its actual quota-admitted writer accepts
     * the live M. Acquisitions after d2 is full must stay unpublished. */
    /* A physical hold, or its committed native end in the same
     * numbered stream. A rolling acquisition is never eligible. */
    if((!p->precycle && p->full) ||
       (p->trigger_us && m82_post_key(p)==p->trigger_us &&
        (__atomic_load_n(&p->full,__ATOMIC_ACQUIRE) ||
         __atomic_load_n(&M82_DRAIN(p),__ATOMIC_ACQUIRE)==p->generation)))rc=counter_publish_locked(p,value);
    else receipt(p,0,21);
    __atomic_store_n(&p->counter_busy,0,__ATOMIC_RELEASE);
    return rc;
}
static int counter_commit(struct runtime *p,uintptr_t metadata)
{
    if(!__atomic_load_n(&p->counter_active,__ATOMIC_ACQUIRE))return 1;
    if(!metadata || !counter_lock(p))return 0;
    uint32_t rc=counter_publish_locked(p,read32(metadata+0x250c));
    __atomic_store_n(&p->counter_busy,0,__ATOMIC_RELEASE);
    return !!rc;
}
