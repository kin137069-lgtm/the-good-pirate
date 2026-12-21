#include "metal_backend.h"
#include "../runtime/bink_video.h" /* round6 pacing model */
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
 /* phase78 write mask: D3D RGB(7)->Metal R|G|B(8|4|2=14), not G|B|A */
 assert(ac4_metal_color_write_mask(0x7)==14);
 assert(ac4_metal_color_write_mask(0xf)==15);
 assert(ac4_metal_color_write_mask(0x1)==8); /* red only */
 assert(ac4_metal_color_write_mask(0x8)==1); /* alpha only */
 /* phase93 declared-slot masks: cb0/cb5, t0/t9, structured
  * buffer(16+3), UAV texture(16+1)/buffer(24+2), lens15, s0/s9 */
 { uint32_t bm=0,tm=0,sm=0;
   const char *msl="fragment float4 f(constant C& cb0 [[buffer(0)]],"
     "constant C& cb5 [[buffer(5)]],texture2d<float> t0 [[texture(0)]],"
     "texture2d<float> t9 [[texture(9)]],device float* b [[buffer(19)]],"
     "texture2d<float,access::write> u1 [[texture(17)]],"
     "device float* u2 [[buffer(26)]],constant uint* l [[buffer(15)]],"
     "sampler s0 [[sampler(0)]],sampler s9 [[sampler(9)]]){}";
   assert(ac4_metal_parse_slot_masks(msl,&bm,&tm,&sm)==1);
   assert(bm==((1u<<0)|(1u<<5)|(1u<<19)|(1u<<26)|(1u<<15)));
   assert(tm==((1u<<0)|(1u<<9)|(1u<<17)));
   assert(sm==((1u<<0)|(1u<<9)));
   assert(ac4_metal_parse_slot_masks("kernel void k(){}",&bm,&tm,&sm)==0);
   assert(bm==0&&tm==0&&sm==0);
   assert(ac4_metal_parse_slot_masks(NULL,&bm,&tm,&sm)==0);
   /* round2 spaced attribute forms */
   assert(ac4_metal_parse_slot_masks(
     "[[ buffer(2) ]] [[texture (3)]] [[sampler( 4)]]",
     &bm,&tm,&sm)==1);
   assert(bm==(1u<<2)&&tm==(1u<<3)&&sm==(1u<<4));
   /* stage_in / user attributes are not binding slots */
   assert(ac4_metal_parse_slot_masks(
     "[[stage_in]] [[color(0)]]",&bm,&tm,&sm)==0); }
 /* round2 clear action + ring pick */
 assert(ac4_metal_clear_action(0,5)==0);
 assert(ac4_metal_clear_action(1,0)==1);
 assert(ac4_metal_clear_action(1,3)==2);
 assert(ac4_metal_ring_pick_seg(0,0)==1);
 assert(ac4_metal_ring_pick_seg(0,2)==2);
 assert(ac4_metal_ring_pick_seg(0,6)==0);
 assert(ac4_metal_ring_pick_seg(2,1)==1);
 /* round3 log gate exactness */
 assert(ac4_metal_log_gate(1)&&ac4_metal_log_gate(3));
 assert(!ac4_metal_log_gate(4)&&!ac4_metal_log_gate(999));
 assert(ac4_metal_log_gate(1000)&&ac4_metal_log_gate(2000));
 assert(!ac4_metal_log_gate(1001));
 /* Round6 Bink pacing: 24fps, frame 25 due at 1000ms;
  * skip only when >1 frame behind; frame1/disclaimer never. */
 assert(ac4_bink_due_ms(5000,1,24,1)==5000);
 assert(ac4_bink_due_ms(5000,25,24,1)==6000);
 assert(!ac4_bink_should_skip(6000,5000,25,24,1));
 assert(!ac4_bink_should_skip(6040,5000,25,24,1));
 assert(ac4_bink_should_skip(6041,5000,25,24,1)); /* interval 41ms */
 assert(!ac4_bink_should_skip(99999,5000,1,24,1));
 assert(!ac4_bink_should_skip(99999,0,25,24,1));
 /* Round6 present/blit cadence model: serial GPU queue,
  * guest encode E ms/frame, frame CB GPU D ms, cb_sem=2
  * with 200ms commit wait then discard, decoupled present
  * blit 1ms bound 2 inflight queued FIFO after frame CBs
  * (bound 1 measured 661/200/101 updates/min at D=30/100/
  * 300 E=16 -- ~1/(2D); bound 2 doubles it and leaves one
  * drawable spare; bound 3 risks nextDrawable blocking).
  * Returns screen updates (blit completions) per minute. */
 { static const int Ds[3]={30,100,300};
   for(int di=0;di<3;di++) for(int ei=0;ei<2;ei++){
     int D=Ds[di], E=ei?50:16;
     double t=0, gpu_free=0, frame_done[4096]; int fn=0;
     double pcb_done[2]={-1,-1}; long presents=0,discards=0,blits=0;
     while(t<60000){
       t+=E; presents++;
       int inflight=0; double earliest=1e18;
       for(int i=0;i<fn;i++) if(frame_done[i]>t){ inflight++;
         if(frame_done[i]<earliest) earliest=frame_done[i]; }
       if(inflight>=2){
         if(earliest-t>200){ t+=200; discards++; }
         else { t=earliest;
           double start=gpu_free>t?gpu_free:t;
           gpu_free=start+D; frame_done[fn++]=gpu_free; }
       } else {
         double start=gpu_free>t?gpu_free:t;
         gpu_free=start+D; frame_done[fn++]=gpu_free; }
       { int slot=pcb_done[0]<=t?0:(pcb_done[1]<=t?1:-1);
         if(slot>=0){ double start=gpu_free>t?gpu_free:t;
           gpu_free=start+1; pcb_done[slot]=gpu_free; blits++; } }
       if(fn>4000){ fn=0; }
     }
     printf("present-model D=%dms E=%dms presents/min=%ld "
            "discards/min=%ld screen_updates/min=%ld (%.2f/s)\n",
            D,E,presents,discards,blits,blits/60.0);
     /* Decoupled present must update the screen at a rate
      * tied to GPU completion, never the 0.90 frozen class
      * (~1 update per tens of seconds at D=300). */
     if(D==30) assert(blits>1100);
     if(D==100) assert(blits>350);
     if(D==300) assert(blits>180);
   } }
 /* round3 pipeline hash: deterministic + field-sensitive */
 { Ac4PipelineKey k={0}; k.vs_fnv=1; k.ps_fnv=2;
   uint64_t h1=ac4_metal_pipeline_key_hash(&k);
   assert(h1&&h1==ac4_metal_pipeline_key_hash(&k));
   k.rt_formats[3]=80; assert(ac4_metal_pipeline_key_hash(&k)!=h1);
   k.rt_formats[3]=0; k.state_fnv=7;
   assert(ac4_metal_pipeline_key_hash(&k)!=h1); }
 Ac4SwapDesc sd={1920,1080,28,60,1,1,1,1}; ac4_metal_create_swapchain(0x1000,&sd);
 Ac4BufferDesc bd={256,2,4,0x30000,0,0}; unsigned char init[256]={0};
 ac4_metal_create_buffer(0x2000,&bd,init,256);
 Ac4Tex2DDesc td={256,256,1,1,77,1,0,0,8,0,0,0};
 ac4_metal_create_texture2d(0x3000,&td,NULL,0,0);
 /* phase 30 mip-chain init: 3 subs forwarded + counted */
 { Ac4Tex2DDesc td2={64,64,3,1,28,1,0,1,8,0,0,0};
   static unsigned char px[64*64*4];
   Ac4TexSubInit subs[3]={{px,64*64*4,256,0},{px,32*32*4,128,0},
                          {px,16*16*4,64,0}};
   ac4_metal_create_texture2d_subs(0x3100,&td2,subs,3); }
 ac4_metal_create_shader(0x4000,AC4_STAGE_VS,111,100);
 ac4_metal_create_shader(0x5000,AC4_STAGE_PS,222,100);
 ac4_metal_create_shader(0x6000,AC4_STAGE_GS,333,100);
 /* Round7 pure helpers: tex chain bytes, ASTC placeholder
  * bytes (6x6: 1024x1024 mips11 = 626k not 5.6MB phantom),
  * budget want at Low tex1, blend op_a pack compat. */
 assert(ac4_metal_tex_chain_bytes(1024,1024,1,1,1,4)==4194304);
 assert(ac4_metal_tex_chain_bytes(1024,1024,11,1,1,4)==5592404);
 assert(ac4_metal_tex_chain_bytes(1152,648,1,1,4,8)==23887872);
 assert(ac4_metal_astc_tex_bytes(1024,1024,11,1,6)==626288);
 assert(ac4_metal_budget_mip_want(1,600ull<<20,100ull<<20,640ull<<20)==2);
 assert(ac4_metal_budget_mip_want(1,100ull<<20,100ull<<20,640ull<<20)==1);
 assert(ac4_metal_budget_mip_want(0,700ull<<20,1,640ull<<20)==1);
 assert(ac4_metal_budget_mip_want(2,700ull<<20,1,640ull<<20)==2);
 assert(ac4_metal_blend_mask_unpack(ac4_metal_blend_mask_pack(7,3))==7);
 assert(ac4_metal_blend_opa_unpack(ac4_metal_blend_mask_pack(7,3))==3);
 assert(ac4_metal_blend_opa_unpack(0xf)==1); /* old recipe */
 assert(ac4_metal_blend_mask_unpack(0xf)==0xf);
 /* round5 shadow-PS create counter: big PS counts, VS same
  * fnv and ordinary PS do not */
 assert(ac4_metal_is_big_ps(0xf47b6110u)&&!ac4_metal_is_big_ps(222));
 ac4_metal_create_shader(0x6100,AC4_STAGE_PS,0xf47b6110u,100);
 ac4_metal_create_shader(0x6200,AC4_STAGE_VS,0xf47b6110u,100);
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
 assert(s.draw_indexed==10&&s.draws==1&&s.skipped_gs_hs_ds==1&&s.presents==1); /* phase74 GS fallback draw */
 assert(s.astc_placeholders==1);
 assert(s.shadow_ps_creates==1); /* round5 */
 assert(s.tex_init_subs==3&&s.tex_init_bytes==(64*64+32*32+16*16)*4);
 /* phase 29 recorded keys: 10 PS variants; GS fallback reuses last key */
 Ac4PipelineKey keys[16]; uint32_t nk=ac4_metal_recorded_pipeline_keys(keys,16);
 assert(nk==10&&keys[0].vs_fnv==111&&keys[0].ps_fnv==1000);
 assert(ac4_metal_dump_pipeline_keys("/tmp/ac4_pipeline_keys_test.bin")==10);
 /* phase 40 view-format override: BC3 64x64 mip1 uploaded as
  * ASTC 4x4 (row ceil(64/4)*16=256, bytes 256*16=4096) */
 { static unsigned char astc[4096]; memset(astc,0x3c,sizeof astc);
   Ac4TexSubInit asub[1]={{astc,sizeof astc,256,4096}};
   Ac4Tex2DDesc td3={64,64,1,1,77,1,0,1,8,0,0,AC4_MTL_ASTC_4x4};
   ac4_metal_create_texture2d_subs(0x8000,&td3,asub,1);
   Ac4ViewDesc vd={77,4,0,1,0,AC4_MTL_ASTC_4x4};
   ac4_metal_create_view(0x8100,0x8000,&vd,0); /* SRV */
   ac4_metal_create_view(0x8101,0x8000,&vd,1); /* UAV same path */
   ac4_metal_create_view(0x8102,0x8000,&vd,2); /* RTV same path */
   ac4_metal_create_view(0x8103,0x8000,&vd,3); /* DSV same path */
   assert(ac4_metal_view_mtl_format(0x8100)==AC4_MTL_ASTC_4x4);
   assert(ac4_metal_view_mtl_format(0x8102)==AC4_MTL_ASTC_4x4);
   vd.format=0; /* NULL-desc inherit + override */
   ac4_metal_create_view(0x8104,0x8000,&vd,0);
   assert(ac4_metal_view_mtl_format(0x8104)==AC4_MTL_ASTC_4x4);
   vd.format=77; vd.astc_mtl_format_override=0; /* fallback */
   ac4_metal_create_view(0x8105,0x8000,&vd,0);
   assert(ac4_metal_view_mtl_format(0x8105)==AC4_MTL_ASTC_6x6);
   /* rejects -> exact prior format (BC-mapped 208) */
   vd.astc_mtl_format_override=AC4_MTL_ASTC_6x6; /* mismatch */
   ac4_metal_create_view(0x8106,0x8000,&vd,0);
   vd.astc_mtl_format_override=198; /* unknown/sRGB id */
   ac4_metal_create_view(0x8107,0x8000,&vd,0);
   vd.format=71; vd.astc_mtl_format_override=AC4_MTL_ASTC_4x4;
   ac4_metal_create_view(0x8108,0x8000,&vd,0); /* wrong family */
   vd.format=77;
   ac4_metal_create_view(0x8109,0x8000,&vd,9); /* bad kind */
   vd.astc_mtl_format_override=AC4_MTL_ASTC_6x6;
   ac4_metal_create_view(0x810a,0x3000,&vd,0); /* placeholder tex */
   vd.astc_mtl_format_override=AC4_MTL_ASTC_4x4;
   ac4_metal_create_view(0x810b,0x9999,&vd,0); /* missing resource */
   for(int i=6;i<=11;i++)
     assert(ac4_metal_view_mtl_format(0x8100+i)==AC4_MTL_ASTC_6x6);
   /* prior path: placeholder SRV + RGBA SRV, no new counts */
   vd.astc_mtl_format_override=0;
   ac4_metal_create_view(0x810c,0x3000,&vd,0);
   assert(ac4_metal_view_mtl_format(0x810c)==AC4_MTL_ASTC_6x6);
   vd.format=28; ac4_metal_create_view(0x810d,0x3100,&vd,0);
   assert(ac4_metal_view_mtl_format(0x810d)==AC4_MTL_RGBA8_UNORM);
   /* handle reuse as plain BC: uploaded state must not stick */
   td3.astc_mtl_format_override=0;
   ac4_metal_create_texture2d_subs(0x8000,&td3,NULL,0);
   vd.format=77; vd.astc_mtl_format_override=AC4_MTL_ASTC_4x4;
   ac4_metal_create_view(0x810e,0x8000,&vd,0);
   assert(ac4_metal_view_mtl_format(0x810e)==AC4_MTL_ASTC_6x6);
   /* shared resolver units (sRGB view format rejects) */
   uint32_t rf=0;
   assert(ac4_metal_astc_resolve_view_format(78,204,0,1,204,77,&rf)
          ==AC4_VIEW_FMT_REJECT&&rf==AC4_MTL_ASTC_6x6);
   assert(ac4_metal_astc_resolve_view_format(77,0,0,0,208,77,&rf)
          ==AC4_VIEW_FMT_PRIOR&&rf==AC4_MTL_ASTC_6x6);
   assert(ac4_metal_astc_resolve_view_format(0,0,0,1,204,77,&rf)
          ==AC4_VIEW_FMT_FALLBACK&&rf==0);
   Ac4MetalStats s40; ac4_metal_stats(&s40);
   assert(s40.astc_upload_textures==1);
   assert(s40.astc_view_overrides==5&&s40.astc_view_override_srv==2&&
          s40.astc_view_override_uav==1&&s40.astc_view_override_rtv==1&&
          s40.astc_view_override_dsv==1);
   assert(s40.astc_view_override_rejects==7&&s40.astc_view_fallback==1);
   assert(s40.astc_placeholders==2); /* 0x3000 + reused 0x8000 */ }
 /* phase 58: backbuffer alias + deferred record/execute + copy
  * region + memory pressure (portable counters) */
 { Ac4MetalStats b,a; ac4_metal_stats(&b);
   ac4_metal_alias_resource(0x1100,0x1000); /* GetBuffer alias */
   Ac4ViewDesc rvd={28,4,0,0,0,0};
   ac4_metal_create_view(0x1200,0x1100,&rvd,2); /* RTV on backbuffer */
   ac4_metal_ctx_set_shader(0x9000,AC4_STAGE_VS,0x4000);
   ac4_metal_ctx_set_shader(0x9000,AC4_STAGE_PS,0x5000);
   ac4_metal_ctx_set_render_targets(0x9000,(Ac4MetalHandle[]){0x1200},1,0);
   ac4_metal_ctx_draw_indexed(0x9000,36,0,0);
   ac4_metal_ctx_copy_subresource_region(0x9000,0x1100,0,0,0,0,
       0x3100,0,NULL);
   ac4_metal_ctx_set_deferred(0x9100,1);
   ac4_metal_ctx_set_shader(0x9100,AC4_STAGE_VS,0x4000);
   ac4_metal_ctx_set_shader(0x9100,AC4_STAGE_PS,0x5000);
   ac4_metal_ctx_draw_indexed(0x9100,36,0,0); /* recorded only */
   ac4_metal_stats(&a);
   assert(a.draw_indexed==b.draw_indexed+1); /* deferred not yet */
   assert(a.deferred_recorded==b.deferred_recorded+1);
   assert(a.copy_regions==b.copy_regions+1);
   ac4_metal_ctx_finish_command_list(0x9100,0x9200);
   ac4_metal_ctx_execute_command_list_restore(0x9000,0x9200,1);
   ac4_metal_memory_pressure(2);
   ac4_metal_stats(&a);
   assert(a.draw_indexed==b.draw_indexed+2);
   assert(a.deferred_executed==b.deferred_executed+1);
   assert(a.pressure_events==b.pressure_events+1);
   assert(ac4_metal_live_pipelines()==0); }
 /* phase 59: OMSet(7, all-NULL array, 0) + ClearRTV(NULL) video
  * draw falls back to swapchain; valid RT / depth-only do not */
 { Ac4MetalStats b,a; ac4_metal_stats(&b);
   Ac4SwapDesc sd59={1920,1080,28,1,1,0x60,1,0};
   ac4_metal_create_swapchain(0x5900,&sd59);
   Ac4MetalHandle nulls[7]={0,0,0,0,0,0,0};
   ac4_metal_ctx_set_render_targets(0x9000,nulls,7,0);
   float col[4]={0,0,0,1};
   ac4_metal_ctx_clear_rtv(0x9000,0,col);
   ac4_metal_ctx_draw(0x9000,6,0);
   ac4_metal_stats(&a);
   assert(a.fallback_rt_draws==b.fallback_rt_draws+1);
   assert(a.fallback_rt_clears==b.fallback_rt_clears+1);
   assert(a.draws==b.draws+1);
   /* valid RTV bound: no fallback */
   ac4_metal_ctx_set_render_targets(0x9000,(Ac4MetalHandle[]){0x1200},1,0);
   ac4_metal_ctx_draw(0x9000,6,0);
   /* depth-only: no fallback (0x1200 as stand-in DSV handle) */
   ac4_metal_ctx_set_render_targets(0x9000,NULL,0,0x1200);
   ac4_metal_ctx_draw(0x9000,6,0);
   ac4_metal_stats(&a);
   assert(a.fallback_rt_draws==b.fallback_rt_draws+1); }
 ac4_metal_stats_dump(); ac4_metal_shutdown();
 printf("metal_backend_test PASS\n"); return 0; }
