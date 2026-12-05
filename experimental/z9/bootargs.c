#include "bootargs.h"
struct video_v2 { uint64_t base, display, row_bytes, width, height, depth; };
struct bootargs_v2 {
    uint16_t revision, version;
    uint64_t virt_base, phys_base, mem_size, top;
    struct video_v2 video;
    uint32_t machine_type;
    uint64_t dtree_va;
    uint32_t dtree_len;
    char cmdline[Z9_CMDLINE_SIZE];
    uint64_t flags, mem_actual;
};
_Static_assert(__builtin_offsetof(struct bootargs_v2,video)==40,"video layout");
_Static_assert(__builtin_offsetof(struct bootargs_v2,cmdline)==108,"cmdline layout");
_Static_assert(sizeof(struct bootargs_v2)==736,"bootargs size");

int z9_make_bootargs(const struct z9_plan *p, const struct z9_video *v, void *out, size_t size)
{
    struct bootargs_v2 b; unsigned char *z=(unsigned char *)&b;
    volatile unsigned char *dst=out; uint64_t off; unsigned i;
    if(!p || !v || !out || size<sizeof(b) || p->adt_pa<p->phys_base || p->adt_size>UINT32_MAX ||
       p->adt_pa-p->phys_base>UINT64_MAX-p->virt_base || p->top<p->phys_base ||
       p->mem_size>UINT64_MAX-p->phys_base || p->top>p->phys_base+p->mem_size) return -1;
    /* All or none, so accidental omissions cannot produce an active display. */
    if(v->display) {
        if(!v->base || !v->row_bytes || !v->width || !v->height || !v->depth ||
           v->height>UINT64_MAX/v->row_bytes || v->base>UINT64_MAX-v->row_bytes*v->height) return -1;
    } else if(v->base || v->row_bytes || v->width || v->height || v->depth) return -1;
    for(i=0;i<sizeof(b);i++) z[i]=0;
    off=p->adt_pa-p->phys_base;
    b.revision=2; b.version=2; b.virt_base=p->virt_base; b.phys_base=p->phys_base;
    b.mem_size=p->mem_size; b.top=p->top; b.video.base=v->base; b.video.display=v->display;
    b.video.row_bytes=v->row_bytes; b.video.width=v->width; b.video.height=v->height; b.video.depth=v->depth;
    b.dtree_va=p->virt_base+off; b.dtree_len=(uint32_t)p->adt_size; b.mem_actual=p->mem_size;
    for(i=0;i<Z9_CMDLINE_SIZE;i++) b.cmdline[i]=p->cmdline[i];
    for(i=0;i<sizeof(b);i++) dst[i]=z[i];
    return 0;
}
