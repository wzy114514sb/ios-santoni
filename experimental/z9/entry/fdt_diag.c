#include "fdt_diag.h"

/* A bounded reader for diagnostic metadata, not an FDT validator or mapper. */
#define FDT_MAGIC 0xd00dfeedu
#define FDT_BEGIN_NODE 1u
#define FDT_END_NODE 2u
#define FDT_PROP 3u
#define FDT_NOP 4u
#define FDT_END 9u
#define MAX_DEPTH 32u

struct node {
    unsigned kind, ac, sc, parent_ac, parent_sc;
    unsigned compatible, status, seen;
    const unsigned char *reg;
    uint32_t reglen;
    struct z9_fb fb;
};
enum { ROOT = 1, CHOSEN = 2, MEMORY = 3, FB_CHILD = 4, OTHER = 5 };

static uint32_t be32(const unsigned char *p)
{ return (uint32_t)p[0]<<24 | (uint32_t)p[1]<<16 | (uint32_t)p[2]<<8 | p[3]; }
static int range(size_t off, size_t n, size_t lim)
{ return off <= lim && n <= lim - off; }
static int equal(const unsigned char *s, size_t n, const char *v)
{
    size_t i = 0;
    while (i < n && v[i] && s[i] == (unsigned char)v[i]) ++i;
    return i == n && v[i] == 0;
}
static int string_len(const unsigned char *s, size_t n, size_t *len)
{
    size_t i;
    for (i = 0; i < n; ++i) if (!s[i]) { *len = i; return 1; }
    return 0;
}
static int compatible(const unsigned char *s, size_t n, const char *v)
{
    size_t l; int matched = 0;
    while (n) {
        if (!string_len(s, n, &l)) return -1;
        if (equal(s, l, v)) matched = 1;
        s += l + 1; n -= l + 1;
    }
    return matched;
}
static int number(const unsigned char *p, unsigned cells, uint64_t *v)
{
    if (cells == 1) *v = be32(p);
    else if (cells == 2) *v = (uint64_t)be32(p) << 32 | be32(p + 4);
    else return 0;
    return 1;
}
static int region(struct node *n, uint64_t *base, uint64_t *size, uint32_t *count)
{
    unsigned tuple = (n->parent_ac + n->parent_sc) * 4;
    if ((n->parent_ac != 1 && n->parent_ac != 2) ||
        (n->parent_sc != 1 && n->parent_sc != 2) ||
        !tuple || !n->reglen || n->reglen % tuple) return 0;
    if (!number(n->reg, n->parent_ac, base) ||
        !number(n->reg + n->parent_ac * 4, n->parent_sc, size) ||
        *size > UINT64_MAX - *base) return 0;
    *count = n->reglen / tuple;
    return 1;
}

