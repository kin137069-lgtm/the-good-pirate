/* PE loader + guest address space. See loader.h. */
#include "loader.h"
#include "imports.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef AC4_IOS_SHIM
/* SDK-less compile proof declarations (never run on this path). */
void *mmap(void*,size_t,int,int,int,long);
int mprotect(void*,size_t,int);
#define PROT_NONE 0
#define PROT_READ 1
#define PROT_WRITE 2
#define MAP_PRIVATE 2
#define MAP_ANON 0x1000
#define MAP_FAILED ((void*)-1)
FILE*fopen(const char*,const char*); int fclose(FILE*);
size_t fread(void*,size_t,size_t,FILE*);
int fseek(FILE*,long,int); long ftell(FILE*);
void*malloc(size_t); void free(void*);
int getpid(void);
#else
#include <sys/mman.h>
#include <unistd.h>
#ifndef MAP_ANON
#define MAP_ANON MAP_ANONYMOUS
#endif
#endif

static uint32_t rd32(const uint8_t*d,size_t o){ uint32_t v; memcpy(&v,d+o,4); return v; }
static uint16_t rd16(const uint8_t*d,size_t o){ uint16_t v; memcpy(&v,d+o,2); return v; }

int ac4_guest_commit(Cpu*c,uint32_t va,uint32_t size){
    uint32_t start=va&~0xfffu, end=(va+size+0xfffu)&~0xfffu;
    if(end>AC4_GUEST_SIZE) return -1;
    return mprotect(c->mem+start,end-start,PROT_READ|PROT_WRITE);
}
int ac4_guest_mem_init(Cpu*c){
    void*p=mmap(NULL,AC4_GUEST_SIZE,PROT_NONE,MAP_PRIVATE|MAP_ANON,-1,0);
    if(p==MAP_FAILED){ perror("ac4 guest mmap"); return -1; }
    c->mem=(uint8_t*)p; c->mem_size=AC4_GUEST_SIZE;
    /* image + heap arena + VirtualAlloc arena (sparse commit).
     * Phase 32: commit sizes must cover the full kernel32 arenas
     * (heap 0x10000000..0x30000000, VA 0x30000000..0x50000000).
     * Committing only 256MB each left arena_alloc handing out
     * PROT_NONE ranges past 0x40000000 once Intro streaming pushed
     * va_bump to 0x40ca0000+; VirtualAlloc's memset then SIGSEGVed
     * in the host shim (stale guest eip d587f9, ecx=0 = NULL addr
     * arg, size 0x1560000 via MemSysPage::AllocPage 0x826f40).
     * Untouched anon pages stay non-resident; only touched pages
     * cost RAM, same as before for the first 256MB. */
    if(ac4_guest_commit(c,AC4_IMAGE_BASE,0x4f00000u)) return -1;
    if(ac4_guest_commit(c,0x10000000u,0x20000000u)) return -1;
    if(ac4_guest_commit(c,0x30000000u,0x20000000u)) return -1;
    if(ac4_guest_commit(c,AC4_STACK_LIMIT,0x1000000u)) return -1; /* main stack */
    if(ac4_guest_commit(c,0x7f000000u,0x1000000u)) return -1; /* TEB/PEB/TLS */
    return 0;
}

typedef struct { char name[9]; uint32_t va,vsize,rp,rsize; } Sec;
static int r2o(const Sec*s,int n,uint32_t rva){
    for(int i=0;i<n;i++) if(rva>=s[i].va && rva<s[i].va+(s[i].vsize>s[i].rsize?s[i].vsize:s[i].rsize))
        return (int)(s[i].rp+(rva-s[i].va));
    return -1;
}

