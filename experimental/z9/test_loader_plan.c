#include "loader_plan.h"
#include "bootargs.h"
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static void put32(unsigned char *p, uint32_t v) { for(unsigned i=0;i<4;i++)p[i]=(unsigned char)(v>>(i*8)); }
static void put64(unsigned char *p, uint64_t v) { for(unsigned i=0;i<8;i++)p[i]=(unsigned char)(v>>(i*8)); }
static void sample(unsigned char *p, size_t n)
{
    memset(p,0,n); memcpy(p,"SWEETXNU",8); put32(p+8,1); put32(p+12,2);
    put64(p+0x10,0x100000); put64(p+0x18,0x100100);
    put64(p+0x20,0x800); put64(p+0x28,0x80); put64(p+0x30,0x103000);
    put64(p+0x38,0x90000000); put64(p+0x40,0x10000);
    put64(p+0x2a8,0x100000); put64(p+0x2b0,0x2000); put64(p+0x2b8,0x400); put64(p+0x2c0,0x101);
    put64(p+0x2c8,0x102000); put64(p+0x2d0,0x100); put64(p+0x2d8,0x600); put64(p+0x2e0,0x80);
    memset(p+0x400,0x5a,0x101); memset(p+0x600,0x6b,0x80); memset(p+0x800,0xac,0x80);
}
int main(void)
{
    unsigned char payload[0x900], ram[0x10000], before[0x10000]; struct z9_plan plan;
    struct z9_range allow={0x90000000,sizeof(ram)}, source={0x80000000,sizeof(payload)}, exclude={0x90000010,4};
    sample(payload,sizeof(payload)); memset(ram,0xcc,sizeof(ram));
    assert(z9_plan_payload(payload,sizeof(payload),allow,0,0,source,&plan)==0);
    assert(plan.entry_pa==0x90000100 && plan.adt_pa==0x90003000 && plan.bootargs_pa==0x90004000 && plan.top==0x90005000);
    { unsigned char args[736]; struct z9_video v={0};
      memset(args,0xbb,sizeof(args)); assert(z9_make_bootargs(&plan,&v,args,sizeof(args))==0);
      assert(args[0]==2 && args[2]==2 && args[40]==0 && args[96]==0x00 && args[97]==0x30 && args[98]==0x10);
      memset(args,0xbb,sizeof(args)); v.base=1;
      assert(z9_make_bootargs(&plan,&v,args,sizeof(args))!=0 && args[0]==0xbb);
      v=(struct z9_video){0x90001000,1,1280,320,360,32};
      assert(z9_make_bootargs(&plan,&v,args,sizeof(args))==0);
      assert(args[40]==0 && args[41]==0x10 && args[43]==0x90 && args[48]==1); }
    assert(z9_copy_segments(payload,sizeof(payload),&plan,ram,allow)==0);
    assert(ram[0]==0x5a && ram[0x100]==0x5a && ram[0x101]==0 && ram[0x1fff]==0);
    assert(ram[0x2000]==0x6b && ram[0x2080]==0 && ram[0x20ff]==0 && ram[0x2100]==0xcc);
    assert(ram[0x3000]==0xac && ram[0x307f]==0xac && ram[0x3080]==0xcc);
    memcpy(before,ram,sizeof(ram)); plan.segment[1].destination=0x9fffffff;
    assert(z9_copy_segments(payload,sizeof(payload),&plan,ram,allow)!=0 && !memcmp(before,ram,sizeof(ram)));
    sample(payload,sizeof(payload));
    assert(z9_plan_payload(payload,100,allow,0,0,source,&plan)!=0);
    assert(z9_plan_payload(payload,sizeof(payload),allow,&exclude,1,source,&plan)==-3);
    assert(z9_plan_payload(payload,sizeof(payload),allow,0,0,allow,&plan)==-3);
    assert(z9_plan_payload(payload,sizeof(payload),(struct z9_range){0x90000000,0x3000},0,0,source,&plan)!=0);
    put64(payload+0x2c8,0x101000); assert(z9_plan_payload(payload,sizeof(payload),allow,0,0,source,&plan)==-3);
    sample(payload,sizeof(payload)); put64(payload+0x2d8,0x800); assert(z9_plan_payload(payload,sizeof(payload),allow,0,0,source,&plan)==-3);
    sample(payload,sizeof(payload)); put64(payload+0x2b8,UINT64_MAX-3); assert(z9_plan_payload(payload,sizeof(payload),allow,0,0,source,&plan)!=0);
    sample(payload,sizeof(payload)); put64(payload+0x18,0x102100); assert(z9_plan_payload(payload,sizeof(payload),allow,0,0,source,&plan)!=0);
    sample(payload,sizeof(payload)); payload[0x2a7]=1; assert(z9_plan_payload(payload,sizeof(payload),allow,0,0,source,&plan)!=0);
    puts("PASS: valid plan and copy; rejected truncation, RAM bounds, exclusions, overlaps, overflow, missing entry, unterminated command, and invalid mapping before any write");
}
