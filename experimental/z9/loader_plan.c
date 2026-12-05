#include "loader_plan.h"

#define HEADER 0x2a8u
#define PAGE 4096u

static uint32_t le32(const unsigned char *p)
{ return (uint32_t)p[0] | (uint32_t)p[1]<<8 | (uint32_t)p[2]<<16 | (uint32_t)p[3]<<24; }
static uint64_t le64(const unsigned char *p)
{ return (uint64_t)le32(p) | (uint64_t)le32(p+4)<<32; }
static int sum(uint64_t a, uint64_t b, uint64_t *out)
{ if (b > UINT64_MAX-a) return 0; *out=a+b; return 1; }
static int valid(struct z9_range r, uint64_t *end)
{ return r.size && sum(r.base,r.size,end); }
static int intersects(uint64_t a,uint64_t ae,uint64_t b,uint64_t be)
{ return a < be && b < ae; }
static int within(uint64_t a,uint64_t n,uint64_t lo,uint64_t hi)
{ uint64_t e; return sum(a,n,&e) && a>=lo && e<=hi; }

int z9_plan_payload(const void *payload, size_t len, struct z9_range allow,
                    const struct z9_range *exclude, size_t n_exclude,
                    struct z9_range payload_physical, struct z9_plan *out)
{
    const unsigned char *p=payload; struct z9_plan t;
    uint64_t allow_end, payload_end, mem_end, adt_end, table_end, a, e;
    uint64_t virt, entry, kernel_end, adt_off, adt_size, phys, mem;
    uint32_t count; unsigned i,j; int entry_seen=0;
    static const unsigned char magic[8]={'S','W','E','E','T','X','N','U'};
    if (!p || !out || len<HEADER || n_exclude>Z9_MAX_EXCLUDES || (n_exclude && !exclude)) return -1;
    { unsigned char *d=(unsigned char *)&t; for(i=0;i<sizeof(t);i++) d[i]=0; }
    for(i=0;i<8;i++) if(p[i]!=magic[i]) return -1;
    count=le32(p+12); if(le32(p+8)!=1 || !count || count>Z9_MAX_SEGMENTS) return -1;
    table_end=HEADER+(uint64_t)count*32;
    if(table_end>len) return -1;
    virt=le64(p+0x10); entry=le64(p+0x18); adt_off=le64(p+0x20);
    adt_size=le64(p+0x28); kernel_end=le64(p+0x30);
    phys=le64(p+0x38); mem=le64(p+0x40);
    if(!valid(allow,&allow_end) || !valid(payload_physical,&payload_end) || payload_physical.size<len ||
       !valid((struct z9_range){phys,mem},&mem_end) || phys<allow.base || mem_end>allow_end) return -2;
    if(intersects(phys,mem_end,payload_physical.base,payload_end)) return -3;
    for(i=0;i<n_exclude;i++) {
        if(!valid(exclude[i],&e)) return -2;
        if(intersects(phys,mem_end,exclude[i].base,e)) return -3;
    }
    if(!adt_size || adt_size>UINT32_MAX || adt_off<table_end ||
       !within(adt_off,adt_size,0,len) || kernel_end<virt || (kernel_end&(PAGE-1))) return -1;
    if(!sum(phys,kernel_end-virt,&t.adt_pa) || !sum(t.adt_pa,adt_size,&adt_end) ||
       !sum(adt_end,PAGE-1,&a)) return -1;
    t.bootargs_pa=a & ~(uint64_t)(PAGE-1);
    if(!sum(t.bootargs_pa,PAGE,&t.top) || t.top>mem_end) return -2;
    t.virt_base=virt; t.phys_base=phys; t.mem_size=mem;
    t.adt_offset=adt_off; t.adt_size=adt_size; t.count=count;
    for(i=0;i<Z9_CMDLINE_SIZE;i++) t.cmdline[i]=(char)p[0x48+i];
    if(t.cmdline[Z9_CMDLINE_SIZE-1]) return -1;
    for(i=0;i<count;i++) {
        const unsigned char *s=p+HEADER+i*32;
        uint64_t va=le64(s), vs=le64(s+8), off=le64(s+16), fs=le64(s+24), ve, de, se;
        if(!vs || fs>vs || va<virt || !sum(va,vs,&ve) || ve>kernel_end ||
           off<table_end || !sum(off,fs,&se) || se>len ||
           !sum(phys,va-virt,&a) || !sum(a,vs,&de) || de>mem_end) return -1;
        if(intersects(off,se,adt_off,adt_off+adt_size)) return -3;
        for(j=0;j<i;j++) {
            uint64_t other_end=t.segment[j].destination+t.segment[j].size;
            uint64_t other_src_end=t.segment[j].source_offset+t.segment[j].file_size;
            if(intersects(a,de,t.segment[j].destination,other_end) ||
               intersects(off,se,t.segment[j].source_offset,other_src_end)) return -3;
        }
        t.segment[i]=(struct z9_segment){a,vs,off,fs};
        if(entry>=va && entry<ve) entry_seen=1;
    }
    if(!entry_seen || !sum(phys,entry-virt,&t.entry_pa)) return -1;
    /* Avoid compiler-generated libc memcpy in freestanding builds. */
    { volatile unsigned char *d=(volatile unsigned char *)out;
      const unsigned char *s=(const unsigned char *)&t;
      for(i=0;i<sizeof(t);i++) d[i]=s[i]; }
    return 0;
}

int z9_copy_segments(const void *payload, size_t len, const struct z9_plan *p,
                     void *mapped_ram, struct z9_range mapping)
{
    const unsigned char *src=payload; volatile unsigned char *dst=mapped_ram;
    uint64_t map_end, i, j;
    if(!src || !p || !dst || !valid(mapping,&map_end) || p->count>Z9_MAX_SEGMENTS || !p->count) return -1;
    /* Check all ranges before any writes. Source/destination actual virtual
       mappings must not alias; no portable freestanding check can prove that. */
    for(i=0;i<p->count;i++) if(!within(p->segment[i].source_offset,p->segment[i].file_size,0,len) ||
       p->segment[i].file_size>p->segment[i].size ||
       !within(p->segment[i].destination,p->segment[i].size,mapping.base,map_end)) return -1;
    if(!within(p->adt_offset,p->adt_size,0,len) || !within(p->adt_pa,p->adt_size,mapping.base,map_end)) return -1;
    for(i=0;i<p->count;i++) {
        uint64_t d=p->segment[i].destination-mapping.base;
        for(j=0;j<p->segment[i].file_size;j++) dst[d+j]=src[p->segment[i].source_offset+j];
        for(;j<p->segment[i].size;j++) dst[d+j]=0;
    }
    for(j=0;j<p->adt_size;j++) dst[p->adt_pa-mapping.base+j]=src[p->adt_offset+j];
    return 0;
}