int ac4_load_pe(Cpu*c,const char*host_path,Ac4LoadedImage*out){
    memset(out,0,sizeof *out);
    FILE*f=fopen(host_path,"rb");
    if(!f){ fprintf(stderr,"AC4 loader: cannot open %s\n",host_path); return -1; }
    fseek(f,0,SEEK_END); long flen=ftell(f); fseek(f,0,SEEK_SET);
    uint8_t*d=(uint8_t*)malloc((size_t)flen);
    if(!d || fread(d,1,(size_t)flen,f)!=(size_t)flen){ fclose(f); free(d); return -1; }
    fclose(f);
    if(flen<0x400 || d[0]!='M'||d[1]!='Z'){ fprintf(stderr,"AC4 loader: bad MZ\n"); free(d); return -1; }
    size_t pe=rd32(d,0x3c);
    if(memcmp(d+pe,"PE\0\0",4)){ fprintf(stderr,"AC4 loader: bad PE sig\n"); free(d); return -1; }
    uint16_t machine=rd16(d,pe+4), nsec=rd16(d,pe+6), optsz=rd16(d,pe+20);
    size_t opt=pe+24;
    if(machine!=0x14c || rd16(d,opt)!=0x10b){
        fprintf(stderr,"AC4 loader: not PE32 x86 (machine 0x%x)\n",machine); free(d); return -1; }
    uint32_t entry_rva=rd32(d,opt+16), base=rd32(d,opt+28);
    uint32_t size_image=rd32(d,opt+56), size_headers=rd32(d,opt+60);
    if(base!=AC4_IMAGE_BASE){
        fprintf(stderr,"AC4 loader: image base 0x%x != 0x%x and PE has no "
                "relocations to fix it\n",base,AC4_IMAGE_BASE); free(d); return -1; }
    Sec secs[16]; if(nsec>16){ free(d); return -1; }
    for(int i=0;i<nsec;i++){
        size_t o=opt+optsz+(size_t)i*40;
        memcpy(secs[i].name,d+o,8); secs[i].name[8]=0;
        secs[i].vsize=rd32(d,o+8); secs[i].va=rd32(d,o+12);
        secs[i].rsize=rd32(d,o+16); secs[i].rp=rd32(d,o+20);
    }
    /* headers + sections (BSS tail stays zero from fresh commit) */
    memcpy(c->mem+base,d,size_headers<(uint32_t)flen?size_headers:(uint32_t)flen);
    for(int i=0;i<nsec;i++){
        uint32_t copy=secs[i].rsize;
        if(secs[i].rp+copy>(uint32_t)flen) copy=(uint32_t)flen-secs[i].rp;
        memcpy(c->mem+base+secs[i].va,d+secs[i].rp,copy);
        fprintf(stderr,"AC4 loader: %-8s VA 0x%08x vsize 0x%x raw 0x%x\n",
                secs[i].name,base+secs[i].va,secs[i].vsize,secs[i].rsize);
    }
    size_t dd=opt+96;
    uint32_t reloc_rva=rd32(d,dd+5*8);
    out->has_relocs=reloc_rva!=0;
    fprintf(stderr,"AC4 loader: reloc dir %s (base fixed, none applied)\n",
            reloc_rva?"present":"EMPTY - no relocations needed/possible");
    /* IAT + delay IAT: every slot points at itself; dispatch resolves
     * the VA through the import table (imports.c, incl. delay steam_api). */
    for(int i=0;i<AC4_IMPORT_COUNT;i++){
        uint32_t va=ac4_imports[i].iat_va;
        if(va+4<=c->mem_size) mem_w32(c,va,va);
    }
    out->nimports=AC4_IMPORT_COUNT;
    /* TLS directory */
    uint32_t tls_rva=rd32(d,dd+9*8);
    if(tls_rva){
        int o=r2o(secs,nsec,tls_rva);
        uint32_t start=rd32(d,o), end=rd32(d,o+4), index_va=rd32(d,o+8);
        uint32_t callbacks=rd32(d,o+12), zero_fill=rd32(d,o+16);
        out->tls_template_va=start; out->tls_template_size=end-start;
        out->tls_zero_fill=zero_fill; out->tls_index_va=index_va;
        out->tls_callbacks_va=callbacks;
        if(index_va) mem_w32(c,index_va,0); /* TLS index 0 */
        fprintf(stderr,"AC4 loader: TLS template 0x%x..0x%x (%u B + %u zero) "
                "index@0x%x callbacks@0x%x first=0x%x\n",
                start,end,end-start,zero_fill,index_va,callbacks,
                callbacks?mem_r32(c,callbacks):0);
    }
    out->entry_va=base+entry_rva; out->image_base=base;
    out->size_of_image=size_image; out->nsections=nsec;
    fprintf(stderr,"AC4 loader: entry 0x%08x size_of_image 0x%x imports %d\n",
            out->entry_va,size_image,out->nimports);
    free(d);
    return 0;
}

static void put_wstr(Cpu*c,uint32_t va,const char*s){
    uint32_t i=0; while(s[i]){ mem_w16(c,va+2*i,(uint8_t)s[i]); i++; }
    mem_w16(c,va+2*i,0);
}
static uint32_t wstr_len(const char*s){ uint32_t n=0; while(s[n])n++; return n; }

