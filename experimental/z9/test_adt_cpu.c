#include "adt_cpu.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
static void u32(unsigned char *p, uint32_t v) { for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(8*i)); }
static size_t prop(unsigned char *b,size_t n,const char *name,const void *v,unsigned len)
{ size_t pad=(len+3)&~3u; memset(b+n,0,36+pad); memcpy(b+n,name,strlen(name)); u32(b+n+32,len); memcpy(b+n+36,v,len); return n+36+pad; }
static size_t tree(unsigned char *b)
{
    size_t n=8; memset(b,0,1024); u32(b+4,2);
    for(unsigned i=0;i<2;i++) { unsigned char reg[4]; u32(reg,i); u32(b+n,3); n+=8;
        n=prop(b,n,"device_type","cpu",4); n=prop(b,n,"reg",reg,4); n=prop(b,n,"state","stopped",8); }
    return n;
}
int main(void)
{
    unsigned char b[1024],before[1024]; size_t n=tree(b); memcpy(before,b,n);
    assert(z9_adt_set_boot_cpu(b,n,1)==0);
    assert(memcmp(b,before,n)!=0);
    assert(z9_adt_set_boot_cpu(b,n,1)==0);
    n=tree(b); memcpy(before,b,n); assert(z9_adt_set_boot_cpu(b,n,2)!=0 && !memcmp(b,before,n));
    n=tree(b); memcpy(before,b,n); assert(z9_adt_set_boot_cpu(b,n-1,1)!=0 && !memcmp(b,before,n));
    n=tree(b); u32(b+8+4,1); memcpy(before,b,n); assert(z9_adt_set_boot_cpu(b,n,1)!=0 && !memcmp(b,before,n));
    n=tree(b); memcpy(before,b,n); assert(z9_adt_set_boot_cpu(b,n+1,1)!=0 && !memcmp(b,before,n));
    puts("PASS: bounded ADT traversal updates CPU states and rejects missing CPU or malformed trees before writing");
}
