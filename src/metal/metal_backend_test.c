#include "metal_backend.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
int main(void){
 Ac4MetalConfig cfg={0}; cfg.max_live_pipelines=4; cfg.cb_ring_mb=1;
 assert(ac4_metal_init(&cfg)==0);
 int astc=0; assert(ac4_metal_format_map(77,&astc)==AC4_MTL_ASTC_6x6&&astc);
 assert(AC4_MTL_ASTC_4x4==204&&AC4_MTL_ASTC_6x6==208); /* LDR, phase39 */
 { uint32_t bw=0,bh=0; assert(ac4_metal_astc_block_for_format(208,&bw,&bh)&&bw==6&&bh==6);
   assert(!ac4_metal_astc_block_for_format(198,&bw,&bh)); } /* 10x10 sRGB */
 assert(ac4_metal_format_map(45,NULL)==AC4_MTL_DEPTH24_STENCIL8);
 assert(ac4_metal_format_map(87,NULL)==AC4_MTL_BGRA8_UNORM);
 Ac4SwapDesc sd={1920,1080,28,60,1,1,1,1}; ac4_metal_create_swapchain(0x1000,&sd);
 Ac4BufferDesc bd={256,2,4,0x30000,0,0}; unsigned char init[256]={0};
 ac4_metal_create_buffer(0x2000,&bd,init,256);
 Ac4Tex2DDesc td={256,256,1,1,77,1,0,0,8,0,0};
 ac4_metal_create_texture2d(0x3000,&td,NULL,0,0);
 /* phase 30 mip-chain init: 3 subs forwarded + counted */
 { Ac4Tex2DDesc td2={64,64,3,1,28,1,0,1,8,0,0};
   static unsigned char px[64*64*4];
   Ac4TexSubInit subs[3]={{px,64*64*4,256,0},{px,32*32*4,128,0},
                          {px,16*16*4,64,0}};
   ac4_metal_create_texture2d_subs(0x3100,&td2,subs,3); }
 ac4_metal_create_shader(0x4000,AC4_STAGE_VS,111,100);
 ac4_metal_create_shader(0x5000,AC4_STAGE_PS,222,100);
 ac4_metal_create_shader(0x6000,AC4_STAGE_GS,333,100);
 for(int i=0;i<10;i++){ /* pipeline LRU churn */
   ac4_metal_create_shader(0x7000+i,AC4_STAGE_PS,1000+i,10);
   ac4_metal_ctx_set_shader(0x9000,AC4_STAGE_VS,0x4000);
   ac4_metal_ctx_set_shader(0x9000,AC4_STAGE_PS,0x7000+i);
   ac4_metal_ctx_draw_indexed(0x9000,36,0,0); }
 assert(ac4_metal_live_pipelines()<=4);
 assert(ac4_metal_pipeline_evictions()>0);
 ac4_metal_ctx_set_shader(0x9000,AC4_STAGE_GS,0x6000);
 ac4_metal_ctx_draw(0x9000,3,0);
 ac4_metal_ctx_set_shader(0x9000,AC4_STAGE_GS,0);
 uint32_t pitch=0; void*p=ac4_metal_map(0x9000,0x2000,0,4,0,&pitch);
 assert(p&&pitch==256); memset(p,0xAB,256);
 ac4_metal_unmap(0x9000,0x2000,0);
 ac4_metal_present(0x1000,1);
 Ac4MetalStats s; ac4_metal_stats(&s);
 assert(s.draw_indexed==10&&s.skipped_gs_hs_ds==1&&s.presents==1);
 assert(s.astc_placeholders==1);
 assert(s.tex_init_subs==3&&s.tex_init_bytes==(64*64+32*32+16*16)*4);
 /* phase 29 recorded keys: 10 PS variants + GS-skip draw not recorded */
 Ac4PipelineKey keys[16]; uint32_t nk=ac4_metal_recorded_pipeline_keys(keys,16);
 assert(nk==10&&keys[0].vs_fnv==111&&keys[0].ps_fnv==1000);
 assert(ac4_metal_dump_pipeline_keys("/tmp/ac4_pipeline_keys_test.bin")==10);
 ac4_metal_stats_dump(); ac4_metal_shutdown();
 printf("metal_backend_test PASS\n"); return 0; }
