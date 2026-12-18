/* Publish this writer's changed RAW identity bytes.
 * Original 4118B65C returns the CPU alias. The native scatter still carries
 * the device address. 40D2FA18(addr,W1=bytes) calls 40D2FA34 with threshold
 * 0x88000: native classification, DC CIVAC per 64-byte line, then DSB SY.
 * Do not call it with a device alias, or with an unowned neighbouring line.
 * The serialized writer must own the whole header allocation until return.
 * Allocation containment is checked here; cross-thread exclusion remains
 * the original writer/descriptor lifetime contract, not a new lock claim. */
struct m8_publish_range {uintptr_t begin;uint32_t bytes;};

static int m8_publish_range_valid(uintptr_t base,uint32_t capacity,
                                 struct m8_publish_range range)
{
    uintptr_t end=base+capacity,last=range.begin+range.bytes;
    if(!base || !capacity || end<base || !range.begin || !range.bytes ||
       last<range.begin || range.begin<base || last>end ||
       last>UINTPTR_MAX-63)return 0;
    uintptr_t line_begin=range.begin&~(uintptr_t)63;
    uintptr_t line_end=(last+63)&~(uintptr_t)63;
    return line_begin>=base && line_end<=end;
}

uint32_t m8_publish_raw_identity(uint32_t *packet,const uint8_t *info,
                                const uint8_t *modified_series)
{
    /* JPEG and an unmodified serialized 0056 have no publication here. */
    if(!info)return !modified_series;
    if(!packet)return 0;
    uintptr_t desc=*(const uintptr_t*)((const uint8_t*)packet+0x18);
    if(!desc || (desc&7))return 0;
    uintptr_t native_base=*(const uintptr_t*)desc;
    uint32_t capacity=read32(desc+8);
    if(!native_base || !capacity || capacity>0x200000 ||
       native_base>UINTPTR_MAX-capacity)return 0;
    uintptr_t base=CALL(0x4118b65c,uintptr_t (*)(uintptr_t))(native_base);
    uintptr_t device=M8_DIRECT(0x4118b6c4,uintptr_t (*)(uintptr_t))(base);
    if(!base || base>UINTPTR_MAX-capacity ||
       !device || device>UINTPTR_MAX-capacity ||
       (native_base!=base && native_base!=device) ||
       CALL(0x4118b65c,uintptr_t (*)(uintptr_t))(device)!=base ||
       CALL(0x4118b65c,uintptr_t (*)(uintptr_t))(native_base+capacity-1)!=base+capacity-1 ||
       M8_DIRECT(0x4118b6c4,uintptr_t (*)(uintptr_t))(base+capacity-1)!=device+capacity-1)return 0;
    if((uintptr_t)info>UINTPTR_MAX-4 ||
       (modified_series && (uintptr_t)modified_series>UINTPTR_MAX-4))return 0;
    struct m8_publish_range ranges[2]={{(uintptr_t)info+4,6},{0,0}};
    unsigned count=1;
    if(modified_series)ranges[count++]=(struct m8_publish_range){(uintptr_t)modified_series+4,8};
    /* Validate all ranges before the first cache operation. Native routine
     * rounds exactly to the 64-byte lines checked above. No whole-cache op. */
    for(unsigned i=0;i<count;i++)
        if(!m8_publish_range_valid(base,capacity,ranges[i]))return 0;
    for(unsigned i=0;i<count;i++)
        if(M8_DIRECT(0x40d2fa18,uint32_t (*)(uintptr_t,uint32_t))
           (ranges[i].begin,ranges[i].bytes))return 0;
    return 1;
}