int z9_fdt_parse(const void *blob, size_t cap, struct z9_fdt_info *out)
{
    const unsigned char *b = (const unsigned char *)blob, *st, *strings;
    struct node stack[MAX_DEPTH], *n;
    size_t total, os, oz, ss, sz, p = 0, l, i;
    uint32_t depth = 0, tok, len, nameoff, count, version;
    int found_end = 0, root_seen = 0;
    if (!b || !out || cap < 40 || be32(b) != FDT_MAGIC) return Z9_FDT_HEADER;
    total = be32(b+4); os = be32(b+8); oz = be32(b+12);
    version = be32(b+20); sz = be32(b+32); ss = be32(b+36);
    if (version < 17 || be32(b+24) > 17 || total < 40) return Z9_FDT_HEADER;
    if (total > cap || os < 40 || oz < 40 || (os & 3) ||
        !range(os, ss, total) || !range(oz, sz, total)) return Z9_FDT_BOUNDS;
    if ((os < oz && ss > oz-os) || (oz <= os && sz > os-oz)) return Z9_FDT_BOUNDS;
    st = b+os; strings = b+oz;
    { unsigned char *d = (unsigned char *)out; for (i=0;i<sizeof(*out);i++) d[i]=0; }
    out->total_size = (uint32_t)total;
    while (range(p, 4, ss)) {
        tok = be32(st+p); p += 4;
        if (tok == FDT_NOP) continue;
        if (tok == FDT_BEGIN_NODE) {
            if (depth >= MAX_DEPTH || !string_len(st+p, ss-p, &l)) return Z9_FDT_STRUCTURE;
            if (l > SIZE_MAX - 4 || !range(p, (l+4)&~(size_t)3, ss)) return Z9_FDT_BOUNDS;
            n = &stack[depth];
            { unsigned char *d=(unsigned char *)n; for(i=0;i<sizeof(*n);i++) d[i]=0; }
            if (!depth) {
                if (l || root_seen) return Z9_FDT_STRUCTURE;
                root_seen = 1;
                n->kind=ROOT; n->ac=2; n->sc=1;
            } else {
                struct node *parent=&stack[depth-1];
                n->parent_ac=parent->ac; n->parent_sc=parent->sc;
                /* These properties describe this node's children; unlike
                 * address translation, their values are not inherited. */
                n->ac=2; n->sc=1;
                if (parent->kind == ROOT && equal(st+p,l,"chosen")) n->kind=CHOSEN;
                else if (parent->kind == ROOT && (equal(st+p,l,"memory") ||
                    (l>7 && equal(st+p,7,"memory@")))) n->kind=MEMORY;
                else if (parent->kind == CHOSEN) n->kind=FB_CHILD;
                else n->kind=OTHER;
            }
            depth++; p += (l+4)&~(size_t)3;
        } else if (tok == FDT_PROP) {
            const unsigned char *value, *name; size_t namelen, aligned;
            if (!depth || !range(p,8,ss)) return Z9_FDT_STRUCTURE;
            len=be32(st+p); nameoff=be32(st+p+4); p+=8;
            aligned = ((size_t)len+3)&~(size_t)3;
            if (aligned < len || !range(p,aligned,ss) || nameoff >= sz ||
                !string_len(strings+nameoff,sz-nameoff,&namelen)) return Z9_FDT_BOUNDS;
            n=&stack[depth-1]; value=st+p; name=strings+nameoff; p+=aligned;
            if (equal(name,namelen,"#address-cells") || equal(name,namelen,"#size-cells")) {
                if (len != 4) return Z9_FDT_VALUE;
                if (equal(name,namelen,"#address-cells")) n->ac=be32(value); else n->sc=be32(value);
            } else if (n->kind == FB_CHILD && equal(name,namelen,"compatible")) {
                int c=compatible(value,len,"simple-framebuffer");
                if (c<0) return Z9_FDT_VALUE;
                n->compatible=(unsigned)c;
            } else if ((n->kind == FB_CHILD || n->kind == MEMORY) && equal(name,namelen,"reg")) {
                if (n->reg) return Z9_FDT_VALUE;
                n->reg=value; n->reglen=len;
            } else if (n->kind == FB_CHILD && equal(name,namelen,"status")) {
                if (!string_len(value,len,&l) || l+1 != len) return Z9_FDT_VALUE;
                n->status = equal(value,l,"okay") || equal(value,l,"ok") ? Z9_STATUS_OK :
                    equal(value,l,"disabled") ? Z9_STATUS_DISABLED : Z9_STATUS_OTHER;
            } else if (n->kind == FB_CHILD && (equal(name,namelen,"width") || equal(name,namelen,"height") || equal(name,namelen,"stride"))) {
                if (len != 4) return Z9_FDT_VALUE;
                if (equal(name,namelen,"width")) { n->fb.width=be32(value); n->fb.fields|=Z9_FB_WIDTH; }
                else if (equal(name,namelen,"height")) { n->fb.height=be32(value); n->fb.fields|=Z9_FB_HEIGHT; }
                else { n->fb.stride=be32(value); n->fb.fields|=Z9_FB_STRIDE; }
            } else if (n->kind == FB_CHILD && equal(name,namelen,"format")) {
                if (!string_len(value,len,&l) || l+1 != len || l>=sizeof(n->fb.format)) return Z9_FDT_VALUE;
                for (i=0;i<=l;i++) n->fb.format[i]=(char)value[i];
                n->fb.fields|=Z9_FB_FORMAT;
            }
        } else if (tok == FDT_END_NODE) {
            if (!depth) return Z9_FDT_STRUCTURE;
            n=&stack[--depth];
            if (n->kind==MEMORY && !out->memory_found) {
                out->memory_found=1;
                if (n->reg) {
                    if (!region(n,&out->memory.base,&out->memory.size,&count)) return Z9_FDT_VALUE;
                    out->memory.count=count; out->memory.present=1;
                }
            }
            if (n->kind==FB_CHILD && n->compatible && !out->fb_found) {
                out->fb_found=1; out->fb=n->fb; out->fb.status=n->status;
                if (n->reg) {
                    if (!region(n,&out->fb.base,&out->fb.size,&count) || count != 1) return Z9_FDT_VALUE;
                    out->fb.fields|=Z9_FB_REG;
                }
            }
        } else if (tok == FDT_END) {
            if (depth || !root_seen) return Z9_FDT_STRUCTURE;
            found_end=1; break;
        } else return Z9_FDT_STRUCTURE;
    }
    return found_end ? Z9_FDT_OK : Z9_FDT_STRUCTURE;
}

uint32_t z9_fb_check(const struct z9_fb *fb)
{
    unsigned bpp = 0; uint32_t issues = 0; uint64_t row, bytes;
    size_t len = 0;
    if (!fb) return Z9_FB_MISSING;
    if ((fb->fields & 31) != 31) issues |= Z9_FB_MISSING;
    if (fb->status != Z9_STATUS_ABSENT && fb->status != Z9_STATUS_OK) issues |= Z9_FB_STATUS;
    while (len < sizeof(fb->format) && fb->format[len]) len++;
    if (len < sizeof(fb->format)) {
        const unsigned char *f = (const unsigned char *)fb->format;
        if (equal(f,len,"r5g6b5")) bpp = 2;
        else if (equal(f,len,"r8g8b8")) bpp = 3;
        else if (equal(f,len,"a8r8g8b8") || equal(f,len,"x8r8g8b8") ||
                 equal(f,len,"a8b8g8r8") || equal(f,len,"x8b8g8r8")) bpp = 4;
    }
    if (!bpp) issues |= Z9_FB_PIXEL_FORMAT;
    row = (uint64_t)fb->width * bpp;
    bytes = (uint64_t)fb->stride * fb->height;
    if (!fb->width || !fb->height || !fb->stride || row > fb->stride) issues |= Z9_FB_GEOMETRY;
    if (!fb->size || bytes > fb->size || fb->size > UINT64_MAX - fb->base) issues |= Z9_FB_RANGE;
    return issues;
}
