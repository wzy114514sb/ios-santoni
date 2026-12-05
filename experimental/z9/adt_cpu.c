#include "adt_cpu.h"
#define MAX_NODES 256
#define MAX_DEPTH 32
struct item { unsigned char *state; uint32_t reg; };
struct context { unsigned char *b; size_t size, off; struct item cpu[MAX_NODES]; unsigned count, nodes; };
static uint32_t le32(const unsigned char *p)
{ return (uint32_t)p[0]|(uint32_t)p[1]<<8|(uint32_t)p[2]<<16|(uint32_t)p[3]<<24; }
static int same(const unsigned char *p,const char *s)
{ unsigned i=0; while(i<32 && s[i] && p[i]==(unsigned char)s[i]) i++; return i<32 && !s[i] && !p[i]; }
static int walk(struct context *c,unsigned depth)
{
    uint32_t props,children,i; size_t next; unsigned char *state=0; uint32_t reg=0; unsigned typ=0, have_reg=0, bad_state=0;
    if(depth>=MAX_DEPTH || ++c->nodes>MAX_NODES || c->off>c->size || c->size-c->off<8) return -1;
    props=le32(c->b+c->off); children=le32(c->b+c->off+4); c->off+=8;
    if(props>256 || children>MAX_NODES) return -1;
    for(i=0;i<props;i++) {
        unsigned char *p; uint32_t raw,n;
        if(c->off>c->size || c->size-c->off<36) return -1;
        p=c->b+c->off; raw=le32(p+32); n=raw&0x7fffffff;
        c->off+=36;
        next=((size_t)n+3)&~(size_t)3;
        if(next<(size_t)n || c->off>c->size || next>c->size-c->off) return -1;
        if(same(p,"device_type")) {
            if(typ) return -1;
            typ = n==4 && !(raw>>31) && c->b[c->off]=='c' && c->b[c->off+1]=='p' && c->b[c->off+2]=='u' && c->b[c->off+3]==0 ? 1 : 2;
        } else if(same(p,"reg")) {
            if(have_reg) return -1;
            if(n==4 && !(raw>>31)) { reg=le32(c->b+c->off); have_reg=1; } else have_reg=2;
        } else if(same(p,"state")) {
            if(state || bad_state) return -1;
            if(n==8 && !(raw>>31)) state=c->b+c->off; else bad_state=1;
        }
        c->off+=next;
    }
    if(typ==1) {
        if(have_reg!=1 || !state || bad_state || c->count>=MAX_NODES) return -1;
        c->cpu[c->count++]=(struct item){state,reg};
    }
    for(i=0;i<children;i++) if(walk(c,depth+1)) return -1;
    return 0;
}
int z9_adt_set_boot_cpu(void *adt,size_t size,uint32_t boot_phys)
{
    struct context c; unsigned i,j,matches=0; const char *v;
    if(!adt || !size) return -1;
    c.b=adt; c.size=size; c.off=0; c.count=0; c.nodes=0;
    if(walk(&c,0) || c.off!=size || !c.count) return -1;
    for(i=0;i<c.count;i++) {
        for(j=0;j<i;j++) if(c.cpu[j].reg==c.cpu[i].reg) return -1;
        if(c.cpu[i].reg==boot_phys) matches++;
    }
    if(matches!=1) return -1;
    for(i=0;i<c.count;i++) {
        v=c.cpu[i].reg==boot_phys ? "running" : "stopped";
        for(j=0;j<8;j++) c.cpu[i].state[j]=(unsigned char)v[j];
    }
    return 0;
}
