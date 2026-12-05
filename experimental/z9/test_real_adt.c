#include "adt_cpu.h"
#include <stdio.h>
#include <stdlib.h>
int main(int argc,char **argv)
{
    FILE *f; long n; unsigned char *b; int rc;
    if(argc!=2 || !(f=fopen(argv[1],"rb"))) return 2;
    if(fseek(f,0,SEEK_END) || (n=ftell(f))<=0 || fseek(f,0,SEEK_SET)) return 2;
    b=malloc((size_t)n); if(!b || fread(b,1,(size_t)n,f)!=(size_t)n) return 2;
    fclose(f); rc=z9_adt_set_boot_cpu(b,(size_t)n,0x100); free(b);
    printf("Santoni-generated test ADT CPU update: %s\n",rc?"FAIL":"PASS"); return rc!=0;
}