int ac4_setup_process(Cpu*c,const Ac4LoadedImage*img,const char*cmdline){
    uint32_t peb=AC4_PEB_VA, par=AC4_PEB_PARAMS_VA;
    memset(c->mem+peb,0,0x1000); memset(c->mem+par,0,0x1000);
    /* PEB (x86 layout, fields CRT/engine plausibly read) */
    mem_w8 (c,peb+0x02,0);              /* BeingDebugged = FALSE */
    mem_w32(c,peb+0x08,img->image_base); /* ImageBaseAddress */
    mem_w32(c,peb+0x10,par);             /* ProcessParameters */
    mem_w32(c,peb+0x18,0x00ac4000u);     /* ProcessHeap (AC4_PROCESS_HEAP) */
    mem_w32(c,peb+0x64,1);               /* NumberOfProcessors-ish spare */
    mem_w32(c,peb+0xa4,10);              /* OSMajorVersion */
    mem_w32(c,peb+0xa8,0);               /* OSMinorVersion */
    mem_w16(c,peb+0xac,26100);           /* OSBuildNumber */
    mem_w32(c,peb+0xb0,2);               /* OSPlatformId VER_PLATFORM_WIN32_NT */
    /* RTL_USER_PROCESS_PARAMETERS: MaximumLength/Length/Flags/... then
     * UNICODE_STRINGs: CurrentDirectory(0x24 path,0x2c handle),
     * DllPath 0x30, ImagePathName 0x38, CommandLine 0x40,
     * Environment 0x48, WindowTitle 0x70... (x86 offsets) */
    const char*image_path="C:\\AC4\\AC4BFSP.exe";
    const char*cwd="C:\\AC4\\";
    uint32_t strbase=par+0x400;
    struct { uint32_t off; const char*s; } strs[]={
        {0x24,cwd},{0x30,"C:\\AC4"},{0x38,image_path},
        {0x40,cmdline?cmdline:image_path},{0x70,"Assassin's Creed IV Black Flag"}};
    mem_w32(c,par+0x00,0x1000); mem_w32(c,par+0x04,0x400);
    mem_w32(c,par+0x08,1); /* Flags: NORMALIZED */
    mem_w32(c,par+0x10,0x10); mem_w32(c,par+0x14,0x14); mem_w32(c,par+0x18,0x18);
    for(unsigned i=0;i<sizeof strs/sizeof strs[0];i++){
        uint32_t len=wstr_len(strs[i].s);
        put_wstr(c,strbase,strs[i].s);
        mem_w16(c,par+strs[i].off,(uint16_t)(len*2));
        mem_w16(c,par+strs[i].off+2,(uint16_t)((len+1)*2));
        mem_w32(c,par+strs[i].off+4,strbase);
        strbase+=(len+2)*2;
    }
    /* Environment block: double-null terminated wide strings */
    const char*env="PATH=C:\\AC4\0TEMP=C:\\AC4\\save\0";
    uint32_t eva=strbase;
    for(const char*p=env;*p;p+=strlen(p)+1){ put_wstr(c,eva,p); eva+=(wstr_len(p)+1)*2; }
    mem_w16(c,eva,0);
    mem_w32(c,par+0x48,strbase);
    /* main thread TEB/TLS/stack */
    c->teb_va=AC4_TEB_VA; c->tls_array_va=AC4_TLS_ARRAY_VA;
    ac4_teb_init_at(c,AC4_TEB_VA,AC4_TLS_ARRAY_VA,AC4_STACK_BASE,AC4_STACK_LIMIT,peb,0x1000);
    /* TLS template -> main thread TLS slot 0 block */
    if(img->tls_template_size){
        uint32_t block=0x7ffdf400u;
        memcpy(c->mem+block,c->mem+img->tls_template_va,img->tls_template_size);
        memset(c->mem+block+img->tls_template_size,0,img->tls_zero_fill);
        mem_w32(c,AC4_TLS_ARRAY_VA,block);
    }
    c->esp=AC4_STACK_BASE-0x100;
    mem_w32(c,c->esp,0xdead0000u); /* sentinel return: entry must not ret */
    c->ebp=0; c->eip=img->entry_va;
    c->eflags=0x202; c->x87_cw=0x027f; c->mxcsr=0x1f80;
    fprintf(stderr,"AC4 loader: PEB 0x%x params 0x%x TEB 0x%x esp 0x%x eip 0x%x\n",
            peb,par,AC4_TEB_VA,c->esp,c->eip);
    return 0;
}
