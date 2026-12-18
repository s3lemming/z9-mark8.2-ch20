/* Pure series contract, shared by the integrated writer and A64 consumer tests. */
struct m8_series_binding {
    uint32_t first,ordinal,original_reference,original_sequence,accepted;
};
struct m8_series_frame {uint64_t trigger;struct m8_series_binding card[3];};
struct m8_series_group {uint64_t trigger;uint32_t first,saved;};
static int m8_series_file(uint32_t id)
{
    uint32_t number=(id>>5)&16383,directory=(id>>19)&1023;
    return (id>>29)<=2 && ((id&31)==0 || (id&31)==2) &&
        number && number<=9999 && directory>=100 && directory<=999;
}
static int m8_series_plan(struct m8_series_binding *b,uint32_t file,
                          uint32_t reference,uint32_t sequence,uint32_t first,uint32_t saved)
{
    if(!m8_series_file(file) || !sequence || saved==UINT32_MAX)return 0;
    uint32_t type=reference&31,card=file&0x60000000;
    if(type!=0 && type!=2)return 0;
    uint32_t actual=(file&~31u)|type;
    /* Native queued capture may already have published this exact group.
     * Accept only its expected first, or the original unassigned sentinel;
     * reject references to any other file/card/release. */
    if(reference!=(card|type) && reference!=(saved?first:actual))return 0;
    if(saved && (!m8_series_file(first) || (first&0x60000000)!=card || (first&31)!=type))return 0;
    *b=(struct m8_series_binding){saved?first:actual,saved+1,reference,sequence,0};
    return 1;
}
static int m8_series_pair(const struct m8_series_binding *b,uint32_t first,uint32_t sequence)
{
    return (first==b->original_reference && sequence==b->original_sequence) ||
           (first==b->first && sequence==b->ordinal);
}
static void m8_series_store(uint8_t *p,uint32_t value)
{p[0]=(uint8_t)value;p[1]=(uint8_t)(value>>8);p[2]=(uint8_t)(value>>16);p[3]=(uint8_t)(value>>24);}
