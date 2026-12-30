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
 assert(ac4_metal_clear_action(1,3)==0); /* 0.95 defer */
 assert(ac4_metal_ring_pick_seg(0,0)==1);
 assert(ac4_metal_ring_pick_seg(0,2)==2);
 assert(ac4_metal_ring_pick_seg(0,6)==0);
 assert(ac4_metal_ring_pick_seg(2,1)==1);
 /* phase102 ring bind touch + lagging partial-Map rename */
 assert(ac4_metal_ring_touch_mask(0,0)==1);
 assert(ac4_metal_ring_touch_mask(1,2)==5);
 assert(ac4_metal_ring_touch_mask(5,2)==5);
 assert(ac4_metal_ring_touch_mask(5,-1)==5);
 assert(ac4_metal_ring_touch_mask(5,3)==5);
 /* VB(1)/IB(2) WRITE/READ_WRITE/NO_OVERWRITE, lagging only */
 assert(ac4_metal_noov_rename_lag(1,5,4096,2,0)==1);
 assert(ac4_metal_noov_rename_lag(2,2,4096,0,201)==1);
 assert(ac4_metal_noov_rename_lag(1,3,4096,3,999)==1);
 assert(ac4_metal_noov_rename_lag(1,5,4096,1,200)==0);
 assert(ac4_metal_noov_rename_lag(1,5,4096,0,0)==0);
 /* DISCARD/READ keep prior paths; CB/SRV/UAV excluded */
 assert(ac4_metal_noov_rename_lag(1,4,4096,2,999)==0);
 assert(ac4_metal_noov_rename_lag(1,1,4096,2,999)==0);
 assert(ac4_metal_noov_rename_lag(4,5,4096,2,999)==0);
 assert(ac4_metal_noov_rename_lag(1|8,5,4096,2,999)==0);
 assert(ac4_metal_noov_rename_lag(2|128,5,4096,2,999)==0);
 assert(ac4_metal_noov_rename_lag(0,5,4096,2,999)==0);
 assert(ac4_metal_noov_rename_lag(1,5,(2u<<20)+1,2,999)==0);
 assert(ac4_metal_noov_rename_lag(1,5,2u<<20,2,0)==1);
 /* phase103 vertex-fetch OOB guard */
 assert(ac4_metal_vb_capacity(1600,0,16,16)==100);
 assert(ac4_metal_vb_capacity(1600,160,16,16)==90);
 assert(ac4_metal_vb_capacity(15,0,16,16)==0);
 assert(ac4_metal_vb_capacity(1600,0,0,16)==0);
 assert(!ac4_metal_fetch_oob(0,100,100));
 assert(ac4_metal_fetch_oob(0,101,100));
 assert(ac4_metal_fetch_oob(-1,50,100));
 assert(!ac4_metal_fetch_oob(0,999999,AC4_VB_UNGUARDED));
 assert(ac4_metal_fetch_oob(0,1,0)); /* bound, too small */
 /* phase121 placeholder VB capacity: 16MB/16B stride */
 assert(ac4_metal_placeholder_vb_capacity(16,16)==(1u<<20));
 assert(!ac4_metal_fetch_oob(0,1u<<20,
     ac4_metal_placeholder_vb_capacity(16,16)));
 assert(ac4_metal_fetch_oob(0,(1u<<20)+1,
     ac4_metal_placeholder_vb_capacity(16,16)));
 assert(ac4_metal_placeholder_vb_capacity(0,16)==0);
 /* phase122 guard mirrors descriptor: slot>=16 clamps to
  * 15, append offset resolves instead of 0. Old guard on
  * a 1600B VB15 stride16 with a clamped/append elem need
  * 64: need16/stride16 cap100, draw hi50 passed and
  * fetched past the allocation. New: need64 raises
  * stride to 64, cap25, hi50 OOB, hi25 in bounds. */
 assert(ac4_metal_guard_slot(0)==0&&ac4_metal_guard_slot(15)==15);
 assert(ac4_metal_guard_slot(16)==15&&ac4_metal_guard_slot(31)==15);
 /* phase124 lens buffer(15) vs VB15: slot15/clamped move
  * to free buffer14, slots0-14 exact prior, none hits15. */
 assert(ac4_metal_vb_buffer_index(0)==30);
 assert(ac4_metal_vb_buffer_index(14)==16);
 assert(ac4_metal_vb_buffer_index(15)==14);
 assert(ac4_metal_vb_buffer_index(31)==14);
 { int i; for(i=0;i<32;i++)
     assert(ac4_metal_vb_buffer_index(i)!=15); }
 /* phase125 guest len capped at allocation: VB declared
  * 512MB, allocation clamped 256MB+4KB pad: old guard
  * cap used 512MB (fetch past allocation passed), new
  * uses alloc. Normal/pad/zero-width exact prior. Ring
  * avail = buf end - ring_offset, saturating at 0. */
 assert(ac4_metal_guest_len(512ull<<20,(256ull<<20)+4096)
     ==(256ull<<20)+4096);
 assert(ac4_metal_guest_len(1600,1600+4096)==1600);
 assert(ac4_metal_guest_len(0,1234)==1234);
 assert(ac4_metal_ring_avail(10000,9000)==1000);
 assert(ac4_metal_ring_avail(10000,10000)==0);
 assert(ac4_metal_ring_avail(10000,11000)==0);
 /* phase126 Map/IB guest len same cap: declared 512MB
  * clamped alloc -> Map bytes/IB indices stop at alloc,
  * normal IB 1600 in 5696 alloc stops at 1600 not pad. */
 assert(ac4_metal_guest_len(512ull<<20,(256ull<<20)+4096)
     <(512ull<<20));
 assert(ac4_metal_guest_len(1600,5696)/2==800);
 assert(ac4_metal_vb_capacity(
     ac4_metal_guest_len(512ull<<20,(256ull<<20)+4096),
     0,16,16)==((256ull<<20)+4096)/16);
 /* phase127 bufinfo count clamped to real elements:
  * num100 stride16 view1600B ->100 exact prior; view
  * 800B (offset/clamp) ->50 not 100; no num ->50;
  * stride unknown keeps num. */
 assert(ac4_metal_bufinfo_count(100,1600,16)==100);
 assert(ac4_metal_bufinfo_count(100,800,16)==50);
 assert(ac4_metal_bufinfo_count(0,800,16)==50);
 assert(ac4_metal_bufinfo_count(100,800,0)==100);
 /* phase128 buffer UAV clear length = view length:
  * guest64KB off160 num100 stride16 ->1600B cleared,
  * not 65376B to guest end (old over-clear); full/
  * zero-num view exact prior; num past end clamps;
  * offset past guest clears nothing. */
 assert(ac4_metal_view_clear_len(65536,10,100,16)==1600);
 assert(ac4_metal_view_clear_len(65536,10,0,16)==65376);
 assert(ac4_metal_view_clear_len(65536,10,100000,16)==65376);
 assert(ac4_metal_view_clear_len(1600,100,100,16)==0);
 assert(ac4_metal_view_clear_len(1600,0,0,0)==1600);
 /* phase129 copy depth clamp: in-range exact prior;
  * box past src/dst mip depth clamps; origin past
  * depth or empty box skips (0), was min-1 encode. */
 assert(ac4_metal_copy_depth(8,8,2,1,6)==4);
 assert(ac4_metal_copy_depth(8,16,6,0,20)==2);
 assert(ac4_metal_copy_depth(16,8,0,6,20)==2);
 assert(ac4_metal_copy_depth(8,8,8,0,9)==0);
 assert(ac4_metal_copy_depth(8,8,0,8,1)==0);
 assert(ac4_metal_copy_depth(8,8,3,0,3)==0);
 /* phase130 empty copy box = 0, not full resource;
  * normal box / no box exact prior. */
 assert(ac4_metal_copy_extent(1,10,110,640)==100);
 assert(ac4_metal_copy_extent(1,10,10,640)==0);
 assert(ac4_metal_copy_extent(1,110,10,640)==0);
 assert(ac4_metal_copy_extent(0,0,0,640)==640);
 /* phase131 resolve dst mip/slice range: in-range
  * exact prior; mip/slice at/past count skipped. */
 assert(ac4_metal_resolve_range_ok(0,1,0,1));
 assert(ac4_metal_resolve_range_ok(2,4,5,6));
 assert(!ac4_metal_resolve_range_ok(4,4,0,1));
 assert(!ac4_metal_resolve_range_ok(0,4,6,6));
 assert(!ac4_metal_resolve_range_ok(0,0,0,1));
 /* phase132 update bytesPerImage guest-bound: full
  * pitch*h data exact prior; tight last row
  * (pitch*(h-1)+row) no longer overstates the image
  * past the staging/guest allocation. */
 assert(ac4_metal_update_image_bytes(2560,360,2560ull*360)==2560ull*360);
 assert(ac4_metal_update_image_bytes(2560,360,2560ull*359+2560)==2560ull*360);
 assert(ac4_metal_update_image_bytes(4096,360,4096ull*359+2560)==4096ull*359+2560);
 assert(ac4_metal_update_image_bytes(4096,1,2560)==2560);
 /* phase133 tex-init bytesPerImage guest-bound: caller
  * bytes = tight span pitch*(rows-1)+row; declared
  * slice_pitch/pitch*mh clamped to it, declared <=
  * guest (full/ASTC/downsample) exact prior. */
 assert(ac4_metal_init_image_bytes(4096ull*360,4096ull*359+2560)==4096ull*359+2560);
 assert(ac4_metal_init_image_bytes(4096ull*359+2560,4096ull*360)==4096ull*359+2560);
 assert(ac4_metal_init_image_bytes(4096,4096)==4096);
 assert(ac4_metal_init_image_bytes(640ull*360*4,640ull*360*4)==640ull*360*4);
 assert(ac4_metal_init_image_bytes(100,1000)==100);
 /* phase134 readback mip/slice range (reuses phase131
  * helper): guest desc 10 mips but MTL holds 7 after
  * mip-drop, sub mip9 rejected; cube slice5 ok, 6 no;
  * in-range exact prior. */
 assert(!ac4_metal_resolve_range_ok(9,7,0,1));
 assert(ac4_metal_resolve_range_ok(6,7,5,6));
 assert(!ac4_metal_resolve_range_ok(0,7,6,6));
 assert(ac4_metal_resolve_range_ok(0,1,0,1));
 /* phase135 mip dim: in-range exact prior; guest
  * mip_levels raw can decode mip>=32 (uint32 shift UB
  * in update/Map before range check) = 1. */
 assert(ac4_metal_mip_dim(640,0)==640);
 assert(ac4_metal_mip_dim(640,1)==320);
 assert(ac4_metal_mip_dim(641,9)==1);
 assert(ac4_metal_mip_dim(16384,14)==1);
 assert(ac4_metal_mip_dim(640,31)==1);
 assert(ac4_metal_mip_dim(640,32)==1);
 assert(ac4_metal_mip_dim(0xffffffffu,100)==1);
 assert(ac4_metal_mip_dim(0,0)==1);
 /* phase136 chain bytes: raw guest mip_levels>32 was
  * shift UB + near-unbounded loop in the create budget
  * estimate; count clamps to 32, in-range exact prior
  * (existing 1024/11 asserts below unchanged). */
 assert(ac4_metal_tex_chain_bytes(640,360,33,1,1,4)==
        ac4_metal_tex_chain_bytes(640,360,32,1,1,4));
 assert(ac4_metal_tex_chain_bytes(640,360,0xffffffffu,1,1,4)==
        ac4_metal_tex_chain_bytes(640,360,32,1,1,4));
 assert(ac4_metal_astc_tex_bytes(640,360,0xffffffffu,1,6)==
        ac4_metal_astc_tex_bytes(640,360,32,1,6));
 assert(ac4_metal_tex3d_chain_bytes(64,64,64,0xffffffffu,4)==
        ac4_metal_tex3d_chain_bytes(64,64,64,32,4));
 /* phase137 ASTC validate raw guest geometry: in-range
  * tight 64x64/6x6 chain exact (1936+576+144); product
  * wrap (mips=2^31+1 x slices=2 == nsubs2 in uint32)
  * rejected instead of reading subs OOB; w=2^32-1 row
  * no longer wraps to a tiny valid sub. */
 { static unsigned char a0[1936],a1[576],a2[144];
   Ac4TexSubInit subs[3]={{a0,sizeof a0,176,1936},
     {a1,sizeof a1,96,576},{a2,sizeof a2,48,144}};
   uint64_t vb=0;
   assert(ac4_metal_astc_validate_subs(AC4_MTL_ASTC_6x6,
       64,64,3,1,subs,3,&vb)==1&&vb==2656);
   assert(ac4_metal_astc_validate_subs(AC4_MTL_ASTC_6x6,
       64,64,0x80000001u,2,subs,2,&vb)==0&&vb==0);
   { Ac4TexSubInit tiny[1]={{a0,0,0,0}};
     assert(ac4_metal_astc_validate_subs(AC4_MTL_ASTC_6x6,
         0xffffffffu,64,1,1,tiny,1,&vb)==0); } }
 /* phase138 bind count: in-range exact, tail past the
  * slot table dropped at entry, slot at/past cap = 0
  * (CB14/SRV64/sampler16/UAV64/VB16 as replay caps). */
 assert(ac4_metal_bind_count(0,14,14)==14);
 assert(ac4_metal_bind_count(10,4,14)==4);
 assert(ac4_metal_bind_count(10,0xffffffffu,14)==4);
 assert(ac4_metal_bind_count(14,4,14)==0);
 assert(ac4_metal_bind_count(0xffffffffu,4,64)==0);
 assert(ac4_metal_bind_count(60,64,64)==4);
 assert(ac4_metal_bind_count(15,16,16)==1);
 assert(ac4_metal_bind_count(0,0,16)==0);
 /* phase139 span: wrap counts stay huge in 64-bit,
  * in-range exact, end-of-guest boundary exact. */
 assert(ac4_metal_span_bytes(16,24)==384);
 assert(ac4_metal_span_bytes(0x20000000u,24)==12884901888ull);
 assert(ac4_metal_span_bytes(0x10000000u,16)==4294967296ull);
 assert(ac4_metal_span_bytes(0x40000000u,4)==4294967296ull);
 assert(ac4_metal_guest_span_ok(0x1000,384,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1e80,384,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1e81,384,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0,0,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1000,
     ac4_metal_span_bytes(0x20000000u,24),0x80000000ull)==0);
 /* phase140 BSTR len: normal exact, wrap rejected. */
 assert(ac4_metal_bstr_len_ok(0,0x2000)==1);
 assert(ac4_metal_bstr_len_ok(100,0x2000)==1);
 assert(ac4_metal_bstr_len_ok(0x0ffd,0x2000)==1);
 assert(ac4_metal_bstr_len_ok(0x0ffe,0x2000)==0);
 assert(ac4_metal_bstr_len_ok(0x80000000u,0x80000000ull)==0);
 assert(ac4_metal_bstr_len_ok(0xffffffffu,0x80000000ull)==0);
 /* phase141 DI capped span: normal exact, struct at
  * guest end rejected, cap boundary exact both. */
 assert(ac4_metal_capped_span_ok(0x1000,0x208,0x208,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1df8,0x208,0x208,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1df9,0x208,0x208,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1fe0,0x208,0x208,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1dbc,0x244,0x244,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1dbd,0x244,0x244,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1fd8,0x244,0x244,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1fe0,32,0x208,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1000,0xffffffffu,0x208,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0,0x208,0x208,0x2000)==0);
 /* phase142 user32 field spans: SPI 20B, display
  * dev+164 (168B), monitor 40B; guest-end heads
  * that passed the old 4B check now rejected. */
 assert(ac4_metal_capped_span_ok(0x1fec,340,20,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1fed,340,20,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1ffc,340,20,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1f58,424,168,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1f59,424,168,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1ffc,424,168,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1fd8,104,40,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1fd9,104,40,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1ffc,104,40,0x2000)==0);
 /* phase143 Bink end-flag span204: exact fit ok,
  * one past and 20B-head-at-guest-end rejected. */
 assert(ac4_metal_capped_span_ok(0x1f34,256,204,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1f35,256,204,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1fec,256,204,0x2000)==0);
 /* phase144 ID3DBlob this fields: +4 needs 8B span,
  * +8 needs 12B; exact fit ok, guest-end rejected. */
 assert(ac4_metal_capped_span_ok(0x1ff8,64,8,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1ff9,64,8,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1ff4,64,12,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1ff5,64,12,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1ffc,64,12,0x2000)==0);
 /* phase145 DI this fields: +4/+8/+12/+20 need
  * 8/12/16/24B spans; exact fit ok, past rejected. */
 assert(ac4_metal_capped_span_ok(0x1ff8,64,8,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1ff9,64,8,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1ff4,64,12,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1ff0,64,16,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1fe8,64,24,0x2000)==1);
 assert(ac4_metal_capped_span_ok(0x1fe9,64,24,0x2000)==0);
 assert(ac4_metal_capped_span_ok(0x1ffc,64,24,0x2000)==0);
 /* phase146 offset-wrap: gok(ptr+off,4) wraps for
  * ptr near 2^32 (0xfffffffcu+16=12 passes head check,
  * reads/writes low guest); span form gok(ptr,off+4)
  * rejects. Audio mask +20/24, DI refcount +16/20,
  * hints +8/12 +12/16, vm +0x40/0x44. */
 assert(ac4_metal_guest_span_ok(0x1fe8,24,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1fe9,24,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1fec,20,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1fed,20,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0xfffffffcu,20,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0xfffffff0u,24,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1fbc,0x44,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1fbd,0x44,0x2000)==0);
 /* phase147 indexed offset-wrap: remaining
  * gok(base+idx*elem,elem) sites (vt/esp/info/fd_set,
  * wstr/handles/uav-counts/name) now span form
  * gok(base,idx*elem+elem); wrap base rejected,
  * exact-fit last element ok. */
 assert(ac4_metal_guest_span_ok(0x1fe0,32,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1fe1,32,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0xfffffff0u,32,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1f00,256,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0xffffff00u,256,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1fe2,30,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1fe3,30,0x2000)==0);
 /* phase148 Bink plane span: pitch*(h-1)+w fits
  * guest; near-end/huge-pitch/negative rejected. */
 assert(ac4_metal_plane_span_ok(0x1000,640,640,4,0x2000)==1);
 assert(ac4_metal_plane_span_ok(0x1f00,640,640,4,0x2000)==0);
 assert(ac4_metal_plane_span_ok(0x100,0x7fffffff,640,720,0x20000000)==0);
 assert(ac4_metal_plane_span_ok(0x100,-640,640,4,0x2000)==0);
 assert(ac4_metal_plane_span_ok(0x100,320,640,4,0x2000)==0);
 assert(ac4_metal_plane_span_ok(0,640,640,4,0x2000)==0);
 assert(ac4_metal_plane_span_ok(0x1d80,640,640,1,0x2000)==1);
 /* phase149 string-helper wrap: byte i fits iff span
  * i+1 fits, wide char i iff span 2*i+2 fits; wrap
  * base 0xfffffff0/0xffffffff rejected, exact-fit ok. */
 assert(ac4_metal_guest_span_ok(0x1ff0,16,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1ff0,17,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0xfffffff0u,16,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0xffffffffu,2,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1ffe,2,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1fff,2,0x2000)==0);
 /* phase149 tex-init pitch span: 64-bit, huge pitch no
  * longer wraps small; pitch<row/empty invalid. */
 assert(ac4_metal_pitch_span(640,640,4)==2560);
 assert(ac4_metal_pitch_span(1024,640,4)==3712);
 assert(ac4_metal_pitch_span(0x40000001u,16,5)>0xffffffffull);
 assert(ac4_metal_pitch_span(320,640,4)==0);
 assert(ac4_metal_pitch_span(640,0,4)==0);
 assert(ac4_metal_pitch_span(640,640,0)==0);
 assert(ac4_metal_pitch_span(640,640,1)==640);
 /* phase151 remaining indexed guest_ok/gok sites now
  * span form: elem i fits iff span elem*i+elem fits;
  * wrap base rejected, exact-fit last elem ok. */
 assert(ac4_metal_guest_span_ok(0x1ff0,4ull*3+4,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1ff0,4ull*4+4,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0xfffffffcU,4,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1fe8,24ull*0+24,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0xfffffff0U,24,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1ffe,2ull*0+2,0x2000)==1);
 /* phase153 indexed arg-array gok sites (cam37/pix45
  * ctx snapshot, VB strides, DXGI residency) span
  * form: wrap base 0xfffffff8 elem1 (old check wrapped
  * to 16/24) rejected, exact-fit last elem ok. */
 assert(ac4_metal_guest_span_ok(0x1ff8,4ull*1+4,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1ff8,4ull*2+4,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0xfffffff8u,4ull*1+4,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1fe0,24ull*0+24,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0xfffffff8u,24ull*1+24,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1ff0,16ull*0+16,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0xfffffff0u,16ull*1+16,0x2000)==0);
 /* phase154 kernel32 out/alloc writes: FormatMessage
  * buf span 4, drive-strings span 5, alloc-fail 0
  * rejected for rec 0x50 / ctx 0x2cc / ptrs 8. */
 assert(ac4_metal_guest_span_ok(0x1ffc,4,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1ffd,4,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x1ffb,5,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x1ffc,5,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0,0x50,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0,0x2cc,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0,8,0x2000)==0);
 /* phase155 vtable alloc-fail: null vtable rejected
  * for every fill span; exact-fit spans ok. */
 assert(ac4_metal_guest_span_ok(0,48*4,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0,128*4,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0,5*4,0x2000)==0);
 assert(ac4_metal_guest_span_ok(0x2000-48*4,48*4,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x2000-128*4,128*4,0x2000)==1);
 assert(ac4_metal_guest_span_ok(0x2000-128*4+4,128*4,0x2000)==0);
 /* phase156 ini name-list cap clamp (WCHARs) */
 assert(ac4_metal_wchar_cap(0x1000,100,0x2000)==100);
 assert(ac4_metal_wchar_cap(0x1ff0,100,0x2000)==8);
 assert(ac4_metal_wchar_cap(0x1ffe,100,0x2000)==1);
 assert(ac4_metal_wchar_cap(0x2000,100,0x2000)==0);
 assert(ac4_metal_wchar_cap(0,100,0x2000)==0);
 assert(ac4_metal_wchar_cap(0x1000,0xffffffffu,0x2000)==0x800);
 /* phase157 Uplay list publish gate: empty list needs
  * only the struct, non-empty also needs items. */
 assert(ac4_metal_list_ok(0,0x1000,0)==1);
 assert(ac4_metal_list_ok(1,0x1000,0x1100)==1);
 assert(ac4_metal_list_ok(2,0x1000,0x1100)==1);
 assert(ac4_metal_list_ok(1,0x1000,0)==0);
 assert(ac4_metal_list_ok(0,0,0x1100)==0);
 assert(ac4_metal_list_ok(1,0,0)==0);
 /* phase158 complete-struct publish gate. */
 assert(ac4_metal_all_ok(1,2,3,4)==1);
 assert(ac4_metal_all_ok(0,2,3,4)==0);
 assert(ac4_metal_all_ok(1,0,3,4)==0);
 assert(ac4_metal_all_ok(1,2,0,4)==0);
 assert(ac4_metal_all_ok(1,2,3,0)==0);
 /* phase159 blob publish gate. */
 assert(ac4_metal_blob_ok(100,200,300)==1);
 assert(ac4_metal_blob_ok(0,0,300)==1);
 assert(ac4_metal_blob_ok(100,0,300)==0);
 assert(ac4_metal_blob_ok(100,200,0)==0);
 /* phase160 capped struct span gate (8KB guest). */
 assert(ac4_metal_capped_struct_ok(0x1000,8192,424,424)==1);
 assert(ac4_metal_capped_struct_ok(8192-424,8192,424,424)==1);
 assert(ac4_metal_capped_struct_ok(8192-100,8192,424,424)==0);
 assert(ac4_metal_capped_struct_ok(8192-100,8192,100,424)==1);
 assert(ac4_metal_capped_struct_ok(8192-104,8192,9999,104)==1);
 assert(ac4_metal_capped_struct_ok(0,8192,424,424)==0);
 /* phase161 COM publish gate: out must fit and the
  * object must exist; either failure is not S_OK. */
 assert(ac4_metal_com_publish_ok(1,0x1000)==1);
 assert(ac4_metal_com_publish_ok(0,0x1000)==0);
 assert(ac4_metal_com_publish_ok(1,0)==0);
 /* phase162 gfx publish: optional NULL ok, truncated
  * non-NULL not ok, requested object must exist. */
 assert(ac4_metal_optional_out_ok(0,0)==1);
 assert(ac4_metal_optional_out_ok(0x1000,1)==1);
 assert(ac4_metal_optional_out_ok(0x1000,0)==0);
 assert(ac4_metal_optional_publish_ok(0,0,0)==1);
 assert(ac4_metal_optional_publish_ok(0x1000,1,0x2000)==1);
 assert(ac4_metal_optional_publish_ok(0x1000,1,0)==0);
 assert(ac4_metal_optional_publish_ok(0x1000,0,0x2000)==0);
 assert(ac4_metal_com_publish_ok(0,0)==0);
 /* phase163 fixed-string/info out gate. */
 assert(ac4_metal_wstr_out_bytes(11)==24);
 assert(ac4_metal_wstr_out_bytes(0)==2);
 assert(ac4_metal_wstr_out_bytes(0xffffffffu)==0x200000000ull);
 assert(ac4_metal_info_out_ok(0x1000,16,1,0x2000,1)==1);
 assert(ac4_metal_info_out_ok(0,0,0,0,0)==1);
 assert(ac4_metal_info_out_ok(0,16,0,0,0)==0);
 assert(ac4_metal_info_out_ok(0x1000,16,0,0,0)==0);
 assert(ac4_metal_info_out_ok(0x1000,16,1,0x2000,0)==0);
 /* phase164 required-out success gate. */
 assert(ac4_metal_required_outs_ok(1,1)==1);
 assert(ac4_metal_required_outs_ok(1,0)==0);
 assert(ac4_metal_required_outs_ok(0,1)==0);
 assert(ac4_metal_required_outs_ok(0,0)==0);
 /* phase165 second-out gate (Steam/audio). */
 assert(ac4_metal_second_out_ok(0,0)==1);
 assert(ac4_metal_second_out_ok(0,1)==1);
 assert(ac4_metal_second_out_ok(1,1)==1);
 assert(ac4_metal_second_out_ok(1,0)==0);
 /* phase166 kernel32 required-outs gate. */
 assert(ac4_metal_required_outs4_ok(1,1,1,1)==1);
 assert(ac4_metal_required_outs4_ok(0,1,1,1)==0);
 assert(ac4_metal_required_outs4_ok(1,0,1,1)==0);
 assert(ac4_metal_required_outs4_ok(1,1,0,1)==0);
 assert(ac4_metal_required_outs4_ok(1,1,1,0)==0);
 assert(ac4_metal_required_outs4_ok(0,0,0,0)==0);
 /* phase167 kernel32 string-out span bytes. */
 assert(ac4_metal_str_out_bytes(12,0)==12);
 assert(ac4_metal_str_out_bytes(12,1)==24);
 assert(ac4_metal_str_out_bytes(0,1)==0);
 assert(ac4_metal_str_out_bytes(0xffffffffu,1)==0x1fffffffeull);
 /* phase168 remaining string-out success gate. */
 assert(ac4_metal_str_out_ok(12,12,0,1)==1);
 assert(ac4_metal_str_out_ok(12,12,1,0)==0);
 assert(ac4_metal_str_out_ok(11,12,0,1)==0);
 assert(ac4_metal_str_out_ok(0,1,0,0)==0);
 /* phase169 profile string copied chars / guest fit. */
 assert(ac4_metal_profile_str_chars(16,5)==5);
 assert(ac4_metal_profile_str_chars(4,5)==3);
 assert(ac4_metal_profile_str_chars(1,5)==0);
 assert(ac4_metal_profile_str_chars(0,5)==5);
 assert(ac4_metal_profile_str_ok(0x1000,16,1)==1);
 assert(ac4_metal_profile_str_ok(0x1000,16,0)==0);
 assert(ac4_metal_profile_str_ok(0,16,0)==1);
 assert(ac4_metal_profile_str_ok(0x1000,0,0)==1);
 /* phase170 getnameinfo string-out cap/guest fit. */
 assert(ac4_metal_nameinfo_str_ok(0x1000,16,7,8192)==1);
 assert(ac4_metal_nameinfo_str_ok(0x1000,8,7,8192)==1);
 assert(ac4_metal_nameinfo_str_ok(0x1000,7,7,8192)==0);
 assert(ac4_metal_nameinfo_str_ok(8184,16,7,8192)==1);
 assert(ac4_metal_nameinfo_str_ok(8185,16,7,8192)==0);
 assert(ac4_metal_nameinfo_str_ok(0,0,7,8192)==1);
 assert(ac4_metal_nameinfo_str_ok(0,16,7,8192)==0);
 assert(ac4_metal_nameinfo_str_ok(0x1000,0,7,8192)==1);
 /* phase171 find-data required-out fit (318B). */
 assert(ac4_metal_find_data_ok(0x1000,8192)==1);
 assert(ac4_metal_find_data_ok(8192-318,8192)==1);
 assert(ac4_metal_find_data_ok(8192-317,8192)==0);
 assert(ac4_metal_find_data_ok(0,8192)==0);
 assert(ac4_metal_find_data_ok(0xffffff00u,8192)==0);
 /* phase172 LCMapStringW/GetStringTypeW wide span. */
 assert(ac4_metal_wide_span_ok(0x1000,16,8192)==1);
 assert(ac4_metal_wide_span_ok(8192-32,16,8192)==1);
 assert(ac4_metal_wide_span_ok(8192-31,16,8192)==0);
 assert(ac4_metal_wide_span_ok(0,16,8192)==0);
 assert(ac4_metal_wide_span_ok(0x1000,0xffffffffu,8192)==0);
 assert(ac4_metal_wide_span_ok(0xfffffff0u,16,8192)==0);
 /* phase173 HeapQueryInformation required out. */
 assert(ac4_metal_heap_query_ok(0,0x1000,4,0,8192)==1);
 assert(ac4_metal_heap_query_ok(0,8192-4,4,8192-4,8192)==1);
 assert(ac4_metal_heap_query_ok(1,0x1000,4,0,8192)==0);
 assert(ac4_metal_heap_query_ok(0,0,4,0x1000,8192)==0);
 assert(ac4_metal_heap_query_ok(0,0x1000,3,0x1000,8192)==0);
 assert(ac4_metal_heap_query_ok(0,8192-3,4,0,8192)==0);
 assert(ac4_metal_heap_query_ok(0,0x1000,4,8192-3,8192)==0);
 assert(ac4_metal_heap_query_insufficient(0,0,0,0x1000,8192)==1);
 assert(ac4_metal_heap_query_insufficient(0,0x1000,3,0x1000,8192)==1);
 assert(ac4_metal_heap_query_insufficient(0,8192-3,4,0x1000,8192)==0);
 assert(ac4_metal_heap_query_insufficient(1,0,0,0x1000,8192)==0);
 /* phase174 HeapSetInformation guest bound. */
 assert(ac4_metal_heap_set_ok(0,0x1000,4,2,8192)==1);
 assert(ac4_metal_heap_set_ok(0,8192-4,4,0,8192)==1);
 assert(ac4_metal_heap_set_ok(1,0,0,0,8192)==1);
 assert(ac4_metal_heap_set_ok(0,0,4,2,8192)==0);
 assert(ac4_metal_heap_set_ok(0,0x1000,3,2,8192)==0);
 assert(ac4_metal_heap_set_ok(0,8192-3,4,2,8192)==0);
 assert(ac4_metal_heap_set_ok(0,0x1000,4,3,8192)==0);
 assert(ac4_metal_heap_set_ok(1,0x1000,4,0,8192)==0);
 assert(ac4_metal_heap_set_ok(2,0,0,0,8192)==0);
 /* phase175 affinity mask vs system 0x3f. */
 assert(ac4_metal_affinity_mask_ok(0x3f,0x3f)==1);
 assert(ac4_metal_affinity_mask_ok(0x01,0x3f)==1);
 assert(ac4_metal_affinity_mask_ok(0x20,0x3f)==1);
 assert(ac4_metal_affinity_mask_ok(0,0x3f)==0);
 assert(ac4_metal_affinity_mask_ok(0x40,0x3f)==0);
 assert(ac4_metal_affinity_mask_ok(0x7f,0x3f)==0);
 assert(ac4_metal_affinity_mask_ok(0xffffffffu,0x3f)==0);
 /* phase176 thread priority: only -15,-2..2,15 valid. */
 assert(ac4_metal_thread_priority_ok(-15)==1);
 assert(ac4_metal_thread_priority_ok(-2)==1);
 assert(ac4_metal_thread_priority_ok(-1)==1);
 assert(ac4_metal_thread_priority_ok(0)==1);
 assert(ac4_metal_thread_priority_ok(1)==1);
 assert(ac4_metal_thread_priority_ok(2)==1);
 assert(ac4_metal_thread_priority_ok(15)==1);
 assert(ac4_metal_thread_priority_ok(-16)==0);
 assert(ac4_metal_thread_priority_ok(-14)==0);
 assert(ac4_metal_thread_priority_ok(-3)==0);
 assert(ac4_metal_thread_priority_ok(3)==0);
 assert(ac4_metal_thread_priority_ok(14)==0);
 assert(ac4_metal_thread_priority_ok(16)==0);
 /* phase177 priority class: one class, optional bg. */
 assert(ac4_metal_priority_class_ok(0x40)==1);
 assert(ac4_metal_priority_class_ok(0x4000)==1);
 assert(ac4_metal_priority_class_ok(0x20)==1);
 assert(ac4_metal_priority_class_ok(0x8000)==1);
 assert(ac4_metal_priority_class_ok(0x80)==1);
 assert(ac4_metal_priority_class_ok(0x100)==1);
 assert(ac4_metal_priority_class_ok(0x100000)==1);
 assert(ac4_metal_priority_class_ok(0x200000)==1);
 assert(ac4_metal_priority_class_ok(0x100020)==1);
 assert(ac4_metal_priority_class_ok(0)==0);
 assert(ac4_metal_priority_class_ok(0x60)==0);
 assert(ac4_metal_priority_class_ok(0x300000)==0);
 assert(ac4_metal_priority_class_ok(0xffffffffu)==0);
 /* phase178 std handle: only -10/-11/-12. */
 assert(ac4_metal_std_handle_ok(-10)==1);
 assert(ac4_metal_std_handle_ok(-11)==1);
 assert(ac4_metal_std_handle_ok(-12)==1);
 assert(ac4_metal_std_handle_ok(0)==0);
 assert(ac4_metal_std_handle_ok(-9)==0);
 assert(ac4_metal_std_handle_ok(-13)==0);
 assert(ac4_metal_std_handle_ok(10)==0);
 /* phase179 file attrs: INVALID_FILE_ATTRIBUTES fails. */
 assert(ac4_metal_file_attrs_ok(0x80)==1);
 assert(ac4_metal_file_attrs_ok(0x10)==1);
 assert(ac4_metal_file_attrs_ok(0x01)==1);
 assert(ac4_metal_file_attrs_ok(0xffffffffu)==0);
 /* phase180 filetime ptrs: NULL legal, non-NULL
  * must fit (fit_mask bit per pointer). */
 assert(ac4_metal_filetime_ptrs_ok(0,0,0,0)==1);
 assert(ac4_metal_filetime_ptrs_ok(0x1000,0,0,1)==1);
 assert(ac4_metal_filetime_ptrs_ok(0x1000,0,0,0)==0);
 assert(ac4_metal_filetime_ptrs_ok(0,0x1000,0x2000,6)==1);
 assert(ac4_metal_filetime_ptrs_ok(0,0x1000,0x2000,2)==0);
 assert(ac4_metal_filetime_ptrs_ok(0x1000,0x2000,0x3000,7)==1);
 assert(ac4_metal_filetime_ptrs_ok(0x1000,0x2000,0x3000,5)==0);
 /* phase181 env name: readable, non-empty, no '='. */
 assert(ac4_metal_env_name_ok(1,4,0)==1);
 assert(ac4_metal_env_name_ok(1,1,0)==1);
 assert(ac4_metal_env_name_ok(0,4,0)==0);
 assert(ac4_metal_env_name_ok(1,0,0)==0);
 assert(ac4_metal_env_name_ok(1,3,1)==0);
 assert(ac4_metal_env_name_ok(0,0,1)==0);
 /* phase182 thread boost: pseudo/thread only. */
 assert(ac4_metal_thread_boost_ok(1,0)==1);
 assert(ac4_metal_thread_boost_ok(0,1)==1);
 assert(ac4_metal_thread_boost_ok(1,1)==1);
 assert(ac4_metal_thread_boost_ok(0,0)==0);
 /* phase183 wow64: pseudo process + fitting out. */
 assert(ac4_metal_wow64_process_ok(1,1)==1);
 assert(ac4_metal_wow64_process_ok(1,0)==0);
 assert(ac4_metal_wow64_process_ok(0,1)==0);
 assert(ac4_metal_wow64_process_ok(0,0)==0);
 /* phase184 thread setters: pseudo/thread only. */
 assert(ac4_metal_thread_setter_ok(1,0)==1);
 assert(ac4_metal_thread_setter_ok(0,1)==1);
 assert(ac4_metal_thread_setter_ok(1,1)==1);
 assert(ac4_metal_thread_setter_ok(0,0)==0);
 /* phase185 process affinity/priority: pseudo only. */
 assert(ac4_metal_process_handle_ok(1)==1);
 assert(ac4_metal_process_handle_ok(0)==0);
 /* phase186 drive type: null/readable fixed, else unknown. */
 assert(ac4_metal_drive_type(1,0)==3);
 assert(ac4_metal_drive_type(0,1)==3);
 assert(ac4_metal_drive_type(1,1)==3);
 assert(ac4_metal_drive_type(0,0)==0);
 /* phase187 console flush: std-in only. */
 assert(ac4_metal_console_flush_ok(1)==1);
 assert(ac4_metal_console_flush_ok(0)==0);
 /* phase188 write console: out/err + fits + reserved null. */
 assert(ac4_metal_write_console_ok(1,1,1)==1);
 assert(ac4_metal_write_console_ok(0,1,1)==0);
 assert(ac4_metal_write_console_ok(1,0,1)==0);
 assert(ac4_metal_write_console_ok(1,1,0)==0);
 /* phase189 memory status: fits + dwLength>=32. */
 assert(ac4_metal_memory_status_ok(1,32)==1);
 assert(ac4_metal_memory_status_ok(1,64)==1);
 assert(ac4_metal_memory_status_ok(1,31)==0);
 assert(ac4_metal_memory_status_ok(0,32)==0);
 /* phase190 enum locales: cb + valid flags + alloc. */
 assert(ac4_metal_enum_locales_ok(1,1,1)==1);
 assert(ac4_metal_enum_locales_ok(1,5,1)==1);
 assert(ac4_metal_enum_locales_ok(0,1,1)==0);
 assert(ac4_metal_enum_locales_ok(1,0,1)==0);
 assert(ac4_metal_enum_locales_ok(1,8,1)==0);
 assert(ac4_metal_enum_locales_ok(1,1,0)==0);
 /* phase191 free env strings: valid block only. */
 assert(ac4_metal_free_env_strings_ok(1)==1);
 assert(ac4_metal_free_env_strings_ok(0)==0);
 /* phase192 event source: issued handle only. */
 assert(ac4_metal_event_source_ok(0x70002u)==1);
 assert(ac4_metal_event_source_ok(0)==0);
 assert(ac4_metal_event_source_ok(0x70003u)==0);
 /* phase193 processor feature: implemented x86 only. */
 assert(ac4_metal_processor_feature_ok(6)==1);
 assert(ac4_metal_processor_feature_ok(10)==1);
 assert(ac4_metal_processor_feature_ok(13)==1);
 assert(ac4_metal_processor_feature_ok(36)==1);
 assert(ac4_metal_processor_feature_ok(38)==1);
 assert(ac4_metal_processor_feature_ok(0)==0);
 assert(ac4_metal_processor_feature_ok(7)==0);
 assert(ac4_metal_processor_feature_ok(17)==0);
 assert(ac4_metal_processor_feature_ok(19)==0);
 assert(ac4_metal_processor_feature_ok(39)==0);
 assert(ac4_metal_processor_feature_ok(40)==0);
 assert(ac4_metal_processor_feature_ok(999)==0);
 /* phase194 realloc BSTR: out+src fit, size bounded. */
 assert(ac4_metal_realloc_bstr_ok(1,1,1,10,8192)==1);
 assert(ac4_metal_realloc_bstr_ok(1,0,0,10,8192)==1);
 assert(ac4_metal_realloc_bstr_ok(1,1,0,0,8192)==1);
 assert(ac4_metal_realloc_bstr_ok(0,1,1,10,8192)==0);
 assert(ac4_metal_realloc_bstr_ok(1,1,0,10,8192)==0);
 assert(ac4_metal_realloc_bstr_ok(1,0,0,4093,8192)==1);
 assert(ac4_metal_realloc_bstr_ok(1,0,0,4094,8192)==0);
 assert(ac4_metal_realloc_bstr_ok(1,0,0,0xffffffffu,8192)==0);
 /* phase195 free BSTR: NULL/<4 no-op, else free bstr-4. */
 assert(ac4_metal_free_bstr_ok(0)==0);
 assert(ac4_metal_free_bstr_ok(3)==0);
 assert(ac4_metal_free_bstr_ok(4)==1);
 assert(ac4_metal_free_bstr_ok(0x10004)==1);
 /* phase196 monitor: DEFAULTTONULL+non-window=NULL. */
 assert(ac4_metal_monitor_from_window_ok(1,0)==1);
 assert(ac4_metal_monitor_from_window_ok(0,0)==0);
 assert(ac4_metal_monitor_from_window_ok(0,1)==1);
 assert(ac4_metal_monitor_from_window_ok(0,2)==1);
 /* phase213 monitor flags: past NEAREST(2) rejected
  * even for a real window. */
 assert(ac4_metal_monitor_from_window_ok(1,3)==0);
 assert(ac4_metal_monitor_from_window_ok(0,99)==0);
 assert(ac4_metal_monitor_from_window_ok(1,2)==1);
 /* phase197 monitor info: only issued 0x50001 ok. */
 assert(ac4_metal_monitor_info_ok(0x50001u)==1);
 assert(ac4_metal_monitor_info_ok(0)==0);
 assert(ac4_metal_monitor_info_ok(0x50002u)==0);
 assert(ac4_metal_monitor_info_ok(0xffffffffu)==0);
 /* phase198 device notify: issued 0x40005 step4 only. */
 assert(ac4_metal_device_notify_handle_ok(0x40005u,0x40009u)==1);
 assert(ac4_metal_device_notify_handle_ok(0x40001u,0x40009u)==0);
 assert(ac4_metal_device_notify_handle_ok(0x40006u,0x40009u)==0);
 assert(ac4_metal_device_notify_handle_ok(0x40009u,0x40009u)==0);
 assert(ac4_metal_device_notify_handle_ok(0,0x40009u)==0);
 assert(ac4_metal_device_notify_handle_ok(0xffffffffu,0x40009u)==0);
 /* phase214 device notify register: real window +
  * fitting filter + flags subset of 0/1/4 only. */
 assert(ac4_metal_device_notify_register_ok(1,1,0)==1);
 assert(ac4_metal_device_notify_register_ok(1,1,4)==1);
 assert(ac4_metal_device_notify_register_ok(1,1,5)==1);
 assert(ac4_metal_device_notify_register_ok(0,1,0)==0);
 assert(ac4_metal_device_notify_register_ok(1,0,0)==0);
 assert(ac4_metal_device_notify_register_ok(1,1,2)==0);
 assert(ac4_metal_device_notify_register_ok(1,1,8)==0);
 assert(ac4_metal_device_notify_register_ok(1,1,0xffffffffu)==0);
 /* phase215 glGetString: documented string names only. */
 assert(ac4_metal_gl_string_name_ok(0x1f00u)==1);
 assert(ac4_metal_gl_string_name_ok(0x1f01u)==1);
 assert(ac4_metal_gl_string_name_ok(0x1f02u)==1);
 assert(ac4_metal_gl_string_name_ok(0x1f03u)==1);
 assert(ac4_metal_gl_string_name_ok(0x8b8cu)==1);
 assert(ac4_metal_gl_string_name_ok(0)==0);
 assert(ac4_metal_gl_string_name_ok(0x1f04u)==0);
 assert(ac4_metal_gl_string_name_ok(0xffffffffu)==0);
 /* phase216 cookie: readable url/name/data only. */
 assert(ac4_metal_cookie_ok(1,1,1)==1);
 assert(ac4_metal_cookie_ok(0,1,1)==0);
 assert(ac4_metal_cookie_ok(1,0,1)==0);
 assert(ac4_metal_cookie_ok(1,1,0)==0);
 assert(ac4_metal_cookie_ok(0,0,0)==0);
 /* phase217 async key: VK codes 0..255 only. */
 assert(ac4_metal_async_vk_ok(0)==1);
 assert(ac4_metal_async_vk_ok(0x1bu)==1);
 assert(ac4_metal_async_vk_ok(0xffu)==1);
 assert(ac4_metal_async_vk_ok(0x100u)==0);
 assert(ac4_metal_async_vk_ok(0x11bu)==0);
 assert(ac4_metal_async_vk_ok(0xffffffffu)==0);
 /* phase218 ShowWindow: SW_HIDE..FORCEMINIMIZE only. */
 assert(ac4_metal_show_window_cmd_ok(0)==1);
 assert(ac4_metal_show_window_cmd_ok(1)==1);
 assert(ac4_metal_show_window_cmd_ok(5)==1);
 assert(ac4_metal_show_window_cmd_ok(11)==1);
 assert(ac4_metal_show_window_cmd_ok(12)==0);
 assert(ac4_metal_show_window_cmd_ok(999)==0);
 assert(ac4_metal_show_window_cmd_ok(0xffffffffu)==0);
 /* phase221 EnumDisplayDevices: flags 0/1 only. */
 assert(ac4_metal_enum_display_flags_ok(0)==1);
 assert(ac4_metal_enum_display_flags_ok(1)==1);
 assert(ac4_metal_enum_display_flags_ok(2)==0);
 assert(ac4_metal_enum_display_flags_ok(999)==0);
 assert(ac4_metal_enum_display_flags_ok(0xffffffffu)==0);
 /* phase222 RegSetValueExA: REG_NONE..REG_QWORD only. */
 assert(ac4_metal_reg_value_type_ok(0)==1);
 assert(ac4_metal_reg_value_type_ok(1)==1);
 assert(ac4_metal_reg_value_type_ok(4)==1);
 assert(ac4_metal_reg_value_type_ok(11)==1);
 assert(ac4_metal_reg_value_type_ok(12)==0);
 assert(ac4_metal_reg_value_type_ok(999)==0);
 assert(ac4_metal_reg_value_type_ok(0xffffffffu)==0);
 /* phase223 GetUserObjectInformation: UOI 1..6 only. */
 assert(ac4_metal_user_object_index_ok(0)==0);
 assert(ac4_metal_user_object_index_ok(1)==1);
 assert(ac4_metal_user_object_index_ok(2)==1);
 assert(ac4_metal_user_object_index_ok(6)==1);
 assert(ac4_metal_user_object_index_ok(7)==0);
 assert(ac4_metal_user_object_index_ok(999)==0);
 assert(ac4_metal_user_object_index_ok(0xffffffffu)==0);
 /* phase224 ReportEventA: EVENTLOG types only. */
 assert(ac4_metal_report_event_type_ok(0)==1);
 assert(ac4_metal_report_event_type_ok(1)==1);
 assert(ac4_metal_report_event_type_ok(2)==1);
 assert(ac4_metal_report_event_type_ok(4)==1);
 assert(ac4_metal_report_event_type_ok(8)==1);
 assert(ac4_metal_report_event_type_ok(16)==1);
 assert(ac4_metal_report_event_type_ok(3)==0);
 assert(ac4_metal_report_event_type_ok(32)==0);
 assert(ac4_metal_report_event_type_ok(999)==0);
 assert(ac4_metal_report_event_type_ok(0xffffffffu)==0);
 /* phase225 SHGetSpecialFolderPathW: CSIDL only. */
 assert(ac4_metal_special_folder_csidl_ok(0)==1);
 assert(ac4_metal_special_folder_csidl_ok(5)==1);
 assert(ac4_metal_special_folder_csidl_ok(0x1a)==1);
 assert(ac4_metal_special_folder_csidl_ok(0x3d)==1);
 assert(ac4_metal_special_folder_csidl_ok(0x801a)==1);
 assert(ac4_metal_special_folder_csidl_ok(0xd83d)==1);
 assert(ac4_metal_special_folder_csidl_ok(0x3e)==0);
 assert(ac4_metal_special_folder_csidl_ok(999)==0);
 assert(ac4_metal_special_folder_csidl_ok(0x2005)==0);
 assert(ac4_metal_special_folder_csidl_ok(0x10000)==0);
 assert(ac4_metal_special_folder_csidl_ok(0xffffffffu)==0);
 /* phase226 PeekMessageA: PM_/PM_QS_ flags only. */
 assert(ac4_metal_peek_remove_msg_ok(0)==1);
 assert(ac4_metal_peek_remove_msg_ok(1)==1);
 assert(ac4_metal_peek_remove_msg_ok(3)==1);
 assert(ac4_metal_peek_remove_msg_ok(0x04070001u)==1);
 assert(ac4_metal_peek_remove_msg_ok(0x046f0003u)==1);
 assert(ac4_metal_peek_remove_msg_ok(4)==0);
 assert(ac4_metal_peek_remove_msg_ok(999)==0);
 assert(ac4_metal_peek_remove_msg_ok(0x00100001u)==0);
 assert(ac4_metal_peek_remove_msg_ok(0x00800000u)==0);
 assert(ac4_metal_peek_remove_msg_ok(0x80000001u)==0);
 assert(ac4_metal_peek_remove_msg_ok(0xffffffffu)==0);
 /* phase227 SystemParametersInfoA: SPIF_ flags only. */
 assert(ac4_metal_spi_winini_ok(0)==1);
 assert(ac4_metal_spi_winini_ok(1)==1);
 assert(ac4_metal_spi_winini_ok(2)==1);
 assert(ac4_metal_spi_winini_ok(3)==1);
 assert(ac4_metal_spi_winini_ok(4)==0);
 assert(ac4_metal_spi_winini_ok(7)==0);
 assert(ac4_metal_spi_winini_ok(999)==0);
 assert(ac4_metal_spi_winini_ok(0x10000)==0);
 assert(ac4_metal_spi_winini_ok(0x80000000u)==0);
 assert(ac4_metal_spi_winini_ok(0xffffffffu)==0);
 /* phase228 LoadImageA: documented LR_ flags only. */
 assert(ac4_metal_load_image_flags_ok(0)==1);
 assert(ac4_metal_load_image_flags_ok(1)==1);
 assert(ac4_metal_load_image_flags_ok(0x10)==1);
 assert(ac4_metal_load_image_flags_ok(0x40)==1);
 assert(ac4_metal_load_image_flags_ok(0x8000)==1);
 assert(ac4_metal_load_image_flags_ok(0xb0f1)==1);
 assert(ac4_metal_load_image_flags_ok(2)==0);
 assert(ac4_metal_load_image_flags_ok(4)==0);
 assert(ac4_metal_load_image_flags_ok(0x100)==0);
 assert(ac4_metal_load_image_flags_ok(0x4000)==0);
 assert(ac4_metal_load_image_flags_ok(0x10000)==0);
 assert(ac4_metal_load_image_flags_ok(0xffffffffu)==0);
 /* phase229 DontCare sig: first-draw identity separates
  * quad/scene passes on same RTs; blacklist never relearns. */
 assert(ac4_metal_dc_sig_mix(12345,0x35bcaa61u)==
        ac4_metal_dc_sig_mix(12345,0x35bcaa61u));
 assert(ac4_metal_dc_sig_mix(12345,0x35bcaa61u)!=
        ac4_metal_dc_sig_mix(12345,0xa9e2847bu));
 assert(ac4_metal_dc_sig_mix(12345,1)!=
        ac4_metal_dc_sig_mix(54321,1));
 assert(ac4_metal_dc_learn_ok(0)==1);
 assert(ac4_metal_dc_learn_ok(1)==0);
 /* phase231 top op by indices: summed per key, key0 never
  * wins, tie keeps first-seen, empty = 0/0/0. */
 { uint64_t k[6]={11,22,11,0,22,33};
   uint32_t n[6]={100,300,50,999999,10,310};
   uint64_t tk=0,ti=0;
   assert(ac4_metal_op_top(k,n,6,&tk,&ti)==2);
   assert(tk==22&&ti==310); /* tie 22 vs 33: first-seen */
   n[5]=310; k[5]=22; /* 22: 300+10+310=620, 3 draws */
   assert(ac4_metal_op_top(k,n,6,&tk,&ti)==3);
   assert(tk==22&&ti==620);
   assert(ac4_metal_op_top(k,n,0,&tk,&ti)==0);
   assert(tk==0&&ti==0);
   assert(ac4_metal_op_top(k,n,6,NULL,NULL)==3); }
 /* phase230 GetRawInputDeviceList: cbSize must be
  * sizeof(RAWINPUTDEVICELIST)=8 on 32-bit. */
 assert(ac4_metal_raw_input_list_ok(8)==1);
 assert(ac4_metal_raw_input_list_ok(0)==0);
 assert(ac4_metal_raw_input_list_ok(4)==0);
 assert(ac4_metal_raw_input_list_ok(16)==0);
 assert(ac4_metal_raw_input_list_ok(0xffffffffu)==0);
 /* phase233 SetPixelFormat ppfd: readable 40B descriptor,
  * nVersion 1 only; anything else leaves the slot unset. */
 assert(ac4_metal_pixel_format_desc_ok(1,40,1)==1);
 assert(ac4_metal_pixel_format_desc_ok(1,64,1)==1);
 assert(ac4_metal_pixel_format_desc_ok(0,40,1)==0);
 assert(ac4_metal_pixel_format_desc_ok(1,39,1)==0);
 assert(ac4_metal_pixel_format_desc_ok(1,40,0)==0);
 assert(ac4_metal_pixel_format_desc_ok(1,40,2)==0);
 /* phase235 ExtEscape: sizes non-negative, nonzero size
  * needs a readable buffer; zero sizes need none. */
 assert(ac4_metal_ext_escape_args_ok(0,0,0,0)==1);
 assert(ac4_metal_ext_escape_args_ok(16,1,32,1)==1);
 assert(ac4_metal_ext_escape_args_ok(16,0,0,0)==0);
 assert(ac4_metal_ext_escape_args_ok(0,0,32,0)==0);
 assert(ac4_metal_ext_escape_args_ok(-1,1,0,0)==0);
 assert(ac4_metal_ext_escape_args_ok(0,0,-1,1)==0);
 assert(ac4_metal_ext_escape_args_ok(-2147483647-1,0,0,0)==0);
 /* phase234 RegOpen/Create arg2: open ulOptions 0/8,
  * create Reserved 0 only. */
 assert(ac4_metal_reg_open_arg2_ok(0,0)==1);
 assert(ac4_metal_reg_open_arg2_ok(0,8)==1);
 assert(ac4_metal_reg_open_arg2_ok(0,1)==0);
 assert(ac4_metal_reg_open_arg2_ok(0,9)==0);
 assert(ac4_metal_reg_open_arg2_ok(0,0xffffffffu)==0);
 assert(ac4_metal_reg_open_arg2_ok(1,0)==1);
 assert(ac4_metal_reg_open_arg2_ok(1,8)==0);
 assert(ac4_metal_reg_open_arg2_ok(1,1)==0);
 assert(ac4_metal_reg_open_arg2_ok(1,0xffffffffu)==0);
 /* phase236 CreateSemaphore counts: initial>=0,
  * maximum>0, initial<=maximum only. */
 assert(ac4_metal_semaphore_counts_ok(0,1)==1);
 assert(ac4_metal_semaphore_counts_ok(1,1)==1);
 assert(ac4_metal_semaphore_counts_ok(0,2147483647)==1);
 assert(ac4_metal_semaphore_counts_ok(-1,1)==0);
 assert(ac4_metal_semaphore_counts_ok(0,0)==0);
 assert(ac4_metal_semaphore_counts_ok(0,-1)==0);
 assert(ac4_metal_semaphore_counts_ok(2,1)==0);
 assert(ac4_metal_semaphore_counts_ok(-2147483647-1,
        -2147483647-1)==0);
 /* phase237 ReleaseSemaphore (count,release,maximum):
  * release>0 and count+release<=maximum only. */
 assert(ac4_metal_semaphore_release_ok(0,1,1)==1);
 assert(ac4_metal_semaphore_release_ok(1,1,2)==1);
 assert(ac4_metal_semaphore_release_ok(0,2147483647,
        2147483647)==1);
 assert(ac4_metal_semaphore_release_ok(0,0,1)==0);
 assert(ac4_metal_semaphore_release_ok(0,-1,1)==0);
 assert(ac4_metal_semaphore_release_ok(1,1,1)==0);
 assert(ac4_metal_semaphore_release_ok(0,3,2)==0);
 assert(ac4_metal_semaphore_release_ok(2,2147483647,2)==0);
 assert(ac4_metal_semaphore_release_ok(-1,1,1)==0);
 assert(ac4_metal_semaphore_release_ok(0,1,0)==0);
 /* phase238 LockFileEx (flags,reserved): flags subset
  * of 1|2 and reserved==0 only. */
 assert(ac4_metal_lockfileex_args_ok(0,0)==1);
 assert(ac4_metal_lockfileex_args_ok(1,0)==1);
 assert(ac4_metal_lockfileex_args_ok(2,0)==1);
 assert(ac4_metal_lockfileex_args_ok(3,0)==1);
 assert(ac4_metal_lockfileex_args_ok(4,0)==0);
 assert(ac4_metal_lockfileex_args_ok(0xffffffffu,0)==0);
 assert(ac4_metal_lockfileex_args_ok(0,1)==0);
 assert(ac4_metal_lockfileex_args_ok(3,0xffffffffu)==0);
 /* phase239 TerminateProcess (handle): current-process
  * pseudo handle only. */
 assert(ac4_metal_terminate_process_ok(0xffffffffu)==1);
 assert(ac4_metal_terminate_process_ok(0)==0);
 assert(ac4_metal_terminate_process_ok(0xfffffffeu)==0);
 assert(ac4_metal_terminate_process_ok(0x100u)==0);
 assert(ac4_metal_terminate_process_ok(0x80000000u)==0);
 assert(ac4_metal_terminate_process_ok(0xffffff00u)==0);
 /* phase240 IsValidLocale (flags): nonempty subset
  * of LCID_INSTALLED(1)|LCID_SUPPORTED(2) only. */
 assert(ac4_metal_valid_locale_flags_ok(1)==1);
 assert(ac4_metal_valid_locale_flags_ok(2)==1);
 assert(ac4_metal_valid_locale_flags_ok(3)==1);
 assert(ac4_metal_valid_locale_flags_ok(0)==0);
 assert(ac4_metal_valid_locale_flags_ok(4)==0);
 assert(ac4_metal_valid_locale_flags_ok(0xffffffffu)==0);
 /* phase241 FreeLibrary (handle): NULL only rejected,
  * every non-NULL handle exact prior. */
 assert(ac4_metal_free_library_ok(0)==0);
 assert(ac4_metal_free_library_ok(0x00400000u)==1);
 assert(ac4_metal_free_library_ok(1)==1);
 assert(ac4_metal_free_library_ok(0xffffffffu)==1);
 assert(ac4_metal_free_library_ok(0x100u)==1);
 assert(ac4_metal_free_library_ok(0x80000000u)==1);
 /* phase242 GetStringTypeW (dwInfoType): CT_CTYPE1/2/3
  * only, 0/4/garbage rejected, valid exact prior. */
 assert(ac4_metal_string_type_info_ok(1)==1);
 assert(ac4_metal_string_type_info_ok(2)==1);
 assert(ac4_metal_string_type_info_ok(3)==1);
 assert(ac4_metal_string_type_info_ok(0)==0);
 assert(ac4_metal_string_type_info_ok(4)==0);
 assert(ac4_metal_string_type_info_ok(0xffffffffu)==0);
 /* phase243 heap handle (handle,base,next): issued
  * process/created heaps only. */
 assert(ac4_metal_heap_handle_ok(0x00ac4000u,0x00ac4000u,1)==1);
 assert(ac4_metal_heap_handle_ok(0x00ac4100u,0x00ac4000u,2)==1);
 assert(ac4_metal_heap_handle_ok(0x00ac4100u,0x00ac4000u,1)==0);
 assert(ac4_metal_heap_handle_ok(0,0x00ac4000u,2)==0);
 assert(ac4_metal_heap_handle_ok(0x00ac4001u,0x00ac4000u,2)==0);
 assert(ac4_metal_heap_handle_ok(0xffffffffu,0x00ac4000u,2)==0);
 /* phase244 heap-op handle: same issued set gates
  * Alloc/Free/ReAlloc/Size; later created heap ok,
  * next unissued / below-base / misaligned rejected. */
 assert(ac4_metal_heap_handle_ok(0x00ac4500u,0x00ac4000u,6)==1);
 assert(ac4_metal_heap_handle_ok(0x00ac4600u,0x00ac4000u,6)==0);
 assert(ac4_metal_heap_handle_ok(0x00ac3f00u,0x00ac4000u,6)==0);
 assert(ac4_metal_heap_handle_ok(0x00ac4080u,0x00ac4000u,6)==0);
 assert(ac4_metal_heap_handle_ok(0x00ac4000u,0x00ac4000u,0)==0);
 assert(ac4_metal_heap_handle_ok(0x00ac4000u,0x00ac4000u,6)==1);
 /* phase245 heap-create (flags,initial,maximum):
  * documented flags only, initial<=nonzero maximum. */
 assert(ac4_metal_heap_create_ok(0,0,0)==1);
 assert(ac4_metal_heap_create_ok(1,0x1000u,0)==1);
 assert(ac4_metal_heap_create_ok(0x40005u,0x1000u,0x1000u)==1);
 assert(ac4_metal_heap_create_ok(0,0x2000u,0x1000u)==0);
 assert(ac4_metal_heap_create_ok(2,0,0)==0);
 assert(ac4_metal_heap_create_ok(0x80000000u,0,0)==0);
 /* phase246 heap-op flags (flags,allowed mask):
  * Alloc 0xd, Free/Size 1, ReAlloc 0x1d. */
 assert(ac4_metal_heap_flags_ok(0,0xdu)==1);
 assert(ac4_metal_heap_flags_ok(0xdu,0xdu)==1);
 assert(ac4_metal_heap_flags_ok(0x10u,0xdu)==0);
 assert(ac4_metal_heap_flags_ok(1,1)==1);
 assert(ac4_metal_heap_flags_ok(8,1)==0);
 assert(ac4_metal_heap_flags_ok(0x1du,0x1du)==1);
 assert(ac4_metal_heap_flags_ok(0x20u,0x1du)==0);
 /* phase247 local-alloc flags: LMEM_VALID_FLAGS only
  * (LPTR 0x40, LHND 0x42 valid; MODIFY 0x80 is a
  * LocalReAlloc flag, unknown bits rejected). */
 assert(ac4_metal_local_alloc_flags_ok(0)==1);
 assert(ac4_metal_local_alloc_flags_ok(0x40u)==1);
 assert(ac4_metal_local_alloc_flags_ok(0x42u)==1);
 assert(ac4_metal_local_alloc_flags_ok(0x0f72u)==1);
 assert(ac4_metal_local_alloc_flags_ok(0x80u)==0);
 assert(ac4_metal_local_alloc_flags_ok(1)==0);
 assert(ac4_metal_local_alloc_flags_ok(0x80000000u)==0);
 /* phase248 virtual-free type: exactly MEM_DECOMMIT or
  * MEM_RELEASE (combined/unknown bits rejected). */
 assert(ac4_metal_virtual_free_type_ok(0x4000u)==1);
 assert(ac4_metal_virtual_free_type_ok(0x8000u)==1);
 assert(ac4_metal_virtual_free_type_ok(0)==0);
 assert(ac4_metal_virtual_free_type_ok(0xc000u)==0);
 assert(ac4_metal_virtual_free_type_ok(0x4001u)==0);
 assert(ac4_metal_virtual_free_type_ok(0x8001u)==0);
 assert(ac4_metal_virtual_free_type_ok(0x1000u)==0);
 /* phase249 local-free error: invalid/double-free sets
  * ERROR_INVALID_HANDLE(6); success/NULL write no error. */
 assert(ac4_metal_local_free_error(0x10001000u,1)==0);
 assert(ac4_metal_local_free_error(0,0)==0);
 assert(ac4_metal_local_free_error(0,1)==0);
 assert(ac4_metal_local_free_error(0x10001000u,0)==6);
 assert(ac4_metal_local_free_error(1u,0)==6);
 assert(ac4_metal_local_free_error(0xffffffffu,0)==6);
 /* phase250 virtual-alloc type: documented allocation
  * types only (unknown bits rejected). */
 assert(ac4_metal_virtual_alloc_type_ok(0x1000u)==1);
 assert(ac4_metal_virtual_alloc_type_ok(0x3000u)==1);
 assert(ac4_metal_virtual_alloc_type_ok(0x80000u)==1);
 assert(ac4_metal_virtual_alloc_type_ok(0x101000u)==1);
 assert(ac4_metal_virtual_alloc_type_ok(0)==0);
 assert(ac4_metal_virtual_alloc_type_ok(0x4000u)==0);
 assert(ac4_metal_virtual_alloc_type_ok(0x1001u)==0);
 assert(ac4_metal_virtual_alloc_type_ok(0x40001000u)==0);
 /* phase251 timezone-info error: unreadable buffer sets
  * ERROR_INVALID_PARAMETER(87); readable writes none. */
 assert(ac4_metal_timezone_info_error(1)==0);
 assert(ac4_metal_timezone_info_error(2)==0);
 assert(ac4_metal_timezone_info_error(-1)==0);
 assert(ac4_metal_timezone_info_error(0)==87);
 /* phase252 move/copy/remove path error: either unreadable
  * path sets ERROR_INVALID_PARAMETER(87); both readable
  * writes none. */
 assert(ac4_metal_file_path_error(1,1)==0);
 assert(ac4_metal_file_path_error(0,1)==87);
 assert(ac4_metal_file_path_error(1,0)==87);
 assert(ac4_metal_file_path_error(0,0)==87);
 /* phase253 full-path error: unreadable name sets
  * ERROR_INVALID_PARAMETER(87); readable writes none. */
 assert(ac4_metal_full_path_error(1)==0);
 assert(ac4_metal_full_path_error(2)==0);
 assert(ac4_metal_full_path_error(-1)==0);
 assert(ac4_metal_full_path_error(0)==87);
 /* phase254 expand-env error: unreadable source sets
  * ERROR_INVALID_PARAMETER(87); readable writes none. */
 assert(ac4_metal_expand_env_error(1)==0);
 assert(ac4_metal_expand_env_error(2)==0);
 assert(ac4_metal_expand_env_error(-1)==0);
 assert(ac4_metal_expand_env_error(0)==87);
 /* phase255 system-time: real calendar dates only. */
 assert(ac4_metal_system_time_ok(2024,2,29,23,59,59,999)==1);
 assert(ac4_metal_system_time_ok(2000,2,29,0,0,0,0)==1);
 assert(ac4_metal_system_time_ok(2026,1,31,12,0,0,0)==1);
 assert(ac4_metal_system_time_ok(2023,2,29,0,0,0,0)==0);
 assert(ac4_metal_system_time_ok(1900,2,29,0,0,0,0)==0);
 assert(ac4_metal_system_time_ok(2026,4,31,0,0,0,0)==0);
 assert(ac4_metal_system_time_ok(2026,12,28,0,0,60,0)==0);
 assert(ac4_metal_system_time_ok(2026,13,1,0,0,0,0)==0);
 /* phase256 startup-info: never write past declared cb. */
 assert(ac4_metal_startup_info_write_len(0)==68);
 assert(ac4_metal_startup_info_write_len(68)==68);
 assert(ac4_metal_startup_info_write_len(256)==68);
 assert(ac4_metal_startup_info_write_len(67)==67);
 assert(ac4_metal_startup_info_write_len(4)==4);
 assert(ac4_metal_startup_info_write_len(1)==1);
 /* phase257 exit-code-thread: pseudo current-thread
  * handle succeeds (STILL_ACTIVE), issued exact prior. */
 assert(ac4_metal_exit_code_thread_ok(0xfffffffeu,0,1)==1);
 assert(ac4_metal_exit_code_thread_ok(0x100u,1,1)==1);
 assert(ac4_metal_exit_code_thread_ok(0xfffffffeu,0,0)==0);
 assert(ac4_metal_exit_code_thread_ok(0x100u,1,0)==0);
 assert(ac4_metal_exit_code_thread_ok(0,0,1)==0);
 assert(ac4_metal_exit_code_thread_ok(0xffffffffu,0,1)==0);
 /* phase259 file-size-ex: bad handle 6, bad out alone 87. */
 assert(ac4_metal_file_size_ex_error(1,1)==0);
 assert(ac4_metal_file_size_ex_error(1,0)==87);
 assert(ac4_metal_file_size_ex_error(0,1)==6);
 assert(ac4_metal_file_size_ex_error(0,0)==6);
 /* phase260 file-info: bad handle 6, bad out alone 87. */
 assert(ac4_metal_file_info_error(1,1)==0);
 assert(ac4_metal_file_info_error(1,0)==87);
 assert(ac4_metal_file_info_error(0,1)==6);
 assert(ac4_metal_file_info_error(0,0)==6);
 /* phase261 free-library: NULL 6, unknown module 126,
  * known module success/no error, exact prior. */
 assert(ac4_metal_free_library_error(0,0)==6);
 assert(ac4_metal_free_library_error(0,1)==6);
 assert(ac4_metal_free_library_error(0x00400000u,1)==0);
 assert(ac4_metal_free_library_error(0x00400000u,0)==126);
 assert(ac4_metal_free_library_error(1,0)==126);
 assert(ac4_metal_free_library_error(0xffffffffu,0)==126);
 /* phase262 exit-code-thread: bad handle 6, bad out
  * alone 87, valid/pseudo exact prior. */
 assert(ac4_metal_exit_code_thread_error(1,1)==0);
 assert(ac4_metal_exit_code_thread_error(1,0)==87);
 assert(ac4_metal_exit_code_thread_error(0,1)==6);
 assert(ac4_metal_exit_code_thread_error(0,0)==6);
 /* phase263 semaphore-prev: NULL optional, readable out
  * ok, non-NULL unreadable out not ok. */
 assert(ac4_metal_semaphore_prev_ok(0,0)==1);
 assert(ac4_metal_semaphore_prev_ok(0,1)==1);
 assert(ac4_metal_semaphore_prev_ok(0x00100000u,1)==1);
 assert(ac4_metal_semaphore_prev_ok(0x00100000u,0)==0);
 assert(ac4_metal_semaphore_prev_ok(0xffffffffu,0)==0);
 /* phase264 create-thread-id: NULL optional, readable
  * out ok, non-NULL unreadable out not ok. */
 assert(ac4_metal_create_thread_id_ok(0,0)==1);
 assert(ac4_metal_create_thread_id_ok(0,1)==1);
 assert(ac4_metal_create_thread_id_ok(0x00100000u,1)==1);
 assert(ac4_metal_create_thread_id_ok(0x00100000u,0)==0);
 assert(ac4_metal_create_thread_id_ok(0xffffffffu,0)==0);
 /* phase265 file-size-high: NULL optional, readable out
  * ok, non-NULL unreadable out not ok. */
 assert(ac4_metal_file_size_high_ok(0,0)==1);
 assert(ac4_metal_file_size_high_ok(0,1)==1);
 assert(ac4_metal_file_size_high_ok(0x00100000u,1)==1);
 assert(ac4_metal_file_size_high_ok(0x00100000u,0)==0);
 assert(ac4_metal_file_size_high_ok(0xffffffffu,0)==0);
 /* phase266 file-pointer-high: NULL optional, readable
  * in/out ok, non-NULL unreadable in/out not ok. */
 assert(ac4_metal_file_pointer_high_ok(0,0)==1);
 assert(ac4_metal_file_pointer_high_ok(0,1)==1);
 assert(ac4_metal_file_pointer_high_ok(0x00100000u,1)==1);
 assert(ac4_metal_file_pointer_high_ok(0x00100000u,0)==0);
 assert(ac4_metal_file_pointer_high_ok(0xffffffffu,0)==0);
 /* phase267 used-default-char: NULL optional, readable
  * out ok, non-NULL unreadable out not ok. */
 assert(ac4_metal_used_default_char_ok(0,0)==1);
 assert(ac4_metal_used_default_char_ok(0,1)==1);
 assert(ac4_metal_used_default_char_ok(0x00100000u,1)==1);
 assert(ac4_metal_used_default_char_ok(0x00100000u,0)==0);
 assert(ac4_metal_used_default_char_ok(0xffffffffu,0)==0);
 /* phase268 old-protect: NULL kept working, readable
  * out ok, non-NULL unreadable out not ok. */
 assert(ac4_metal_old_protect_ok(0,0)==1);
 assert(ac4_metal_old_protect_ok(0,1)==1);
 assert(ac4_metal_old_protect_ok(0x00100000u,1)==1);
 assert(ac4_metal_old_protect_ok(0x00100000u,0)==0);
 assert(ac4_metal_old_protect_ok(0xffffffffu,0)==0);
 /* phase269 chars-written: NULL optional, readable out
  * ok, non-NULL unreadable out not ok. */
 assert(ac4_metal_chars_written_ok(0,0)==1);
 assert(ac4_metal_chars_written_ok(0,1)==1);
 assert(ac4_metal_chars_written_ok(0x00100000u,1)==1);
 assert(ac4_metal_chars_written_ok(0x00100000u,0)==0);
 assert(ac4_metal_chars_written_ok(0xffffffffu,0)==0);
 /* phase270 reg-disposition: NULL optional, readable
  * out ok, non-NULL unreadable out not ok. */
 assert(ac4_metal_reg_disposition_ok(0,0)==1);
 assert(ac4_metal_reg_disposition_ok(0,1)==1);
 assert(ac4_metal_reg_disposition_ok(0x00100000u,1)==1);
 assert(ac4_metal_reg_disposition_ok(0x00100000u,0)==0);
 assert(ac4_metal_reg_disposition_ok(0xffffffffu,0)==0);
 /* phase271 bytes-read: NULL kept working, readable
  * out ok, non-NULL unreadable out not ok. */
 assert(ac4_metal_bytes_read_ok(0,0)==1);
 assert(ac4_metal_bytes_read_ok(0,1)==1);
 assert(ac4_metal_bytes_read_ok(0x00100000u,1)==1);
 assert(ac4_metal_bytes_read_ok(0x00100000u,0)==0);
 assert(ac4_metal_bytes_read_ok(0xffffffffu,0)==0);
 /* phase272 bytes-written: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_bytes_written_ok(0,0)==1);
 assert(ac4_metal_bytes_written_ok(0,1)==1);
 assert(ac4_metal_bytes_written_ok(0x00100000u,1)==1);
 assert(ac4_metal_bytes_written_ok(0x00100000u,0)==0);
 assert(ac4_metal_bytes_written_ok(0xffffffffu,0)==0);
 /* phase273 reg-type: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_reg_type_ok(0,0)==1);
 assert(ac4_metal_reg_type_ok(0,1)==1);
 assert(ac4_metal_reg_type_ok(0x00100000u,1)==1);
 assert(ac4_metal_reg_type_ok(0x00100000u,0)==0);
 assert(ac4_metal_reg_type_ok(0xffffffffu,0)==0);
 /* phase274 reg-data-size: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_reg_data_size_ok(0,0)==1);
 assert(ac4_metal_reg_data_size_ok(0,1)==1);
 assert(ac4_metal_reg_data_size_ok(0x00100000u,1)==1);
 assert(ac4_metal_reg_data_size_ok(0x00100000u,0)==0);
 assert(ac4_metal_reg_data_size_ok(0xffffffffu,0)==0);
 /* phase275 di-data-count: required out, readable ok,
  * NULL/unreadable not ok. */
 assert(ac4_metal_di_data_count_ok(0,0)==0);
 assert(ac4_metal_di_data_count_ok(0,1)==0);
 assert(ac4_metal_di_data_count_ok(0x00100000u,1)==1);
 assert(ac4_metal_di_data_count_ok(0x00100000u,0)==0);
 assert(ac4_metal_di_data_count_ok(0xffffffffu,0)==0);
 /* phase276 adapters-size: required out, readable ok,
  * NULL/unreadable not ok. */
 assert(ac4_metal_adapters_size_ok(0,0)==0);
 assert(ac4_metal_adapters_size_ok(0,1)==0);
 assert(ac4_metal_adapters_size_ok(0x00100000u,1)==1);
 assert(ac4_metal_adapters_size_ok(0x00100000u,0)==0);
 assert(ac4_metal_adapters_size_ok(0xffffffffu,0)==0);
 /* phase277 wsa-overlapped-outs: both required outs
  * readable ok, NULL/unreadable either not ok. */
 assert(ac4_metal_wsa_overlapped_outs_ok(0x00100000u,1,0x00100004u,1)==1);
 assert(ac4_metal_wsa_overlapped_outs_ok(0,1,0x00100004u,1)==0);
 assert(ac4_metal_wsa_overlapped_outs_ok(0x00100000u,0,0x00100004u,1)==0);
 assert(ac4_metal_wsa_overlapped_outs_ok(0x00100000u,1,0,1)==0);
 assert(ac4_metal_wsa_overlapped_outs_ok(0x00100000u,1,0x00100004u,0)==0);
 assert(ac4_metal_wsa_overlapped_outs_ok(0,0,0,0)==0);
 /* phase302 wsa-overlapped-ptr: readable required ptr
  * ok, NULL/unreadable not ok. */
 assert(ac4_metal_wsa_overlapped_ptr_ok(0x00100000u,1)==1);
 assert(ac4_metal_wsa_overlapped_ptr_ok(0,1)==0);
 assert(ac4_metal_wsa_overlapped_ptr_ok(0,0)==0);
 assert(ac4_metal_wsa_overlapped_ptr_ok(0x00100000u,0)==0);
 assert(ac4_metal_wsa_overlapped_ptr_ok(0xffffffffu,0)==0);
 /* phase278 wsa-sendto-bytes: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_wsa_sendto_bytes_ok(0,0)==1);
 assert(ac4_metal_wsa_sendto_bytes_ok(0,1)==1);
 assert(ac4_metal_wsa_sendto_bytes_ok(0x00100000u,1)==1);
 assert(ac4_metal_wsa_sendto_bytes_ok(0x00100000u,0)==0);
 assert(ac4_metal_wsa_sendto_bytes_ok(0xffffffffu,0)==0);
 /* phase279 wsa-recvfrom-bytes: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_wsa_recvfrom_bytes_ok(0,0)==1);
 assert(ac4_metal_wsa_recvfrom_bytes_ok(0,1)==1);
 assert(ac4_metal_wsa_recvfrom_bytes_ok(0x00100000u,1)==1);
 assert(ac4_metal_wsa_recvfrom_bytes_ok(0x00100000u,0)==0);
 assert(ac4_metal_wsa_recvfrom_bytes_ok(0xffffffffu,0)==0);
 /* phase280 wsa-ioctl-bytes: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_wsa_ioctl_bytes_ok(0,0)==1);
 assert(ac4_metal_wsa_ioctl_bytes_ok(0,1)==1);
 assert(ac4_metal_wsa_ioctl_bytes_ok(0x00100000u,1)==1);
 assert(ac4_metal_wsa_ioctl_bytes_ok(0x00100000u,0)==0);
 assert(ac4_metal_wsa_ioctl_bytes_ok(0xffffffffu,0)==0);
 /* phase281 getsockopt-len: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_getsockopt_len_ok(0,0)==1);
 assert(ac4_metal_getsockopt_len_ok(0,1)==1);
 assert(ac4_metal_getsockopt_len_ok(0x00100000u,1)==1);
 assert(ac4_metal_getsockopt_len_ok(0x00100000u,0)==0);
 assert(ac4_metal_getsockopt_len_ok(0xffffffffu,0)==0);
 /* phase282 getsockname-len: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_getsockname_len_ok(0,0)==1);
 assert(ac4_metal_getsockname_len_ok(0,1)==1);
 assert(ac4_metal_getsockname_len_ok(0x00100000u,1)==1);
 assert(ac4_metal_getsockname_len_ok(0x00100000u,0)==0);
 assert(ac4_metal_getsockname_len_ok(0xffffffffu,0)==0);
 /* phase283 getpeername-len: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_getpeername_len_ok(0,0)==1);
 assert(ac4_metal_getpeername_len_ok(0,1)==1);
 assert(ac4_metal_getpeername_len_ok(0x00100000u,1)==1);
 assert(ac4_metal_getpeername_len_ok(0x00100000u,0)==0);
 assert(ac4_metal_getpeername_len_ok(0xffffffffu,0)==0);
 /* phase284 accept-len: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_accept_len_ok(0,0)==1);
 assert(ac4_metal_accept_len_ok(0,1)==1);
 assert(ac4_metal_accept_len_ok(0x00100000u,1)==1);
 assert(ac4_metal_accept_len_ok(0x00100000u,0)==0);
 assert(ac4_metal_accept_len_ok(0xffffffffu,0)==0);
 /* phase285 recvfrom-len: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_recvfrom_len_ok(0,0)==1);
 assert(ac4_metal_recvfrom_len_ok(0,1)==1);
 assert(ac4_metal_recvfrom_len_ok(0x00100000u,1)==1);
 assert(ac4_metal_recvfrom_len_ok(0x00100000u,0)==0);
 assert(ac4_metal_recvfrom_len_ok(0xffffffffu,0)==0);
 /* phase286 wsa-recvfrom-fromlen: NULL kept, readable
  * ok, non-NULL unreadable not ok. */
 assert(ac4_metal_wsa_recvfrom_fromlen_ok(0,0)==1);
 assert(ac4_metal_wsa_recvfrom_fromlen_ok(0,1)==1);
 assert(ac4_metal_wsa_recvfrom_fromlen_ok(0x00100000u,1)==1);
 assert(ac4_metal_wsa_recvfrom_fromlen_ok(0x00100000u,0)==0);
 assert(ac4_metal_wsa_recvfrom_fromlen_ok(0xffffffffu,0)==0);
 /* phase287 wsa-recvfrom-flags: NULL kept, readable
  * ok, non-NULL unreadable not ok. */
 assert(ac4_metal_wsa_recvfrom_flags_ok(0,0)==1);
 assert(ac4_metal_wsa_recvfrom_flags_ok(0,1)==1);
 assert(ac4_metal_wsa_recvfrom_flags_ok(0x00100000u,1)==1);
 assert(ac4_metal_wsa_recvfrom_flags_ok(0x00100000u,0)==0);
 assert(ac4_metal_wsa_recvfrom_flags_ok(0xffffffffu,0)==0);
 /* phase288 select-timeout: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_select_timeout_ok(0,0)==1);
 assert(ac4_metal_select_timeout_ok(0,1)==1);
 assert(ac4_metal_select_timeout_ok(0x00100000u,1)==1);
 assert(ac4_metal_select_timeout_ok(0x00100000u,0)==0);
 assert(ac4_metal_select_timeout_ok(0xffffffffu,0)==0);
 /* phase289 wsa-ioctl-outbuf: cb0 kept any ptr, readable
  * span ok, nonzero span NULL/unreadable not ok. */
 assert(ac4_metal_wsa_ioctl_outbuf_ok(0,0,0)==1);
 assert(ac4_metal_wsa_ioctl_outbuf_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_wsa_ioctl_outbuf_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_wsa_ioctl_outbuf_ok(0,16,0)==0);
 assert(ac4_metal_wsa_ioctl_outbuf_ok(0x00100000u,16,0)==0);
 /* phase290 setsockopt-val: len0 kept any ptr, readable
  * span ok, nonzero span NULL/unreadable not ok. */
 assert(ac4_metal_setsockopt_val_ok(0,0,0)==1);
 assert(ac4_metal_setsockopt_val_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_setsockopt_val_ok(0x00100000u,4,1)==1);
 assert(ac4_metal_setsockopt_val_ok(0,4,0)==0);
 assert(ac4_metal_setsockopt_val_ok(0x00100000u,4,0)==0);
 /* phase291 wsa-ioctl-inbuf: cb0 kept any ptr, readable
  * span ok, nonzero span NULL/unreadable not ok. */
 assert(ac4_metal_wsa_ioctl_inbuf_ok(0,0,0)==1);
 assert(ac4_metal_wsa_ioctl_inbuf_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_wsa_ioctl_inbuf_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_wsa_ioctl_inbuf_ok(0,16,0)==0);
 assert(ac4_metal_wsa_ioctl_inbuf_ok(0x00100000u,16,0)==0);
 /* phase292 bind-addr: len0 kept any ptr, readable
  * span ok, nonzero span NULL/unreadable not ok. */
 assert(ac4_metal_bind_addr_ok(0,0,0)==1);
 assert(ac4_metal_bind_addr_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_bind_addr_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_bind_addr_ok(0,16,0)==0);
 assert(ac4_metal_bind_addr_ok(0x00100000u,16,0)==0);
 /* phase293 connect-addr: len0 kept any ptr, readable
  * span ok, nonzero span NULL/unreadable not ok. */
 assert(ac4_metal_connect_addr_ok(0,0,0)==1);
 assert(ac4_metal_connect_addr_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_connect_addr_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_connect_addr_ok(0,16,0)==0);
 assert(ac4_metal_connect_addr_ok(0x00100000u,16,0)==0);
 /* phase295 recv-buf: len0 kept any ptr, readable
  * span ok, nonzero span NULL/unreadable not ok. */
 assert(ac4_metal_recv_buf_ok(0,0,0)==1);
 assert(ac4_metal_recv_buf_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_recv_buf_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_recv_buf_ok(0,16,0)==0);
 assert(ac4_metal_recv_buf_ok(0x00100000u,16,0)==0);
 /* phase296 sendto-buf: len0 kept any ptr, readable
  * span ok, nonzero span NULL/unreadable not ok. */
 assert(ac4_metal_sendto_buf_ok(0,0,0)==1);
 assert(ac4_metal_sendto_buf_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_sendto_buf_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_sendto_buf_ok(0,16,0)==0);
 assert(ac4_metal_sendto_buf_ok(0x00100000u,16,0)==0);
 /* phase297 recvfrom-buf: len0 kept any ptr, readable
  * span ok, nonzero span NULL/unreadable not ok. */
 assert(ac4_metal_recvfrom_buf_ok(0,0,0)==1);
 assert(ac4_metal_recvfrom_buf_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_recvfrom_buf_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_recvfrom_buf_ok(0,16,0)==0);
 assert(ac4_metal_recvfrom_buf_ok(0x00100000u,16,0)==0);
 /* phase298 sendto-addr: tolen0 kept any ptr, readable
  * span ok, nonzero span NULL/unreadable not ok. */
 assert(ac4_metal_sendto_addr_ok(0,0,0)==1);
 assert(ac4_metal_sendto_addr_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_sendto_addr_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_sendto_addr_ok(0,16,0)==0);
 assert(ac4_metal_sendto_addr_ok(0x00100000u,16,0)==0);
 /* phase299 wsa-sendto-addr: iToLen0 kept any ptr,
  * readable span ok, nonzero NULL/unreadable not ok. */
 assert(ac4_metal_wsa_sendto_addr_ok(0,0,0)==1);
 assert(ac4_metal_wsa_sendto_addr_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_wsa_sendto_addr_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_wsa_sendto_addr_ok(0,16,0)==0);
 assert(ac4_metal_wsa_sendto_addr_ok(0x00100000u,16,0)==0);
 /* phase300 wsa-sendto-buffers: count0 kept any ptr,
  * readable array ok, nonzero NULL/unfitting not ok. */
 assert(ac4_metal_wsa_sendto_buffers_ok(0,0)==1);
 assert(ac4_metal_wsa_sendto_buffers_ok(1,1)==1);
 assert(ac4_metal_wsa_sendto_buffers_ok(4,1)==1);
 assert(ac4_metal_wsa_sendto_buffers_ok(1,0)==0);
 assert(ac4_metal_wsa_sendto_buffers_ok(0xffffffffu,0)==0);
 /* phase301 wsa-recvfrom-buffers: count0 kept any ptr,
  * readable array ok, nonzero NULL/unfitting not ok. */
 assert(ac4_metal_wsa_recvfrom_buffers_ok(0,0)==1);
 assert(ac4_metal_wsa_recvfrom_buffers_ok(1,1)==1);
 assert(ac4_metal_wsa_recvfrom_buffers_ok(4,1)==1);
 assert(ac4_metal_wsa_recvfrom_buffers_ok(1,0)==0);
 assert(ac4_metal_wsa_recvfrom_buffers_ok(0xffffffffu,0)==0);
 /* phase303 getsockopt-val: NULL optlen / declared 0
  * kept, readable span ok, nonzero unfitting not ok. */
 assert(ac4_metal_getsockopt_val_ok(0,16,0)==1);
 assert(ac4_metal_getsockopt_val_ok(0x00100000u,0,0)==1);
 assert(ac4_metal_getsockopt_val_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_getsockopt_val_ok(0x00100000u,16,0)==0);
 assert(ac4_metal_getsockopt_val_ok(0x00100000u,0xffffffffu,0)==0);
 /* phase304 accept-addr: NULL addrlen / declared 0
  * kept, readable span ok, nonzero unfitting not ok. */
 assert(ac4_metal_accept_addr_ok(0,16,0)==1);
 assert(ac4_metal_accept_addr_ok(0x00100000u,0,0)==1);
 assert(ac4_metal_accept_addr_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_accept_addr_ok(0x00100000u,16,0)==0);
 assert(ac4_metal_accept_addr_ok(0x00100000u,0xffffffffu,0)==0);
 /* phase305 getpeername-name: NULL namelen / declared 0
  * kept, readable span ok, nonzero unfitting not ok. */
 assert(ac4_metal_getpeername_name_ok(0,16,0)==1);
 assert(ac4_metal_getpeername_name_ok(0x00100000u,0,0)==1);
 assert(ac4_metal_getpeername_name_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_getpeername_name_ok(0x00100000u,16,0)==0);
 assert(ac4_metal_getpeername_name_ok(0x00100000u,0xffffffffu,0)==0);
 /* phase306 getsockname-name: NULL namelen / declared 0
  * kept, readable span ok, nonzero unfitting not ok. */
 assert(ac4_metal_getsockname_name_ok(0,16,0)==1);
 assert(ac4_metal_getsockname_name_ok(0x00100000u,0,0)==1);
 assert(ac4_metal_getsockname_name_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_getsockname_name_ok(0x00100000u,16,0)==0);
 assert(ac4_metal_getsockname_name_ok(0x00100000u,0xffffffffu,0)==0);
 /* phase307 recvfrom-from: NULL fromlen / declared 0
  * kept, readable span ok, nonzero unfitting not ok. */
 assert(ac4_metal_recvfrom_from_ok(0,16,0)==1);
 assert(ac4_metal_recvfrom_from_ok(0x00100000u,0,0)==1);
 assert(ac4_metal_recvfrom_from_ok(0x00100000u,16,1)==1);
 assert(ac4_metal_recvfrom_from_ok(0x00100000u,16,0)==0);
 assert(ac4_metal_recvfrom_from_ok(0x00100000u,0xffffffffu,0)==0);
 /* phase308 wsa-buf-entry: len 0 kept any ptr, readable
  * span ok, nonzero unfitting span not ok. */
 assert(ac4_metal_wsa_buf_entry_ok(0,0)==1);
 assert(ac4_metal_wsa_buf_entry_ok(0,1)==1);
 assert(ac4_metal_wsa_buf_entry_ok(64,1)==1);
 assert(ac4_metal_wsa_buf_entry_ok(64,0)==0);
 assert(ac4_metal_wsa_buf_entry_ok(0xffffffffu,0)==0);
 /* phase309 wsa-overlapped-arg: NULL kept, readable
  * ok, non-NULL unreadable not ok. */
 assert(ac4_metal_wsa_overlapped_arg_ok(0,0)==1);
 assert(ac4_metal_wsa_overlapped_arg_ok(0,1)==1);
 assert(ac4_metal_wsa_overlapped_arg_ok(0x00100000u,1)==1);
 assert(ac4_metal_wsa_overlapped_arg_ok(0x00100000u,0)==0);
 assert(ac4_metal_wsa_overlapped_arg_ok(0xffffffffu,0)==0);
 /* phase310 wsa-socket-protoinfo: NULL kept, readable
  * ok, non-NULL unreadable not ok. */
 assert(ac4_metal_wsa_socket_protoinfo_ok(0,0)==1);
 assert(ac4_metal_wsa_socket_protoinfo_ok(0,1)==1);
 assert(ac4_metal_wsa_socket_protoinfo_ok(0x00100000u,1)==1);
 assert(ac4_metal_wsa_socket_protoinfo_ok(0x00100000u,0)==0);
 assert(ac4_metal_wsa_socket_protoinfo_ok(0xffffffffu,0)==0);
 /* phase311 gethostbyname-name: NULL kept, readable
  * ok, non-NULL unreadable not ok. */
 assert(ac4_metal_gethostbyname_name_ok(0,0)==1);
 assert(ac4_metal_gethostbyname_name_ok(0,1)==1);
 assert(ac4_metal_gethostbyname_name_ok(0x00100000u,1)==1);
 assert(ac4_metal_gethostbyname_name_ok(0x00100000u,0)==0);
 assert(ac4_metal_gethostbyname_name_ok(0xffffffffu,0)==0);
 /* phase354 gethostbyname-empty-name: NULL name and
  * non-empty name kept, present-but-empty name
  * not ok (empty is neither host name nor address). */
 assert(ac4_metal_gethostbyname_name_value_ok(0,0)==1);
 assert(ac4_metal_gethostbyname_name_value_ok(0,1)==1);
 assert(ac4_metal_gethostbyname_name_value_ok(1,0)==1);
 assert(ac4_metal_gethostbyname_name_value_ok(1,1)==0);
 /* phase312 getaddrinfo-node: NULL kept, readable
  * ok, non-NULL unreadable not ok. */
 assert(ac4_metal_getaddrinfo_node_ok(0,0)==1);
 assert(ac4_metal_getaddrinfo_node_ok(0,1)==1);
 assert(ac4_metal_getaddrinfo_node_ok(0x00100000u,1)==1);
 assert(ac4_metal_getaddrinfo_node_ok(0x00100000u,0)==0);
 assert(ac4_metal_getaddrinfo_node_ok(0xffffffffu,0)==0);
 /* phase313 getaddrinfo-service: NULL kept, readable
  * ok, non-NULL unreadable not ok. */
 assert(ac4_metal_getaddrinfo_service_ok(0,0)==1);
 assert(ac4_metal_getaddrinfo_service_ok(0,1)==1);
 assert(ac4_metal_getaddrinfo_service_ok(0x00100000u,1)==1);
 assert(ac4_metal_getaddrinfo_service_ok(0x00100000u,0)==0);
 assert(ac4_metal_getaddrinfo_service_ok(0xffffffffu,0)==0);
 /* phase314 getaddrinfo-hints: NULL kept, readable
  * ok, non-NULL unreadable not ok. */
 assert(ac4_metal_getaddrinfo_hints_ok(0,0)==1);
 assert(ac4_metal_getaddrinfo_hints_ok(0,1)==1);
 assert(ac4_metal_getaddrinfo_hints_ok(0x00100000u,1)==1);
 assert(ac4_metal_getaddrinfo_hints_ok(0x00100000u,0)==0);
 assert(ac4_metal_getaddrinfo_hints_ok(0xffffffffu,0)==0);
 /* phase315 getaddrinfo-res: required out, only a
  * readable non-NULL slot is ok. */
 assert(ac4_metal_getaddrinfo_res_ok(0,0)==0);
 assert(ac4_metal_getaddrinfo_res_ok(0,1)==0);
 assert(ac4_metal_getaddrinfo_res_ok(0x00100000u,1)==1);
 assert(ac4_metal_getaddrinfo_res_ok(0x00100000u,0)==0);
 assert(ac4_metal_getaddrinfo_res_ok(0xffffffffu,0)==0);
 /* phase316 getnameinfo-sa: required in, only a
  * readable non-NULL sockaddr is ok. */
 assert(ac4_metal_getnameinfo_sa_ok(0,0)==0);
 assert(ac4_metal_getnameinfo_sa_ok(0,1)==0);
 assert(ac4_metal_getnameinfo_sa_ok(0x00100000u,1)==1);
 assert(ac4_metal_getnameinfo_sa_ok(0x00100000u,0)==0);
 assert(ac4_metal_getnameinfo_sa_ok(0xffffffffu,0)==0);
 /* phase317 getnameinfo-host: hostlen0 kept any ptr,
  * readable declared span ok, NULL/unfitting not ok. */
 assert(ac4_metal_getnameinfo_host_ok(0,0,0)==1);
 assert(ac4_metal_getnameinfo_host_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_getnameinfo_host_ok(0x00100000u,64,1)==1);
 assert(ac4_metal_getnameinfo_host_ok(0,64,0)==0);
 assert(ac4_metal_getnameinfo_host_ok(0x00100000u,64,0)==0);
 /* phase318 getnameinfo-serv: servlen0 kept any ptr,
  * readable declared span ok, NULL/unfitting not ok. */
 assert(ac4_metal_getnameinfo_serv_ok(0,0,0)==1);
 assert(ac4_metal_getnameinfo_serv_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_getnameinfo_serv_ok(0x00100000u,32,1)==1);
 assert(ac4_metal_getnameinfo_serv_ok(0,32,0)==0);
 assert(ac4_metal_getnameinfo_serv_ok(0x00100000u,32,0)==0);
 /* phase319 getnameinfo-outs: either length nonzero
  * kept, both zero not ok. */
 assert(ac4_metal_getnameinfo_outs_ok(64,32)==1);
 assert(ac4_metal_getnameinfo_outs_ok(64,0)==1);
 assert(ac4_metal_getnameinfo_outs_ok(0,32)==1);
 assert(ac4_metal_getnameinfo_outs_ok(1,0)==1);
 assert(ac4_metal_getnameinfo_outs_ok(0,0)==0);
 /* phase320 getnameinfo-salen: sockaddr_in size or
  * larger kept, truncated declared length not ok. */
 assert(ac4_metal_getnameinfo_salen_ok(16)==1);
 assert(ac4_metal_getnameinfo_salen_ok(28)==1);
 assert(ac4_metal_getnameinfo_salen_ok(128)==1);
 assert(ac4_metal_getnameinfo_salen_ok(15)==0);
 assert(ac4_metal_getnameinfo_salen_ok(0)==0);
 /* phase321 getnameinfo-flags: documented NI_* subset
  * kept, unknown bits not ok. */
 assert(ac4_metal_getnameinfo_flags_ok(0)==1);
 assert(ac4_metal_getnameinfo_flags_ok(0x02)==1);
 assert(ac4_metal_getnameinfo_flags_ok(0x1f)==1);
 assert(ac4_metal_getnameinfo_flags_ok(0x20)==0);
 assert(ac4_metal_getnameinfo_flags_ok(0xffffffffu)==0);
 /* phase322 getaddrinfo-node-service: either ptr
  * kept, both NULL not ok. */
 assert(ac4_metal_getaddrinfo_node_service_ok(0x00100000u,0x00200000u)==1);
 assert(ac4_metal_getaddrinfo_node_service_ok(0x00100000u,0)==1);
 assert(ac4_metal_getaddrinfo_node_service_ok(0,0x00200000u)==1);
 assert(ac4_metal_getaddrinfo_node_service_ok(0xffffffffu,0)==1);
 assert(ac4_metal_getaddrinfo_node_service_ok(0,0)==0);
 /* phase323 wsa-version: documented 1.0/1.1/2.0-2.2
  * kept, 0.x/1.2+/3.x not ok. */
 assert(ac4_metal_wsa_version_ok(0x0101)==1);
 assert(ac4_metal_wsa_version_ok(0x0202)==1);
 assert(ac4_metal_wsa_version_ok(0x0001)==1);
 assert(ac4_metal_wsa_version_ok(0x0000)==0);
 assert(ac4_metal_wsa_version_ok(0x0201)==0);
 assert(ac4_metal_wsa_version_ok(0x0003)==0);
 /* phase324 closesocket-ready: positive refcount
  * kept, zero/negative not ok. */
 assert(ac4_metal_closesocket_ready_ok(1)==1);
 assert(ac4_metal_closesocket_ready_ok(2)==1);
 assert(ac4_metal_closesocket_ready_ok(100)==1);
 assert(ac4_metal_closesocket_ready_ok(0)==0);
 assert(ac4_metal_closesocket_ready_ok(-1)==0);
 /* phase326 getaddrinfo-ready: positive refcount
  * kept, zero/negative not ok. */
 assert(ac4_metal_getaddrinfo_ready_ok(1)==1);
 assert(ac4_metal_getaddrinfo_ready_ok(2)==1);
 assert(ac4_metal_getaddrinfo_ready_ok(100)==1);
 assert(ac4_metal_getaddrinfo_ready_ok(0)==0);
 assert(ac4_metal_getaddrinfo_ready_ok(-1)==0);
 /* phase327 getnameinfo-ready: positive refcount
  * kept, zero/negative not ok. */
 assert(ac4_metal_getnameinfo_ready_ok(1)==1);
 assert(ac4_metal_getnameinfo_ready_ok(2)==1);
 assert(ac4_metal_getnameinfo_ready_ok(100)==1);
 assert(ac4_metal_getnameinfo_ready_ok(0)==0);
 assert(ac4_metal_getnameinfo_ready_ok(-1)==0);
 /* phase328 wsa-close-event-ready: positive
  * refcount kept, zero/negative not ok. */
 assert(ac4_metal_wsa_close_event_ready_ok(1)==1);
 assert(ac4_metal_wsa_close_event_ready_ok(2)==1);
 assert(ac4_metal_wsa_close_event_ready_ok(100)==1);
 assert(ac4_metal_wsa_close_event_ready_ok(0)==0);
 assert(ac4_metal_wsa_close_event_ready_ok(-1)==0);
 /* phase329 wsa-reset-event-ready: positive
  * refcount kept, zero/negative not ok. */
 assert(ac4_metal_wsa_reset_event_ready_ok(1)==1);
 assert(ac4_metal_wsa_reset_event_ready_ok(2)==1);
 assert(ac4_metal_wsa_reset_event_ready_ok(100)==1);
 assert(ac4_metal_wsa_reset_event_ready_ok(0)==0);
 assert(ac4_metal_wsa_reset_event_ready_ok(-1)==0);
 /* phase330 wsa-wait-events-ready: positive
  * refcount kept, zero/negative not ok. */
 assert(ac4_metal_wsa_wait_events_ready_ok(1)==1);
 assert(ac4_metal_wsa_wait_events_ready_ok(2)==1);
 assert(ac4_metal_wsa_wait_events_ready_ok(100)==1);
 assert(ac4_metal_wsa_wait_events_ready_ok(0)==0);
 assert(ac4_metal_wsa_wait_events_ready_ok(-1)==0);
 /* phase331 wsa-overlapped-ready: positive
  * refcount kept, zero/negative not ok. */
 assert(ac4_metal_wsa_overlapped_ready_ok(1)==1);
 assert(ac4_metal_wsa_overlapped_ready_ok(2)==1);
 assert(ac4_metal_wsa_overlapped_ready_ok(100)==1);
 assert(ac4_metal_wsa_overlapped_ready_ok(0)==0);
 assert(ac4_metal_wsa_overlapped_ready_ok(-1)==0);
 /* phase332 wsa-sendrecv-ready: positive
  * refcount kept, zero/negative not ok. */
 assert(ac4_metal_wsa_sendrecv_ready_ok(1)==1);
 assert(ac4_metal_wsa_sendrecv_ready_ok(2)==1);
 assert(ac4_metal_wsa_sendrecv_ready_ok(100)==1);
 assert(ac4_metal_wsa_sendrecv_ready_ok(0)==0);
 assert(ac4_metal_wsa_sendrecv_ready_ok(-1)==0);
 /* phase333 freeaddrinfo-ready: positive
  * refcount kept, zero/negative not ok. */
 assert(ac4_metal_freeaddrinfo_ready_ok(1)==1);
 assert(ac4_metal_freeaddrinfo_ready_ok(2)==1);
 assert(ac4_metal_freeaddrinfo_ready_ok(100)==1);
 assert(ac4_metal_freeaddrinfo_ready_ok(0)==0);
 assert(ac4_metal_freeaddrinfo_ready_ok(-1)==0);
 /* phase334 select-timeout-value: non-negative
  * kept, either negative not ok. */
 assert(ac4_metal_select_timeout_value_ok(0,0)==1);
 assert(ac4_metal_select_timeout_value_ok(1,500000)==1);
 assert(ac4_metal_select_timeout_value_ok(0,999999)==1);
 assert(ac4_metal_select_timeout_value_ok(-1,0)==0);
 assert(ac4_metal_select_timeout_value_ok(0,-1)==0);
 /* phase335 getaddrinfo-family: AF_UNSPEC/AF_INET
  * kept, other families not ok. */
 assert(ac4_metal_getaddrinfo_family_ok(0)==1);
 assert(ac4_metal_getaddrinfo_family_ok(2)==1);
 assert(ac4_metal_getaddrinfo_family_ok(23)==0);
 assert(ac4_metal_getaddrinfo_family_ok(17)==0);
 assert(ac4_metal_getaddrinfo_family_ok(-1)==0);
 /* phase336 getaddrinfo-socktype: documented
  * 0..5 kept, other socktypes not ok. */
 assert(ac4_metal_getaddrinfo_socktype_ok(0)==1);
 assert(ac4_metal_getaddrinfo_socktype_ok(1)==1);
 assert(ac4_metal_getaddrinfo_socktype_ok(5)==1);
 assert(ac4_metal_getaddrinfo_socktype_ok(6)==0);
 assert(ac4_metal_getaddrinfo_socktype_ok(-1)==0);
 /* phase337 shutdown-how: SD_RECEIVE/SEND/BOTH
  * kept, other how values not ok. */
 assert(ac4_metal_shutdown_how_ok(0)==1);
 assert(ac4_metal_shutdown_how_ok(1)==1);
 assert(ac4_metal_shutdown_how_ok(2)==1);
 assert(ac4_metal_shutdown_how_ok(3)==0);
 assert(ac4_metal_shutdown_how_ok(-1)==0);
 /* phase338 getaddrinfo-protocol: 0..255 kept,
  * other protocols not ok. */
 assert(ac4_metal_getaddrinfo_protocol_ok(0)==1);
 assert(ac4_metal_getaddrinfo_protocol_ok(6)==1);
 assert(ac4_metal_getaddrinfo_protocol_ok(255)==1);
 assert(ac4_metal_getaddrinfo_protocol_ok(256)==0);
 assert(ac4_metal_getaddrinfo_protocol_ok(-1)==0);
 /* phase339 getaddrinfo-flags: documented AI_*
  * combinations kept, unknown bits and
  * FQDN+CANONNAME not ok. */
 assert(ac4_metal_getaddrinfo_flags_ok(0)==1);
 assert(ac4_metal_getaddrinfo_flags_ok(0x01)==1);
 assert(ac4_metal_getaddrinfo_flags_ok(0x40000)==1);
 assert(ac4_metal_getaddrinfo_flags_ok(0x10)==0);
 assert(ac4_metal_getaddrinfo_flags_ok(0x20002)==0);
 assert(ac4_metal_getaddrinfo_flags_ok(-1)==0);
 /* phase340 getaddrinfo-tail: all-zero hints tail
  * kept, any nonzero tail field not ok. */
 assert(ac4_metal_getaddrinfo_tail_ok(0,0,0,0)==1);
 assert(ac4_metal_getaddrinfo_tail_ok(16,0,0,0)==0);
 assert(ac4_metal_getaddrinfo_tail_ok(0,0x1000,0,0)==0);
 assert(ac4_metal_getaddrinfo_tail_ok(0,0,0x1000,0)==0);
 assert(ac4_metal_getaddrinfo_tail_ok(0,0,0,0x1000)==0);
 /* phase341 getaddrinfo-canon-node: node given /
  * no canon bits kept, CANONNAME or FQDN with a
  * NULL node not ok. */
 assert(ac4_metal_getaddrinfo_canon_node_ok(0x02,1)==1);
 assert(ac4_metal_getaddrinfo_canon_node_ok(0x20000,1)==1);
 assert(ac4_metal_getaddrinfo_canon_node_ok(0,0)==1);
 assert(ac4_metal_getaddrinfo_canon_node_ok(0x01,0)==1);
 assert(ac4_metal_getaddrinfo_canon_node_ok(0x02,0)==0);
 assert(ac4_metal_getaddrinfo_canon_node_ok(0x20000,0)==0);
 /* phase342 getaddrinfo-numeric-host: bit clear /
  * numeric node kept, NULL or non-numeric node
  * with AI_NUMERICHOST not ok. */
 assert(ac4_metal_getaddrinfo_numeric_host_ok(0,0,0)==1);
 assert(ac4_metal_getaddrinfo_numeric_host_ok(0x01,0,0)==1);
 assert(ac4_metal_getaddrinfo_numeric_host_ok(0x04,1,1)==1);
 assert(ac4_metal_getaddrinfo_numeric_host_ok(0x04,0,0)==0);
 assert(ac4_metal_getaddrinfo_numeric_host_ok(0x04,1,0)==0);
 assert(ac4_metal_getaddrinfo_numeric_host_ok(0x05,1,0)==0);
 /* phase343 getaddrinfo-numeric-serv: bit clear /
  * numeric service kept, NULL or non-numeric
  * service with AI_NUMERICSERV not ok. */
 assert(ac4_metal_getaddrinfo_numeric_serv_ok(0,0,0)==1);
 assert(ac4_metal_getaddrinfo_numeric_serv_ok(0x01,0,0)==1);
 assert(ac4_metal_getaddrinfo_numeric_serv_ok(0x08,1,1)==1);
 assert(ac4_metal_getaddrinfo_numeric_serv_ok(0x08,0,0)==0);
 assert(ac4_metal_getaddrinfo_numeric_serv_ok(0x08,1,0)==0);
 assert(ac4_metal_getaddrinfo_numeric_serv_ok(0x09,1,0)==0);
 /* phase344 getaddrinfo-port: non-numeric service and
  * numeric 0..65535 kept, numeric above 65535 (the
  * uint16_t wrap case) not ok. */
 assert(ac4_metal_getaddrinfo_port_ok(0,0)==1);
 assert(ac4_metal_getaddrinfo_port_ok(0,99999)==1);
 assert(ac4_metal_getaddrinfo_port_ok(1,0)==1);
 assert(ac4_metal_getaddrinfo_port_ok(1,65535)==1);
 assert(ac4_metal_getaddrinfo_port_ok(1,65536)==0);
 assert(ac4_metal_getaddrinfo_port_ok(1,99999)==0);
 /* phase345 getaddrinfo-idn-flag: documented
  * AI_DISABLE_IDN_ENCODING 0x80000 (alone and
  * combined) kept, next unknown bit and
  * FQDN+CANONNAME with it still not ok. */
 assert(ac4_metal_getaddrinfo_flags_ok(0x80000)==1);
 assert(ac4_metal_getaddrinfo_flags_ok(0x80001)==1);
 assert(ac4_metal_getaddrinfo_flags_ok(0xdcd07)==1);
 assert(ac4_metal_getaddrinfo_flags_ok(0x100000)==0);
 assert(ac4_metal_getaddrinfo_flags_ok(0x82002)==0);
 assert(ac4_metal_getaddrinfo_flags_ok(-1)==0);
 /* phase346 getaddrinfo-passive-wildcard: NULL node
  * with AI_PASSIVE selects wildcard, node given or
  * bit clear keeps exact prior loopback flow. */
 assert(ac4_metal_getaddrinfo_passive_wildcard(0x01,0)==1);
 assert(ac4_metal_getaddrinfo_passive_wildcard(0x09,0)==1);
 assert(ac4_metal_getaddrinfo_passive_wildcard(0x01,1)==0);
 assert(ac4_metal_getaddrinfo_passive_wildcard(0,0)==0);
 assert(ac4_metal_getaddrinfo_passive_wildcard(0x02,0)==0);
 assert(ac4_metal_getaddrinfo_passive_wildcard(0x80000,0)==0);
 /* phase347 getaddrinfo-numericserv-flag: documented
  * AI_NUMERICSERV 0x08 (alone, combined and full
  * mask) kept so phase343 handling is reachable,
  * unknown bit and FQDN+CANONNAME with it still
  * not ok. */
 assert(ac4_metal_getaddrinfo_flags_ok(0x08)==1);
 assert(ac4_metal_getaddrinfo_flags_ok(0x09)==1);
 assert(ac4_metal_getaddrinfo_flags_ok(0xdcd0f)==1);
 assert(ac4_metal_getaddrinfo_flags_ok(0x10)==0);
 assert(ac4_metal_getaddrinfo_flags_ok(0x2000a)==0);
 assert(ac4_metal_getaddrinfo_flags_ok(-1)==0);
 /* phase348 getaddrinfo-service-name: documented
  * aliases resolve to their ports (http=80 per
  * Microsoft docs, case-insensitive), unknown /
  * empty / numeric names return -1 exact prior. */
 assert(ac4_metal_getaddrinfo_service_name_port("http")==80);
 assert(ac4_metal_getaddrinfo_service_name_port("HTTP")==80);
 assert(ac4_metal_getaddrinfo_service_name_port("https")==443);
 assert(ac4_metal_getaddrinfo_service_name_port("domain")==53);
 assert(ac4_metal_getaddrinfo_service_name_port("nosuchsvc")==-1);
 assert(ac4_metal_getaddrinfo_service_name_port("")==-1);
 assert(ac4_metal_getaddrinfo_service_name_port("8080")==-1);
 assert(ac4_metal_getaddrinfo_service_name_port(NULL)==-1);
 /* phase349 getaddrinfo-empty-node: NULL node and
  * non-empty node kept, present-but-empty node
  * not ok (empty is not the documented NULL). */
 assert(ac4_metal_getaddrinfo_node_name_ok(0,0)==1);
 assert(ac4_metal_getaddrinfo_node_name_ok(0,1)==1);
 assert(ac4_metal_getaddrinfo_node_name_ok(1,0)==1);
 assert(ac4_metal_getaddrinfo_node_name_ok(1,1)==0);
 /* phase350 getaddrinfo-empty-service: NULL
  * service and non-empty service kept,
  * present-but-empty service not ok (empty is
  * not the documented NULL). */
 assert(ac4_metal_getaddrinfo_service_name_ok(0,0)==1);
 assert(ac4_metal_getaddrinfo_service_name_ok(0,1)==1);
 assert(ac4_metal_getaddrinfo_service_name_ok(1,0)==1);
 assert(ac4_metal_getaddrinfo_service_name_ok(1,1)==0);
 /* phase351 getaddrinfo-dash-service: NULL
  * service and non-dash service kept, present
  * dash-leading service not ok (neither alias
  * nor non-negative port; atoi wrapped -1). */
 assert(ac4_metal_getaddrinfo_service_sign_ok(0,0)==1);
 assert(ac4_metal_getaddrinfo_service_sign_ok(0,1)==1);
 assert(ac4_metal_getaddrinfo_service_sign_ok(1,0)==1);
 assert(ac4_metal_getaddrinfo_service_sign_ok(1,1)==0);
 /* phase352 getaddrinfo-canonname: canonical
  * name wanted only with hints carrying
  * AI_CANONNAME/AI_FQDN; no hints or other
  * flags leave ai_canonname NULL. */
 assert(ac4_metal_getaddrinfo_canonname_wanted(0,0)==0);
 assert(ac4_metal_getaddrinfo_canonname_wanted(0,0x02)==0);
 assert(ac4_metal_getaddrinfo_canonname_wanted(1,0)==0);
 assert(ac4_metal_getaddrinfo_canonname_wanted(1,0x01)==0);
 assert(ac4_metal_getaddrinfo_canonname_wanted(1,0x02)==1);
 assert(ac4_metal_getaddrinfo_canonname_wanted(1,0x20000)==1);
 /* phase353 getnameinfo-service-name: documented
  * service name when NI_NUMERICSERV(0x08) clear
  * (NI_DGRAM 0x10 selects UDP), NULL (numeric
  * exact prior) when set / unknown / wrong
  * protocol for that port. */
 assert(strcmp(ac4_metal_getnameinfo_service_name(80,0),"http")==0);
 assert(strcmp(ac4_metal_getnameinfo_service_name(443,0x10),"https")==0);
 assert(strcmp(ac4_metal_getnameinfo_service_name(53,0x10),"domain")==0);
 assert(strcmp(ac4_metal_getnameinfo_service_name(67,0x10),"bootps")==0);
 assert(ac4_metal_getnameinfo_service_name(80,0x08)==NULL);
 assert(ac4_metal_getnameinfo_service_name(67,0)==NULL);
 assert(ac4_metal_getnameinfo_service_name(21,0x10)==NULL);
 assert(ac4_metal_getnameinfo_service_name(12345,0)==NULL);
 assert(ac4_metal_getnameinfo_service_name(0,0)==NULL);
 /* phase325 wsa-create-event-ready: positive
  * refcount kept, zero/negative not ok. */
 assert(ac4_metal_wsa_create_event_ready_ok(1)==1);
 assert(ac4_metal_wsa_create_event_ready_ok(2)==1);
 assert(ac4_metal_wsa_create_event_ready_ok(100)==1);
 assert(ac4_metal_wsa_create_event_ready_ok(0)==0);
 assert(ac4_metal_wsa_create_event_ready_ok(-1)==0);
 /* phase308 select-fdset: NULL kept, readable ok,
  * non-NULL unreadable not ok. */
 assert(ac4_metal_select_fdset_ok(0,0)==1);
 assert(ac4_metal_select_fdset_ok(0,1)==1);
 assert(ac4_metal_select_fdset_ok(0x00100000u,1)==1);
 assert(ac4_metal_select_fdset_ok(0x00100000u,0)==0);
 assert(ac4_metal_select_fdset_ok(0xffffffffu,0)==0);
 /* phase294 send-buf: len0 kept any ptr, readable
  * span ok, NULL/unfitting span not ok. */
 assert(ac4_metal_send_buf_ok(0,0,0)==1);
 assert(ac4_metal_send_buf_ok(0xffffffffu,0,0)==1);
 assert(ac4_metal_send_buf_ok(0x00100000u,64,1)==1);
 assert(ac4_metal_send_buf_ok(0,64,0)==0);
 assert(ac4_metal_send_buf_ok(0x00100000u,64,0)==0);
 /* phase258 set-handle-count: documented max 255. */
 assert(ac4_metal_set_handle_count(0)==0);
 assert(ac4_metal_set_handle_count(20)==20);
 assert(ac4_metal_set_handle_count(255)==255);
 assert(ac4_metal_set_handle_count(256)==255);
 assert(ac4_metal_set_handle_count(0xffffffffu)==255);
 /* phase199 create-dir: readable terminated path only. */
 assert(ac4_metal_create_dir_path_ok(11,1)==1);
 assert(ac4_metal_create_dir_path_ok(511,1)==1);
 assert(ac4_metal_create_dir_path_ok(0,1)==0);
 assert(ac4_metal_create_dir_path_ok(-1,0)==0);
 assert(ac4_metal_create_dir_path_ok(11,0)==0);
 /* phase200 shell-execute: readable terminated name only. */
 assert(ac4_metal_shell_execute_file_ok(8,1)==1);
 assert(ac4_metal_shell_execute_file_ok(255,1)==1);
 assert(ac4_metal_shell_execute_file_ok(0,1)==0);
 assert(ac4_metal_shell_execute_file_ok(-1,0)==0);
 assert(ac4_metal_shell_execute_file_ok(8,0)==0);
 /* phase201 co-init: NULL reserved, known COINIT bits only. */
 assert(ac4_metal_co_init_ok(1,0)==1);
 assert(ac4_metal_co_init_ok(1,2)==1);
 assert(ac4_metal_co_init_ok(1,0xe)==1);
 assert(ac4_metal_co_init_ok(0,2)==0);
 assert(ac4_metal_co_init_ok(1,1)==0);
 assert(ac4_metal_co_init_ok(1,0x10)==0);
 assert(ac4_metal_co_init_ok(1,0xffffffffu)==0);
 /* phase202 proxy blanket: proxy + documented auth
  * services and levels only. */
 assert(ac4_metal_proxy_blanket_ok(1,10,0,3,3)==1);
 assert(ac4_metal_proxy_blanket_ok(1,0xffffffffu,
        0xffffffffu,0,0)==1);
 assert(ac4_metal_proxy_blanket_ok(1,0,2,6,4)==1);
 assert(ac4_metal_proxy_blanket_ok(0,10,0,3,3)==0);
 assert(ac4_metal_proxy_blanket_ok(1,3,0,3,3)==0);
 assert(ac4_metal_proxy_blanket_ok(1,10,3,3,3)==0);
 assert(ac4_metal_proxy_blanket_ok(1,10,0,7,3)==0);
 assert(ac4_metal_proxy_blanket_ok(1,10,0,3,5)==0);
 /* phase203 wgl: known DC + issued context only;
  * NULL context deselect stays legal. */
 assert(ac4_metal_wgl_ok(0,1,0,0x80001)==1);
 assert(ac4_metal_wgl_ok(0,0,0,0x80001)==0);
 assert(ac4_metal_wgl_ok(1,1,0x80001,0x80001)==1);
 assert(ac4_metal_wgl_ok(1,0,0,0x80001)==1);
 assert(ac4_metal_wgl_ok(1,0,0x80001,0x80001)==0);
 assert(ac4_metal_wgl_ok(1,1,0x1234,0x80001)==0);
 assert(ac4_metal_wgl_ok(2,0,0x80001,0x80001)==1);
 assert(ac4_metal_wgl_ok(2,0,0,0x80001)==0);
 assert(ac4_metal_wgl_ok(3,1,0x80001,0x80001)==0);
 /* phase204 load resource name: integer id or
  * readable string only; NULL never. */
 assert(ac4_metal_load_resource_name_ok(32512,0)==1);
 assert(ac4_metal_load_resource_name_ok(1,0)==1);
 assert(ac4_metal_load_resource_name_ok(0,1)==0);
 assert(ac4_metal_load_resource_name_ok(0x10000,1)==1);
 assert(ac4_metal_load_resource_name_ok(0x10000,0)==0);
 /* phase205 event source name: NULL server (local)
  * legal, present server and source must read. */
 assert(ac4_metal_event_source_name_ok(0,0,1)==1);
 assert(ac4_metal_event_source_name_ok(1,1,1)==1);
 assert(ac4_metal_event_source_name_ok(1,0,1)==0);
 assert(ac4_metal_event_source_name_ok(0,0,0)==0);
 assert(ac4_metal_event_source_name_ok(1,1,0)==0);
 /* phase206 reg name: NULL/empty root/default legal,
  * present unreadable name rejected. */
 assert(ac4_metal_reg_name_ok(0,0)==1);
 assert(ac4_metal_reg_name_ok(1,1)==1);
 assert(ac4_metal_reg_name_ok(1,0)==0);
 /* phase207 CreateDC driver: NULL/empty/DISPLAY
  * legal, present unreadable or other name rejected. */
 assert(ac4_metal_create_dc_driver_ok(0,0,0)==1);
 assert(ac4_metal_create_dc_driver_ok(1,1,1)==1);
 assert(ac4_metal_create_dc_driver_ok(1,0,1)==0);
 assert(ac4_metal_create_dc_driver_ok(1,1,0)==0);
 /* phase208 MessageBox: types 0..6 and NULL strings
  * legal, type 7..15 or unreadable strings rejected. */
 assert(ac4_metal_msgbox_ok(0,0,0,0,0)==1);
 assert(ac4_metal_msgbox_ok(6,1,1,1,1)==1);
 assert(ac4_metal_msgbox_ok(0x40,1,1,0,0)==1);
 assert(ac4_metal_msgbox_ok(7,1,1,1,1)==0);
 assert(ac4_metal_msgbox_ok(15,0,0,0,0)==0);
 assert(ac4_metal_msgbox_ok(0,1,0,0,0)==0);
 assert(ac4_metal_msgbox_ok(4,0,0,1,0)==0);
 /* phase209 CreateWindow: atom/readable class and
  * NULL/readable title legal, bogus class or present
  * unreadable title rejected. */
 assert(ac4_metal_create_window_ok(1,0,0)==1);
 assert(ac4_metal_create_window_ok(1,1,1)==1);
 assert(ac4_metal_create_window_ok(0,0,0)==0);
 assert(ac4_metal_create_window_ok(0,1,1)==0);
 assert(ac4_metal_create_window_ok(1,1,0)==0);
 /* phase210 RegisterClass: nonzero atom or readable
  * non-empty class name legal, atom 0 or unreadable/
  * empty class name rejected. */
 assert(ac4_metal_register_class_ok(1,0xc001,0,0)==1);
 assert(ac4_metal_register_class_ok(0,0,1,1)==1);
 assert(ac4_metal_register_class_ok(1,0,1,1)==0);
 assert(ac4_metal_register_class_ok(0,0,0,1)==0);
 assert(ac4_metal_register_class_ok(0,0,1,0)==0);
 /* phase211 UnregisterClass: issued atom matches
  * its class, atom 0 and other atoms do not. */
 assert(ac4_metal_unregister_atom_match(0xc001,0xc001)==1);
 assert(ac4_metal_unregister_atom_match(0xc001,0)==0);
 assert(ac4_metal_unregister_atom_match(0xc001,0xc002)==0);
 assert(ac4_metal_unregister_atom_match(0,0)==0);
 /* phase212 GetWindowLong: documented negative
  * indexes and stored slots 0..15 legal, other
  * indexes rejected. */
 assert(ac4_metal_window_long_index_ok(-21)==1);
 assert(ac4_metal_window_long_index_ok(-4)==1);
 assert(ac4_metal_window_long_index_ok(0)==1);
 assert(ac4_metal_window_long_index_ok(15)==1);
 assert(ac4_metal_window_long_index_ok(-1)==0);
 assert(ac4_metal_window_long_index_ok(-8)==0);
 assert(ac4_metal_window_long_index_ok(16)==0);
 assert(ac4_metal_guard_elem_end(0xffffffffu,16,48)==64);
 assert(ac4_metal_guard_elem_end(32,16,48)==48);
 assert(ac4_metal_vb_capacity(1600,0,16,16)==100);
 assert(ac4_metal_vb_capacity(1600,0,64,64)==25);
 assert(!ac4_metal_fetch_oob(0,50,100));
 assert(ac4_metal_fetch_oob(0,50,25));
 assert(!ac4_metal_fetch_oob(0,25,25));
 /* phase123 mixed-class slot: descriptor per-slot
  * stepFunction fetches per-vertex elems per instance.
  * 1600B VB stride16, need_i16 old instance cap100
  * (hi50 passed, fetched past allocation via need_v64
  * elem), new max-need64 stride64 cap25: hi50 OOB,
  * hi25 in bounds. Pure per-instance exact prior.
  * Step rate: min wins (largest span), 0 rate = 1. */
 assert(ac4_metal_guard_step(0,4)==4);
 assert(ac4_metal_guard_step(4,2)==2);
 assert(ac4_metal_guard_step(2,4)==2);
 assert(ac4_metal_guard_step(0,0)==1);
 assert(ac4_metal_vb_capacity(1600,0,16,16)==100);
 assert(!ac4_metal_fetch_oob(0,50,100));
 assert(ac4_metal_fetch_oob(0,50,25));
 assert(!ac4_metal_fetch_oob(0,25,25));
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
   /* shared resolver units (round18: sRGB SRV resolves to
    * the ASTC sRGB view, was reject-to-linear) */
   uint32_t rf=0;
   assert(ac4_metal_astc_resolve_view_format(78,204,0,1,204,77,&rf)
          ==AC4_VIEW_FMT_OVERRIDE&&rf==AC4_MTL_ASTC_4x4_SRGB);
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

 /* Round8 content helpers + host pixel model. */
 { /* DXGI 88 BGRX vs 91 BGRA sRGB (was swapped) */
   assert(ac4_metal_format_map(88,NULL)==AC4_MTL_BGRA8_UNORM);
   assert(ac4_metal_format_map(91,NULL)==AC4_MTL_BGRA8_UNORM_SRGB);
   assert(ac4_metal_format_map(93,NULL)==AC4_MTL_BGRA8_UNORM_SRGB);
   assert(ac4_metal_format_map(90,NULL)==AC4_MTL_BGRA8_UNORM);
   /* view subsets: SRV 2DARRAY arraySize in word d */
   uint32_t m=9,l=9,sl=9,n=9;
   assert(ac4_metal_view_subset(0,5,0,1,0,4,&m,&l,&sl,&n));
   assert(m==0&&l==1&&sl==0&&n==4); /* shadow cascades */
   assert(ac4_metal_view_subset(0,5,2,3,1,2,&m,&l,&sl,&n));
   assert(m==2&&l==3&&sl==1&&n==2);
   assert(ac4_metal_view_subset(2,5,3,2,1,0,&m,&l,&sl,&n));
   assert(m==3&&l==1&&sl==2&&n==1); /* RTV mip/slice */
   assert(ac4_metal_view_subset(0,10,1,0,6,2,&m,&l,&sl,&n));
   assert(m==1&&sl==6&&n==12); /* cube array faces */
   assert(ac4_metal_view_subset(0,7,2,3,0,0,&m,&l,&sl,&n));
   assert(sl==2&&n==3); /* MS array */
   assert(!ac4_metal_view_subset(0,1,0,0,0,0,&m,&l,&sl,&n));
   /* sampler filter: maximum is not comparison */
   uint32_t fd[5];
   ac4_metal_sampler_filter(0x95,fd); /* comparison linear */
   assert(fd[0]&&fd[1]&&fd[2]&&fd[3]&&!fd[4]);
   ac4_metal_sampler_filter(0x195,fd); /* maximum linear */
   assert(fd[0]&&fd[1]&&fd[2]&&!fd[3]);
   ac4_metal_sampler_filter(0x55,fd); assert(fd[4]&&!fd[3]);
   ac4_metal_sampler_filter(0,fd);
   assert(!fd[0]&&!fd[1]&&!fd[2]&&!fd[3]);
   /* border choice */
   assert(ac4_metal_border_choice(1,1,1,1)==2);
   assert(ac4_metal_border_choice(0,0,0,1)==1);
   assert(ac4_metal_border_choice(0,0,0,0)==0);
   /* clear key mip/slice identity */
   assert(ac4_metal_clear_key(0x1234,2,0)!=
          ac4_metal_clear_key(0x1234,0,0));
   assert(ac4_metal_clear_key_res(
       ac4_metal_clear_key(0x1234,2,3))==0x1234);
   /* round12 release-sweep model: pended clears of the
    * released resource (every mip/slice, both maps) go, other
    * resources' clears stay; raw-handle key never equals a
    * composite clear key (the round7 erase bug). */
   { uint64_t rtv[4]={ac4_metal_clear_key(0x1234,0,0),
       ac4_metal_clear_key(0x1234,2,3),
       ac4_metal_clear_key(0x5678,0,0),
       ac4_metal_clear_key(0x1234,1,0)};
     uint64_t dsv[2]={ac4_metal_clear_key(0x1234,0,0),
       ac4_metal_clear_key(0x5678,0,1)};
     int nr=0,nd=0;
     for(int i=0;i<4;i++)
       if(!ac4_metal_clear_key_for_res(rtv[i],0x1234)) rtv[nr++]=rtv[i];
     for(int i=0;i<2;i++)
       if(!ac4_metal_clear_key_for_res(dsv[i],0x1234)) dsv[nd++]=dsv[i];
     assert(nr==1&&rtv[0]==ac4_metal_clear_key(0x5678,0,0));
     assert(nd==1&&dsv[0]==ac4_metal_clear_key(0x5678,0,1));
     assert(ac4_metal_clear_key(0x1234,0,0)!=0x1234);
     assert(!ac4_metal_clear_key_for_res(
       ac4_metal_clear_key(0x5678,0,0),0x1234)); }
   /* strip-cut ranges */
   uint32_t idx[]={0,1,2,3,0xffff,4,5,6,0xffff,7,8};
   uint32_t rg[8];
   assert(ac4_metal_strip_ranges(idx,11,0xffff,3,rg,4)==2);
   /* phase105 skip-on-discard: evidence+slow only */
   assert(ac4_metal_skip_on_discard(1,201));
   assert(!ac4_metal_skip_on_discard(0,5000));
   assert(!ac4_metal_skip_on_discard(3,200));
   assert(!ac4_metal_skip_on_discard(3,15));
   assert(ac4_metal_skip_hold(1,2,0));
   assert(ac4_metal_skip_hold(1,2,89));
   assert(!ac4_metal_skip_hold(1,1,0));
   assert(!ac4_metal_skip_hold(1,2,90));
   assert(!ac4_metal_skip_hold(0,2,0));
   /* phase111 frame-CB gate: tiny CBs never set it */
   assert(ac4_metal_frame_cb(110)); assert(ac4_metal_frame_cb(16));
   assert(!ac4_metal_frame_cb(2)); assert(!ac4_metal_frame_cb(15));
   assert(ac4_metal_skip_hold_entry(1,3000));
   assert(!ac4_metal_skip_hold_entry(0,3000));
   assert(!ac4_metal_skip_hold_entry(1,500));
   assert(!ac4_metal_skip_hold_entry(1,15)); /* menu */
   /* phase112 inert skip frame: only 0-draw/0-dispatch
    * skip CBs drop; real/menu frames never do */
   assert(ac4_metal_skip_cb_drop(1,0,0));
   assert(!ac4_metal_skip_cb_drop(1,735,0));
   assert(!ac4_metal_skip_cb_drop(1,0,3));
   assert(!ac4_metal_skip_cb_drop(0,0,0));
   assert(ac4_metal_fault_q_candidate(1,1));
   assert(!ac4_metal_fault_q_candidate(0,124)); /* 1.06 undo */
   assert(!ac4_metal_fault_q_candidate(0,31));
   assert(ac4_metal_fault_q_threshold(1)==2);
   assert(ac4_metal_fault_q_threshold(0)==3);
   assert(ac4_metal_buf_pad(0x1)==4096);
   assert(ac4_metal_buf_pad(0x4)==4096);
   assert(ac4_metal_buf_pad(0x10)==0);
   assert(ac4_metal_buf_pad(0)==0);
   assert(rg[0]==0&&rg[1]==4&&rg[2]==5&&rg[3]==3);
   uint32_t idx2[]={0,1,2};
   assert(ac4_metal_strip_ranges(idx2,3,0xffff,3,rg,4)==1);
   assert(rg[0]==0&&rg[1]==3);
   /* topology classes */
   assert(ac4_metal_topology_class(4)==0);
   assert(ac4_metal_topology_class(12)==1);
   assert(ac4_metal_topology_class(33)==2);
 }
 { /* Pixel model: mask + blend + depth + clear coalesce +
    * decoupled present ordering, exact D3D semantics.
    * Framebuffer 2px, depth cleared 1, clear pended then
    * consumed as loadClear on bind (not a separate pass). */
   double fb[2][4]={{0,0,0,0},{0,0,0,0}};
   double dep[2]={1,1};
   int pending_clear=1; /* clear_action(0,draws)=pend */
   assert(ac4_metal_clear_action(0,7)==0);
   if(pending_clear){ fb[0][0]=fb[0][1]=fb[0][2]=0.25; fb[0][3]=1;
     fb[1][0]=fb[1][1]=fb[1][2]=0.25; fb[1][3]=1; pending_clear=0; }
   /* draw src red alpha .5, blend SrcAlpha/InvSrcAlpha,
    * mask RGB only (D3D 7 -> Metal 14), depth Less, z=.5 */
   for(int px=0;px<2;px++){
     double z=0.5; if(!(z<dep[px])) continue; dep[px]=z;
     double src[4]={1,0,0,0.5};
     uint32_t mm=ac4_metal_color_write_mask(0x7);
     int metal_bit[4]={8,4,2,1}; /* R G B A */
     for(int ch=0;ch<4;ch++) if(mm&metal_bit[ch]){
       double sf=src[3], df=1-src[3];
       fb[px][ch]=src[ch]*sf+fb[px][ch]*df;
     }
   }
   assert(fb[0][3]==1); /* alpha masked out, clear alpha kept */
   assert(fb[0][0]>0.62&&fb[0][0]<0.63); /* .5+.125 */
   assert(fb[0][1]==0.125);
   /* second draw z=.75 fails Less vs stored .5: no change */
   { double before=fb[0][0]; double z=0.75;
     if(z<dep[0]) fb[0][0]=9; assert(fb[0][0]==before); }
   /* decoupled present: frame CB discarded, blit CB queued
    * after reads newest completed swap content, never the
    * discarded frame; bound2 allows next blit to queue. */
   { int swap_content=1, screen=0, inflight=0;
     /* frame2 encoded, commit discards (sem bound) */
     int frame2_committed=0;
     if(frame2_committed) swap_content=2;
     /* present blit own CB, bound 2 */
     assert(inflight<2); inflight++; screen=swap_content;
     assert(screen==1); /* stale-but-valid, not garbage */
     inflight--; /* completion */
     swap_content=3; assert(inflight<2); screen=swap_content;
     assert(screen==3); }
 }
 /* Round13 pass-census helpers + model. */
 assert(ac4_metal_rt_size_bucket(0,0)==0);
 assert(ac4_metal_rt_size_bucket(256,256)==0);
 assert(ac4_metal_rt_size_bucket(257,256)==1);
 assert(ac4_metal_rt_size_bucket(512,512)==1);
 assert(ac4_metal_rt_size_bucket(1152,648)==2);
 assert(ac4_metal_rt_size_bucket(2048,2048)==3);
 assert(ac4_metal_rt_size_bucket(4096,2048)==4);
 assert(ac4_metal_pass_draw_bucket(0)==0);
 assert(ac4_metal_pass_draw_bucket(1)==1);
 assert(ac4_metal_pass_draw_bucket(8)==2);
 assert(ac4_metal_pass_draw_bucket(9)==3);
 assert(ac4_metal_pass_draw_bucket(64)==3);
 assert(ac4_metal_pass_draw_bucket(65)==4);
 assert(ac4_metal_is_ds_atlas(2048,2048));
 assert(ac4_metal_is_ds_atlas(4096,1024));
 assert(!ac4_metal_is_ds_atlas(1152,648));
 assert(!ac4_metal_is_ds_atlas(2048,1024));
 assert(ac4_metal_is_post_quad(1,1,6,1));
 assert(ac4_metal_is_post_quad(1,1,3,1));
 assert(!ac4_metal_is_post_quad(2,1,6,1)); /* MRT */
 assert(!ac4_metal_is_post_quad(1,2,6,1)); /* 2 draws */
 assert(!ac4_metal_is_post_quad(1,1,7,1));
 assert(!ac4_metal_is_post_quad(1,1,6,2)); /* instanced */
 assert(!ac4_metal_is_post_quad(0,1,6,1)); /* DS-only */
 assert(!ac4_metal_is_post_quad(1,0,0,0)); /* empty */
 assert(ac4_metal_dontcare_candidate(1,6,1,1));
 assert(ac4_metal_dontcare_candidate(1,3,1,1));
 assert(!ac4_metal_dontcare_candidate(0,6,1,1)); /* clear */
 assert(!ac4_metal_dontcare_candidate(1,7,1,1));
 assert(!ac4_metal_dontcare_candidate(1,6,0,1)); /* vp sub */
 assert(!ac4_metal_dontcare_candidate(1,6,1,0)); /* scissor */
 assert(!ac4_metal_dontcare_candidate(1,0,1,1));
 assert(ac4_metal_store_wasted(1,0,0));
 assert(!ac4_metal_store_wasted(0,0,0)); /* no pending write */
 assert(!ac4_metal_store_wasted(1,1,0)); /* sampled/copied */
 assert(!ac4_metal_store_wasted(1,0,1)); /* next pass Loads */
 assert(!ac4_metal_store_learned(0));
 assert(!ac4_metal_store_learned(1));
 assert(ac4_metal_store_learned(2));
 assert(ac4_metal_store_learned(5));
 assert(!ac4_metal_stencil_dc_learned(1));
 assert(ac4_metal_stencil_dc_learned(2));
 /* Phase356 depth-unused: disabled/ALWAYS+nowrite never
  * consume loaded depth; write or compare 2..7 does. */
 assert(!ac4_metal_depth_used(0,1,2)); /* disabled */
 assert(!ac4_metal_depth_used(1,0,8)); /* ALWAYS, no write */
 assert(!ac4_metal_depth_used(1,0,0)); /* default ALWAYS */
 assert(ac4_metal_depth_used(1,1,8));  /* writes depth */
 assert(ac4_metal_depth_used(1,0,2));  /* LESS reads depth */
 assert(ac4_metal_depth_used(1,0,7));  /* GEQUAL reads */
 assert(!ac4_metal_depth_dc_learned(1));
 assert(ac4_metal_depth_dc_learned(2));
 assert(ac4_metal_vb_capacity(1560,0,64,64)==24);
 assert(ac4_metal_fetch_oob(0,24,24)==0);
 assert(ac4_metal_fetch_oob(0,25,24)==1);
 /* Phase360 CS placeholder mask: parsed = declared minus
  * bound, unparsed = full width minus bound, width caps
  * buf/tex 31 / sampler 16, bound-everything = none. */
 assert(ac4_metal_cs_placeholder_mask(0x7,0x2,1,0x7fffffffu)==0x5);
 assert(ac4_metal_cs_placeholder_mask(0x7,0x7,1,0x7fffffffu)==0);
 assert(ac4_metal_cs_placeholder_mask(0,0,0,0xffffu)==0xffffu);
 assert(ac4_metal_cs_placeholder_mask(0xffffffffu,0,1,0x7fffffffu)==0x7fffffffu);
 assert(ac4_metal_cs_placeholder_mask(0x3,0x1,0,0xffffu)==0xfffeu);
 assert(ac4_metal_cs_placeholder_mask(1u<<30,0,1,0x7fffffffu)==(1u<<30));
 assert(ac4_metal_cs_placeholder_mask(0x5,0x5,0,0x7fffffffu)==0x7ffffffau);
 /* Phase361 res replace: fresh handle / same object exact
  * prior, different object under a live handle is stale. */
 assert(ac4_metal_res_replace_stale(0,0)==0);
 assert(ac4_metal_res_replace_stale(0,1)==0);
 assert(ac4_metal_res_replace_stale(1,1)==0);
 assert(ac4_metal_res_replace_stale(1,0)==1);
 assert(ac4_metal_sample_mask_class(0xffffffffu)==0);
 assert(ac4_metal_sample_mask_class(0)==1);
 assert(ac4_metal_sample_mask_class(0x5)==2);
 assert(ac4_metal_sample_mask_class(0xfffffffeu)==2);
 assert(ac4_metal_ib_cache_hit(0x1234,0x1234));
 assert(!ac4_metal_ib_cache_hit(0x1234,0x5678));
 assert(!ac4_metal_ib_cache_hit(0,0));
 assert(ac4_metal_ib_cache_stale(0x1234,0x9000,0x1234,0x9000));
 assert(ac4_metal_ib_cache_stale(0x1234,0x9000,0x7777,0x9000));
 assert(!ac4_metal_ib_cache_stale(0x1234,0x9000,0x7777,0x8888));
 assert(!ac4_metal_ib_cache_stale(0,0,0x1234,0x9000));
 { /* Pass census model: histogram + post-quad + dontcare
    * over a synthetic frame (clear-only, post quad with
    * Load, DS atlas geometry, MRT, big scene pass). */
   struct { uint32_t ncolor,has_ds,any_load,any_clear,w,h;
            uint64_t draws; uint32_t maxv,firstv,inst;
            int vp_full,sc_full; } fr[5]={
     {1,0,0,1,1152,648,0,0,0,0,1,1},       /* clear-only */
     {1,0,1,0,1152,648,1,6,6,1,1,1},       /* post quad */
     {0,1,0,1,4096,1024,40,900,900,1,1,1}, /* DS atlas */
     {4,1,1,0,576,324,12,300,6,1,1,1},     /* MRT, quad 1st */
     {1,1,1,0,1152,648,300,5000,5000,1,1,1}}; /* scene */
   uint64_t hist[5]={0,0,0,0,0},post=0,dc=0,atlas=0,small=0;
   for(int i=0;i<5;i++){
     hist[ac4_metal_pass_draw_bucket(fr[i].draws)]++;
     if(ac4_metal_is_post_quad(fr[i].ncolor,fr[i].draws,
         fr[i].maxv,fr[i].inst)) post++;
     if(ac4_metal_dontcare_candidate(fr[i].any_load,
         fr[i].firstv,fr[i].vp_full,fr[i].sc_full)) dc++;
     if(!fr[i].ncolor&&fr[i].has_ds){
       if(ac4_metal_is_ds_atlas(fr[i].w,fr[i].h)) atlas++;
       else small++; } }
   assert(hist[0]==1&&hist[1]==1&&hist[2]==0&&hist[3]==2&&
          hist[4]==1);
   assert(post==1); /* only the single-RT quad pass */
   assert(dc==2); /* post quad + MRT quad-first, not scene */
   assert(atlas==1&&small==0); }
 { /* Sample-mask cache model: per-encoder last-seen. */
   uint32_t bc=0; int valid=0; uint64_t chg=0,red=0,nonfull=0;
   uint32_t masks[5]={0xffffffffu,0xffffffffu,0x5,0x5,0};
   for(int i=0;i<5;i++){
     if(!valid||bc!=masks[i]){ bc=masks[i]; valid=1; chg++; }
     else red++;
     if(ac4_metal_sample_mask_class(masks[i])) nonfull++; }
   assert(chg==3&&red==2&&nonfull==3);
   valid=0; /* encoder end resets validity, not the value */
   if(!valid||bc!=0){ bc=0; valid=1; chg++; }
   assert(chg==4); }
 { /* IB cache model: hit/miss/release invalidation. */
   uint32_t ch=0,cr=0; uint64_t hit=0,miss=0;
   uint32_t seq[4]={0x1000,0x1000,0x2000,0x1000};
   for(int i=0;i<4;i++){
     if(ac4_metal_ib_cache_hit(ch,seq[i])) hit++;
     else { miss++; ch=seq[i]; cr=seq[i]+0x8000; } }
   assert(hit==1&&miss==3);
   if(ac4_metal_ib_cache_stale(ch,cr,0x9999,0x9000)){
     ch=0; cr=0; }
   assert(ch==0); /* resource release invalidates */
   assert(!ac4_metal_ib_cache_hit(ch,0x1000)); }
 /* Round14 geometry/streaming helpers + models. */
 assert(ac4_metal_map_read_only(1));
 assert(!ac4_metal_map_read_only(3));
 assert(ac4_metal_ring_align(0)==256);
 assert(ac4_metal_ring_align(1)==256);
 assert(ac4_metal_ring_align(257)==512);
 /* CB rename except READ; VB/IB discard only, cap 2MB;
  * SRV/UAV-shared never renames. */
 assert(ac4_metal_map_rename(0x4,4,4096));
 assert(ac4_metal_map_rename(0x4,2,4096));
 assert(!ac4_metal_map_rename(0x4,1,4096));
 assert(ac4_metal_map_rename(0x1,4,65536));
 assert(ac4_metal_map_rename(0x2,4,2u<<20));
 assert(!ac4_metal_map_rename(0x2,4,(2u<<20)+1));
 assert(!ac4_metal_map_rename(0x1,5,65536)); /* no-overwrite */
 assert(!ac4_metal_map_rename(0x1,2,65536)); /* partial write */
 assert(!ac4_metal_map_rename(0x1|0x8,4,65536)); /* SRV shared */
 assert(!ac4_metal_map_rename(0x80,4,65536)); /* UAV only */
 assert(ac4_metal_update_rename(0x4,65536));
 assert(ac4_metal_update_rename(0x1,1u<<20));
 assert(!ac4_metal_update_rename(0x1,(2u<<20)+1));
 assert(!ac4_metal_update_rename(0x2|0x80,4096));
 assert(!ac4_metal_update_rename(0x8,4096));
 assert(ac4_metal_topo_bucket(1)==0);
 assert(ac4_metal_topo_bucket(2)==1&&ac4_metal_topo_bucket(3)==1);
 assert(ac4_metal_topo_bucket(5)==2);
 assert(ac4_metal_topo_bucket(4)==3);
 assert(ac4_metal_topo_bucket(33)==4&&ac4_metal_topo_bucket(0)==4);
 assert(ac4_metal_tex_create_class(0x8,0,0)==0);
 assert(ac4_metal_tex_create_class(0x28,0,0)==1); /* SRV|RTV */
 assert(ac4_metal_tex_create_class(0x40,0,0)==1); /* DSV */
 assert(ac4_metal_tex_create_class(0x8,2,0)==2); /* dynamic */
 assert(ac4_metal_tex_create_class(0,3,0)==2); /* staging */
 assert(ac4_metal_tex_create_class(0x8,0,0x10000)==2);
 assert(ac4_metal_sampler_is_comparison(0x80));
 assert(ac4_metal_sampler_is_comparison(0x95)); /* cmp+linear */
 assert(!ac4_metal_sampler_is_comparison(0x180)); /* maximum */
 assert(!ac4_metal_sampler_is_comparison(0x15));
 assert(ac4_metal_lod_bias_nonzero(0.5f));
 assert(ac4_metal_lod_bias_nonzero(-2.0f));
 assert(!ac4_metal_lod_bias_nonzero(0.0f));
 { /* Dynamic rename model: discard map gets a fresh slice,
    * the in-flight draw keeps the old slice bytes, the next
    * draw binds the new slice; READ map preserves it. */
   uint8_t ring[1024]; memset(ring,0,sizeof ring);
   uint32_t cursor=0; int ring_valid=0; uint32_t slice_off=0;
   /* frame1 discard VB 64B */
   assert(ac4_metal_map_rename(0x1,4,64));
   slice_off=cursor; cursor+=ac4_metal_ring_align(64);
   memset(ring+slice_off,0x11,64); ring_valid=1;
   uint32_t draw1_off=slice_off;
   /* frame2 discard while frame1 in flight */
   slice_off=cursor; cursor+=ac4_metal_ring_align(64);
   memset(ring+slice_off,0x22,64);
   assert(ring[draw1_off]==0x11); /* not overwritten */
   assert(ring[slice_off]==0x22);
   /* READ map: preserve, no allocation */
   uint32_t before=cursor;
   assert(ac4_metal_map_read_only(1));
   assert(cursor==before&&ring_valid&&ring[slice_off]==0x22);
   /* UpdateSubresource rename: fresh slice, old intact */
   assert(ac4_metal_update_rename(0x4,64));
   uint32_t upd_off=cursor; cursor+=ac4_metal_ring_align(64);
   memset(ring+upd_off,0x33,64);
   assert(ring[slice_off]==0x22&&ring[upd_off]==0x33); }
 { /* Strip scan model: clean strip = single draw, cut
    * strip splits exactly as round8 helper. */
   uint32_t clean[6]={0,1,2,3,4,5};
   uint32_t cutidx[7]={0,1,2,0xffff,3,4,5};
   int has=0; for(int i=0;i<6;i++) if(clean[i]==0xffff) has=1;
   assert(!has);
   has=0; for(int i=0;i<7;i++) if(cutidx[i]==0xffff) has=1;
   assert(has);
   uint32_t ranges[8];
   uint32_t nr=ac4_metal_strip_ranges(cutidx,7,0xffff,3,ranges,4);
   assert(nr==2&&ranges[0]==0&&ranges[1]==3&&
          ranges[2]==4&&ranges[3]==3); }
 { /* Geometry census model. */
   uint64_t verts=0,inst=0,instanced=0;
   struct{uint32_t v,i,topo;} dr[3]={{300,1,4},{6,40,4},{100,1,5}};
   for(int i=0;i<3;i++){ verts+=(uint64_t)dr[i].v*dr[i].i;
     inst+=dr[i].i; if(dr[i].i>1) instanced++; }
   assert(verts==640&&inst==42&&instanced==1); }
 /* Round16 scene census helpers + MinLOD/unforwarded stub. */
 { const char *water="// RDEF bindings: WaterNormal_0(type3@0), "
     "g_AmbientCubeTexture(type3@13)\nstruct X{float4 o0 "
     "[[color(0)]]; float4 o1 [[color(1)]];}; WaterNormal "
     "in body must not add classes";
   assert(ac4_metal_shader_class_flags(water)==AC4_CLS_WATER);
   assert(ac4_metal_color_outputs(water)==2);
   const char *clut="// RDEF bindings: ClutterParamscb(type0@2)\n";
   assert(ac4_metal_shader_class_flags(clut)==AC4_CLS_CLUTTER);
   const char *mix="// RDEF bindings: OceanCompParticlesConstscb"
     "(type0@1), ScreenSpaceReflectionConstantscb(type0@2), "
     "InputTextureOriginalGbuffer0(type3@0), TerrainDiffuse0_0"
     "(type3@1), g_ParticleShadowTexture(type3@2)\n"
     "[[color(3)]] [[color(0)]]";
   assert(ac4_metal_shader_class_flags(mix)==
     (AC4_CLS_WATER|AC4_CLS_REFLECT|AC4_CLS_GBUFFER|
      AC4_CLS_TERRAIN|AC4_CLS_PARTICLE));
   assert(ac4_metal_color_outputs(mix)==4);
   assert(ac4_metal_shader_class_flags("no header WaterNormal")==0);
   assert(ac4_metal_shader_class_flags(NULL)==0);
   assert(ac4_metal_color_outputs(NULL)==0);
   assert(ac4_metal_mrt_mismatch(4,1));
   assert(!ac4_metal_mrt_mismatch(2,2));
   assert(!ac4_metal_mrt_mismatch(0,0));
   assert(ac4_metal_draw_size_bucket(6)==0);
   assert(ac4_metal_draw_size_bucket(100)==1);
   assert(ac4_metal_draw_size_bucket(1000)==2);
   assert(ac4_metal_draw_size_bucket(10000)==3);
   assert(ac4_metal_draw_size_bucket(10001)==4);
   assert(ac4_metal_instance_bucket(1)==0);
   assert(ac4_metal_instance_bucket(16)==1);
   assert(ac4_metal_instance_bucket(256)==2);
   assert(ac4_metal_instance_bucket(257)==3);
   assert(ac4_metal_cull_bucket(1)==0);
   assert(ac4_metal_cull_bucket(2)==1);
   assert(ac4_metal_cull_bucket(3)==2);
   assert(ac4_metal_cull_bucket(0)==3);
   assert(ac4_metal_depth_class(1,1)==0);
   assert(ac4_metal_depth_class(1,0)==1);
   assert(ac4_metal_depth_class(0,1)==2);
   assert(ac4_metal_minlod_nonzero(2.5f));
   assert(!ac4_metal_minlod_nonzero(0.0f)); }
 { /* MinLOD truthful store + unforwarded counters (stub). */
   Ac4MetalStats before, after;
   ac4_metal_stats(&before);
   ac4_metal_ctx_set_resource_min_lod(0xC0,0x8000,2.5f);
   ac4_metal_ctx_set_resource_min_lod(0xC0,0x8000,0.0f);
   assert(ac4_metal_ctx_get_resource_min_lod(0xC0,0x8000)==0.0f);
   ac4_metal_ctx_set_resource_min_lod(0xC0,0x8000,1.5f);
   assert(ac4_metal_ctx_get_resource_min_lod(0xC0,0x8000)==1.5f);
   assert(ac4_metal_ctx_get_resource_min_lod(0xC0,0x9999)==0.0f);
   ac4_metal_ctx_note_unforwarded(0xC0,AC4_UNFWD_DRAW_AUTO);
   ac4_metal_ctx_note_unforwarded(0xC0,AC4_UNFWD_DRAW_INDIRECT);
   ac4_metal_ctx_note_unforwarded(0xC0,
       AC4_UNFWD_DISPATCH_INDIRECT);
   ac4_metal_ctx_note_unforwarded(0xC0,AC4_UNFWD_SO_TARGETS);
   ac4_metal_ctx_note_unforwarded(0xC0,
       AC4_UNFWD_COPY_STRUCTURE_COUNT);
   ac4_metal_ctx_note_unforwarded(0xC0,AC4_UNFWD_SET_PREDICATION);
   ac4_metal_ctx_note_unforwarded(0xC0,999);
   ac4_metal_stats(&after);
   assert(after.minlod_set-before.minlod_set==3);
   assert(after.minlod_nonzero-before.minlod_nonzero==2);
   assert(after.minlod_get-before.minlod_get==3);
   assert(after.unfwd_draw_auto-before.unfwd_draw_auto==1);
   assert(after.unfwd_draw_indirect-
          before.unfwd_draw_indirect==1);
   assert(after.unfwd_dispatch_indirect-
          before.unfwd_dispatch_indirect==1);
   assert(after.unfwd_so_targets-before.unfwd_so_targets==1);
   assert(after.unfwd_copy_structure-
          before.unfwd_copy_structure==1);
   assert(after.unfwd_predication-before.unfwd_predication==1); }
 /* Round17 compute helpers + init-count stub. */
 { assert(ac4_metal_cs_class(0x721a1299u)==1);
   assert(ac4_metal_cs_class(0x49984a2au)==1); /* was unskipped */
   assert(ac4_metal_cs_class(0xeaeb6197u)==1);
   assert(ac4_metal_cs_class(0x16d7116cu)==2);
   assert(ac4_metal_cs_class(0x574e30beu)==3);
   assert(ac4_metal_cs_class(0x2cc567b3u)==4);
   assert(ac4_metal_cs_class(0x08b6c611u)==5);
   assert(ac4_metal_cs_class(0x0f0a91deu)==6);
   assert(ac4_metal_cs_class(0x14547bf6u)==0);
   assert(ac4_metal_dispatch_zero(0,1,1));
   assert(ac4_metal_dispatch_zero(1,0,1));
   assert(!ac4_metal_dispatch_zero(1,1,1));
   assert(ac4_metal_tg_bucket(64)==0);
   assert(ac4_metal_tg_bucket(256)==1);
   assert(ac4_metal_tg_bucket(512)==2);
   assert(ac4_metal_tg_bucket(1024)==3);
   /* view subrange: 100 elems x16B at off 160 in 64KB */
   assert(ac4_metal_view_len_bytes(65536,160,100,16)==1600);
   assert(ac4_metal_view_len_bytes(65536,160,0,16)==65376);
   assert(ac4_metal_view_len_bytes(100,160,100,16)==0);
   assert(ac4_metal_view_len_bytes(65536,0,100000,16)==65536);
   assert(ac4_metal_bufinfo_count(100,1600,16)==100);
   assert(ac4_metal_bufinfo_count(0,1600,16)==100);
   assert(ac4_metal_bufinfo_count(0,1600,0)==0);
   { uint32_t prev[2]={7,9}, cur[3]={1,9,2}, cur2[2]={1,2};
     assert(ac4_metal_hazard_overlap(prev,2,cur,3));
     assert(!ac4_metal_hazard_overlap(prev,2,cur2,2));
     assert(!ac4_metal_hazard_overlap(prev,0,cur,3)); } }
 { Ac4MetalStats before, after; ac4_metal_stats(&before);
   ac4_metal_ctx_note_uav_init_counts(0xC0,3);
   ac4_metal_ctx_note_uav_init_counts(0xC0,0);
   ac4_metal_stats(&after);
   assert(after.cs_uav_init_counts-
          before.cs_uav_init_counts==3); }

 /* Round18 texture formats/ASTC/sampler/mips/residency. */
 { int a=0;
   /* BC census classes + linear counterparts */
   assert(ac4_metal_bc_family(71)==1&&ac4_metal_bc_family(72)==1);
   assert(ac4_metal_bc_family(75)==2&&ac4_metal_bc_family(83)==5);
   assert(ac4_metal_bc_family(95)==6&&ac4_metal_bc_family(99)==7);
   assert(ac4_metal_bc_family(28)==0);
   assert(ac4_metal_bc_linear_of(72)==71);
   assert(ac4_metal_bc_linear_of(75)==74);
   assert(ac4_metal_bc_linear_of(76)==77);
   assert(ac4_metal_bc_linear_of(28)==28);
   /* sRGB BC placeholder = ASTC sRGB; BC2 sRGB mapped */
   assert(ac4_metal_format_map(72,&a)==AC4_MTL_ASTC_6x6_SRGB&&a);
   assert(ac4_metal_format_map(75,&a)==AC4_MTL_ASTC_6x6_SRGB&&a);
   assert(ac4_metal_format_map(78,&a)==AC4_MTL_ASTC_6x6_SRGB&&a);
   assert(ac4_metal_format_map(99,&a)==AC4_MTL_ASTC_4x4_SRGB&&a);
   assert(ac4_metal_format_map(71,&a)==AC4_MTL_ASTC_6x6&&a);
   assert(ac4_metal_format_map(85,NULL)==AC4_MTL_B5G6R5_UNORM);
   assert(ac4_metal_format_map(86,NULL)==AC4_MTL_B5G5R5A1_UNORM);
   assert(ac4_metal_astc_srgb_of(208)==190);
   assert(ac4_metal_astc_linear_of(190)==208);
   assert(ac4_metal_astc_is_srgb(186)&&!ac4_metal_astc_is_srgb(204));
   { uint32_t bw=0,bh=0;
     assert(ac4_metal_astc_block_for_format(190,&bw,&bh)&&bw==6); }
   /* sRGB SRV of linear ASTC resource resolves sRGB view */
   { uint32_t res=0;
     assert(ac4_metal_astc_resolve_view_format(72,208,0,1,208,71,
            &res)==AC4_VIEW_FMT_OVERRIDE&&res==190);
     assert(ac4_metal_astc_resolve_view_format(71,208,0,1,208,71,
            &res)==AC4_VIEW_FMT_OVERRIDE&&res==208);
     assert(ac4_metal_astc_resolve_view_format(0,190,0,1,190,72,
            &res)==AC4_VIEW_FMT_OVERRIDE&&res==190);
     assert(ac4_metal_astc_resolve_view_format(78,204,0,1,204,76,
            &res)==AC4_VIEW_FMT_OVERRIDE&&res==186);
     /* wrong family / non-SRV sRGB / placeholder gate reject */
     assert(ac4_metal_astc_resolve_view_format(78,208,0,1,208,71,
            &res)==AC4_VIEW_FMT_REJECT);
     assert(ac4_metal_astc_resolve_view_format(72,208,2,1,208,71,
            &res)==AC4_VIEW_FMT_REJECT);
     assert(ac4_metal_astc_resolve_view_format(72,208,0,0,208,71,
            &res)==AC4_VIEW_FMT_REJECT); }
   /* anisotropy: field honoured only for aniso filters */
   assert(ac4_metal_sampler_anisotropy(0x15,16)==1);
   assert(ac4_metal_sampler_anisotropy(0x55,16)==16);
   assert(ac4_metal_sampler_anisotropy(0xd5,8)==8);
   assert(ac4_metal_sampler_anisotropy(0x55,0)==1);
   assert(ac4_metal_sampler_anisotropy(0x55,99)==16);
   assert(ac4_metal_sampler_is_minmax(0x115));
   assert(ac4_metal_sampler_is_minmax(0x195));
   assert(!ac4_metal_sampler_is_minmax(0x95));
   /* mip geometry: BC typeless + BGRA sRGB no longer dropped */
   { uint32_t row=0,rows=0;
     assert(ac4_metal_dxgi_mip_geom(70,64,64,&row,&rows)&&
            row==128&&rows==16);
     assert(ac4_metal_dxgi_mip_geom(91,64,32,&row,&rows)&&
            row==256&&rows==32);
     assert(ac4_metal_dxgi_mip_geom(75,64,64,&row,&rows)&&
            row==256&&rows==16);
     assert(!ac4_metal_dxgi_mip_geom(0,64,64,&row,&rows)); }
   /* CheckFormatSupport truth */
   { uint32_t bc=ac4_metal_dxgi_format_support(71);
     assert(bc&0x200u);            /* shader sample */
     assert(!(bc&0x4000u));        /* no render target */
     assert(!(bc&0x8000u));        /* no blend */
     assert(!(bc&0x2000u));        /* no mip autogen */
     assert(!(bc&0x10000u));       /* no depth stencil */
     uint32_t rgba=ac4_metal_dxgi_format_support(28);
     assert((rgba&0x4000u)&&(rgba&0x2000u)&&(rgba&0x200u));
     uint32_t dep=ac4_metal_dxgi_format_support(45);
     assert((dep&0x10000u)&&!(dep&0x4000u));
     uint32_t iu=ac4_metal_dxgi_format_support(30);
     assert((iu&0x100u)&&!(iu&0x200u)&&!(iu&0x8000u));
     assert(ac4_metal_dxgi_format_support(0)==0);
     assert(ac4_metal_dxgi_format_support(999)==0); }
   assert(ac4_metal_mtl_is_integer(AC4_MTL_RGBA8_UINT));
   assert(!ac4_metal_mtl_is_integer(AC4_MTL_RGBA8_UNORM));
   /* 3D chain: 4x4x4 + 2x2x2 + 1x1x1 at 4B */
   assert(ac4_metal_tex3d_chain_bytes(4,4,4,3,4)==(64+8+1)*4); }
 { /* portable census parity: BC5 normal class, sampler
    * aniso suppression, genmips integer skip */
   Ac4MetalStats before,after; ac4_metal_stats(&before);
   Ac4Tex2DDesc bc5={64,64,1,1,83,1,0,0,8,0,0x81,0};
   ac4_metal_create_texture2d(0x18000,&bc5,NULL,0,0);
   uint32_t sw[13]={0x15,1,1,1,0xbf800000u,16,2,0,0,0,0,0,
                    0x7f7fffffu}; /* linear, bias-1, aniso16 */
   ac4_metal_create_state(0x18001,3,sw,13);
   sw[0]=0x55; sw[4]=0x3f800000u; /* aniso, bias+1 */
   ac4_metal_create_state(0x18002,3,sw,13);
   Ac4Tex2DDesc iu={64,64,3,1,30,1,0,0,8,0,0,0};
   ac4_metal_create_texture2d(0x18003,&iu,NULL,0,0);
   ac4_metal_ctx_generate_mips(0xC0,0x18003);
   ac4_metal_stats(&after);
   assert(after.bc5_creates-before.bc5_creates==1);
   assert(after.tex_genmips_misc-before.tex_genmips_misc==1);
   assert(after.tex_res_clamp_misc-before.tex_res_clamp_misc==1);
   assert(after.sampler_aniso_suppressed-
          before.sampler_aniso_suppressed==1);
   assert(after.sampler_aniso_true-before.sampler_aniso_true==1);
   assert(after.sampler_bias_neg-before.sampler_bias_neg==1);
   assert(after.sampler_bias_pos-before.sampler_bias_pos==1);
   assert(after.genmips_calls-before.genmips_calls==1);
   assert(after.genmips_skip-before.genmips_skip==1); }
 { /* round19 vertex/layout/scissor/state helpers */
   assert(ac4_metal_dxgi_vertex_bytes(2)==16);
   assert(ac4_metal_dxgi_vertex_bytes(6)==12);
   assert(ac4_metal_dxgi_vertex_bytes(28)==4);
   assert(ac4_metal_dxgi_vertex_bytes(65)==1);
   assert(ac4_metal_dxgi_vertex_bytes(85)==2);
   assert(ac4_metal_dxgi_vertex_bytes(91)==4);
   assert(ac4_metal_dxgi_vertex_bytes(93)==4); /* BGRX sRGB */
   assert(ac4_metal_dxgi_vertex_bytes(115)==2); /* B4G4R4A4 */
   assert(ac4_metal_dxgi_vertex_bytes(71)==0); /* BC1 */
   assert(ac4_metal_vertex_format_class(6)==0);
   assert(ac4_metal_vertex_format_class(28)==0);
   assert(ac4_metal_vertex_format_class(29)==1); /* sRGB */
   assert(ac4_metal_vertex_format_class(25)==1);
   assert(ac4_metal_vertex_format_class(85)==1);
   assert(ac4_metal_vertex_format_class(91)==1);
   assert(ac4_metal_vertex_format_class(71)==2);
   assert(ac4_metal_vertex_format_class(999)==2);
   /* APPEND: pos float3 + uv float2 append + colour
    * append on slot0; instance float4 append slot1
    * starts at 0; explicit offset moves cursor. */
   Ac4InputElem el[5]={{6,0,0,0,0},{16,0,0xffffffffu,0,0},
     {28,0,0xffffffffu,0,0},{2,1,0xffffffffu,1,1},
     {41,0,32,0,0}};
   assert(ac4_metal_resolve_append(el,5)==3);
   assert(el[1].offset==12&&el[2].offset==20);
   assert(el[3].offset==0&&el[4].offset==32);
   Ac4InputElem el2[2]={{41,0,32,0,0},{41,0,0xffffffffu,0,0}};
   assert(ac4_metal_resolve_append(el2,2)==1);
   assert(el2[1].offset==36);
   assert(ac4_metal_resolve_append(NULL,3)==0);
   /* scissor intersection: negative left, partial,
    * empty, off-target, full */
   uint32_t xywh[4];
   assert(ac4_metal_scissor_clip(-100,0,100,50,200,100,xywh));
   assert(xywh[0]==0&&xywh[1]==0&&xywh[2]==100&&xywh[3]==50);
   assert(ac4_metal_scissor_clip(150,50,300,300,200,100,xywh));
   assert(xywh[0]==150&&xywh[2]==50&&xywh[3]==50);
   assert(!ac4_metal_scissor_clip(0,0,0,0,200,100,xywh));
   assert(!ac4_metal_scissor_clip(200,0,300,50,200,100,xywh));
   assert(!ac4_metal_scissor_clip(-300,-300,-1,-1,200,100,xywh));
   assert(ac4_metal_scissor_clip(0,0,200,100,200,100,xywh));
   assert(xywh[2]==200&&xywh[3]==100);
   assert(ac4_metal_patch_ctrl_pts(33)==1);
   assert(ac4_metal_patch_ctrl_pts(64)==32);
   assert(ac4_metal_patch_ctrl_pts(4)==0);
   /* state masks */
   uint32_t rw[10]={2,1,0,0,0,0,0,1,1,0}; /* wire,cull-none,
     clip-off,scissor,msaa */
   assert(ac4_metal_state19_mask(2,rw,10)==31);
   uint32_t bw[18]={0}; bw[0]=1; bw[1]=1; bw[3]=16;
   assert(ac4_metal_state19_mask(0,bw,18)==7);
   uint32_t dw[14]={1,1,2,1,0xff,0xff,1,1,1,8,1,1,1,8};
   assert(ac4_metal_state19_mask(1,dw,14)==1);
   assert(ac4_metal_state19_mask(2,NULL,0)==0); }
 { /* round19 portable census parity: layout append/
    * inst/approx/unknown/slot/mixed + state creates */
   Ac4MetalStats before,after; ac4_metal_stats(&before);
   Ac4InputElem el[4]={{6,0,0,0,0},{85,0,0xffffffffu,0,0},
     {999,17,0,1,4},{28,0,24,1,1}};
   ac4_metal_create_input_layout_elems(0x19000,el,4,0x19);
   uint32_t rw[10]={3,3,0,0,0,0,0,1,0,0};
   ac4_metal_create_state(0x19001,2,rw,10);
   uint32_t bw[18]={0}; bw[0]=1; bw[3]=18;
   ac4_metal_create_state(0x19002,0,bw,18);
   uint32_t dw[14]={1,1,2,1,0xff,0xff,1,1,1,8,1,1,1,8};
   ac4_metal_create_state(0x19003,1,dw,14);
   ac4_metal_stats(&after);
   assert(after.layout_creates-before.layout_creates==1);
   assert(after.layout_elems-before.layout_elems==4);
   assert(after.layout_append-before.layout_append==1);
   assert(after.layout_inst_elems-before.layout_inst_elems==2);
   assert(after.layout_step_gt1-before.layout_step_gt1==1);
   assert(after.layout_approx_fmt-before.layout_approx_fmt==1);
   assert(after.layout_unknown_fmt-before.layout_unknown_fmt==1);
   assert(after.layout_slot_ge16-before.layout_slot_ge16==1);
   assert(after.layout_mixed_class-before.layout_mixed_class==1);
   assert(after.raster_depthclip_off-
          before.raster_depthclip_off==1);
   assert(after.raster_scissor-before.raster_scissor==1);
   assert(after.blend_a2c-before.blend_a2c==1);
   assert(after.blend_dual_src-before.blend_dual_src==1);
   assert(after.depth_stencil_on-before.depth_stencil_on==1); }
 { /* round20 query/map/sub/state-key helpers */
   assert(ac4_metal_query_data_size(0)==4);
   assert(ac4_metal_query_data_size(1)==8);
   assert(ac4_metal_query_data_size(2)==8);
   assert(ac4_metal_query_data_size(3)==16);
   assert(ac4_metal_query_data_size(4)==88);
   assert(ac4_metal_query_data_size(5)==4);
   assert(ac4_metal_query_data_size(6)==16);
   assert(ac4_metal_query_data_size(7)==4);
   assert(ac4_metal_query_data_size(11)==16);
   assert(ac4_metal_query_data_size(15)==4);
   assert(ac4_metal_query_data_size(99)==0);
   assert(ac4_metal_query_bucket(0)==0);
   assert(ac4_metal_query_bucket(1)==1);
   assert(ac4_metal_query_bucket(5)==5);
   assert(ac4_metal_query_bucket(7)==5);
   assert(ac4_metal_query_bucket(6)==6);
   assert(ac4_metal_query_bool_value(0)==1);
   assert(ac4_metal_query_bool_value(5)==1);
   assert(ac4_metal_query_bool_value(7)==0);
   assert(ac4_metal_query_bool_value(12)==0);
   assert(ac4_metal_query_bool_value(1)==-1);
   assert(ac4_metal_map_flag_mask(0)==0);
   assert(ac4_metal_map_flag_mask(0x100000)==1);
   assert(ac4_metal_map_flag_mask(0x100001)==3);
   assert(ac4_metal_map_type_valid(1));
   assert(ac4_metal_map_type_valid(5));
   assert(!ac4_metal_map_type_valid(0));
   assert(!ac4_metal_map_type_valid(6));
   assert(ac4_metal_map_deferred_ok(4));
   assert(ac4_metal_map_deferred_ok(5));
   assert(!ac4_metal_map_deferred_ok(1));
   uint32_t mip,slice;
   ac4_metal_sub_decode(0,4,&mip,&slice);
   assert(mip==0&&slice==0);
   ac4_metal_sub_decode(6,4,&mip,&slice);
   assert(mip==2&&slice==1);
   ac4_metal_sub_decode(5,1,&mip,&slice);
   assert(mip==0&&slice==5);
   ac4_metal_sub_decode(3,0,&mip,&slice);
   assert(mip==0&&slice==3);
   uint32_t w1[3]={1,2,3},w2[3]={1,2,4};
   assert(ac4_metal_state_key_hash(1,w1,3)==
          ac4_metal_state_key_hash(1,w1,3));
   assert(ac4_metal_state_key_hash(1,w1,3)!=
          ac4_metal_state_key_hash(3,w1,3));
   assert(ac4_metal_state_key_hash(1,w1,3)!=
          ac4_metal_state_key_hash(1,w2,3)); }
 { /* round20 portable parity: state cache hit/miss,
    * deferred finish/execute, map flags, note20 */
   Ac4MetalStats before,after; ac4_metal_stats(&before);
   uint32_t dw[14]={1,1,2,0,0xff,0xff,1,1,1,8,1,1,1,8};
   ac4_metal_create_state(0x20001,1,dw,14);
   ac4_metal_create_state(0x20002,1,dw,14); /* dup = hit */
   dw[2]=4; ac4_metal_create_state(0x20003,1,dw,14);
   ac4_metal_ctx_set_deferred(0x20100,1);
   ac4_metal_ctx_draw_indexed(0x20100,3,0,0);
   ac4_metal_ctx_finish_command_list(0x20100,0x20200);
   ac4_metal_ctx_execute_command_list_restore(0x20000,0x20200,1);
   ac4_metal_ctx_execute_command_list(0x20000,0x20fff);
   ac4_metal_ctx_execute_command_list(0x20100,0x20200);
   ac4_metal_ctx_finish_command_list(0x20000,0x20201);
   ac4_metal_ctx_flush(0x20000);
   Ac4BufferDesc bd={256,2,4,0x30000,0,0};
   ac4_metal_create_buffer(0x20300,&bd,NULL,0);
   uint32_t pitch=0;
   ac4_metal_map(0x20000,0x20300,1,9,0x100001,&pitch);
   ac4_metal_map(0x20100,0x20300,0,1,0,&pitch);
   ac4_metal_note20(AC4_NOTE20_Q_CREATE,1);
   ac4_metal_note20(AC4_NOTE20_Q_BEGIN,0);
   ac4_metal_note20(AC4_NOTE20_FENCE_SIG,0);
   ac4_metal_stats(&after);
   assert(after.state_cache_hit-before.state_cache_hit==1);
   assert(after.state_cache_miss-before.state_cache_miss==2);
   assert(after.state_cache_distinct-
          before.state_cache_distinct==2);
   assert(after.def_finish-before.def_finish==2);
   assert(after.def_finish_immediate-
          before.def_finish_immediate==1);
   assert(after.def_restore-before.def_restore==1);
   assert(after.def_execute_unknown-
          before.def_execute_unknown==1);
   assert(after.def_execute_on_deferred-
          before.def_execute_on_deferred==1);
   assert(after.flush_calls-before.flush_calls==1);
   assert(after.map_do_not_wait-before.map_do_not_wait==1);
   assert(after.map_unknown_flags-
          before.map_unknown_flags==1);
   assert(after.map_invalid_type-
          before.map_invalid_type==1);
   assert(after.map_buf_sub-before.map_buf_sub==1);
   assert(after.map_deferred-before.map_deferred==1);
   assert(after.map_deferred_badtype-
          before.map_deferred_badtype==1);
   assert(after.q_create_occ-before.q_create_occ==1);
   assert(after.q_begin-before.q_begin==1);
   assert(after.fence_signaled-before.fence_signaled==1); }
 { /* round21 DXGI helpers + portable parity */
   assert(ac4_metal_present_unknown_flags(0)==0);
   assert(ac4_metal_present_unknown_flags(0x37f)==0);
   assert(ac4_metal_present_unknown_flags(0x800)==0x800);
   assert(ac4_metal_present_sync_bucket(0)==0);
   assert(ac4_metal_present_sync_bucket(1)==1);
   assert(ac4_metal_present_sync_bucket(4)==2);
   assert(ac4_metal_present_sync_bucket(5)==3);
   assert(ac4_metal_swap_fmt_bucket(28)==0);
   assert(ac4_metal_swap_fmt_bucket(87)==1);
   assert(ac4_metal_swap_fmt_bucket(29)==2);
   assert(ac4_metal_swap_fmt_bucket(91)==2);
   assert(ac4_metal_swap_fmt_bucket(10)==3);
   assert(ac4_metal_latency_clamp(0)==3);
   assert(ac4_metal_latency_clamp(1)==1);
   assert(ac4_metal_latency_clamp(99)==16);
   assert(ac4_metal_swap_dim(0,1920)==1920);
   assert(ac4_metal_swap_dim(1280,1920)==1280);
   assert(ac4_metal_backbuffer_bind(0x60)==0x20);
   assert(ac4_metal_backbuffer_bind(0x70)==0x28);
   assert(ac4_metal_backbuffer_bind(0x400)==0x80);
   assert(ac4_metal_backbuffer_bind(0)==0);
   Ac4MetalStats before,after; ac4_metal_stats(&before);
   Ac4SwapDesc sd21={1280,720,28,60,1,1,2,1,4,0x802};
   ac4_metal_create_swapchain(0x21000,&sd21);
   ac4_metal_swapchain_resize2(0x21000,1920,1080,87,3,0x2);
   ac4_metal_present_ex(0x21000,0,0x208);
   ac4_metal_note21(AC4_NOTE21_SWAP_CREATE,0);
   ac4_metal_note21(AC4_NOTE21_SYNC0,0);
   ac4_metal_note21(AC4_NOTE21_FLAG_TEST,0);
   ac4_metal_note21(AC4_NOTE21_RESIZE_FMT,0);
   ac4_metal_note21(AC4_NOTE21_LATENCY_SET,0);
   ac4_metal_note21(AC4_NOTE21_LATENCY_VALUE,1);
   ac4_metal_note21(AC4_NOTE21_GETBUFFER_BAD,0);
   ac4_metal_stats(&after);
   assert(after.swap_w==1920&&after.swap_h==1080);
   assert(after.presents-before.presents==1);
   assert(after.swap_create-before.swap_create==1);
   assert(after.pres_sync0-before.pres_sync0==1);
   assert(after.pres_flag_test-before.pres_flag_test==1);
   assert(after.swap_resize_fmt-before.swap_resize_fmt==1);
   assert(after.latency_set-before.latency_set==1);
   assert(after.latency_value==1);
   assert(after.swap_getbuffer_bad-before.swap_getbuffer_bad==1);
   assert(ac4_metal_is_background()==0); }
 { /* phase118 wg geometry mirrors guest: min(e.mips,
    * maxmips(halved))-drop, upload only wg_mips */
   uint32_t w=0,h=0,mips=0,drop=0;
   /* 2048x2048 chain11 tex1: halved1024 maxmips11 ->10 */
   ac4_metal_wg_geometry(2048,2048,11,1,&w,&h,&mips,&drop);
   assert(w==1024&&h==1024&&drop==1&&mips==10);
   /* 600x600 chain11 tex1: halved300 maxmips9 ->8 (old wg
    * gave 10, never adopted) */
   ac4_metal_wg_geometry(600,600,11,1,&w,&h,&mips,&drop);
   assert(w==300&&h==300&&drop==1&&mips==8);
   /* partial chain 5, tex1: min(5,11)-1=4 */
   ac4_metal_wg_geometry(2048,1024,5,1,&w,&h,&mips,&drop);
   assert(w==1024&&h==512&&mips==4);
   /* tex0 drop2: 2048 chain11 halved512 maxmips10 ->8 */
   ac4_metal_wg_geometry(2048,2048,11,0,&w,&h,&mips,&drop);
   assert(w==512&&drop==2&&mips==8);
   /* small <=512 no drop, chain clamped to maxmips */
   ac4_metal_wg_geometry(512,512,11,1,&w,&h,&mips,&drop);
   assert(w==512&&drop==0&&mips==10);
   /* tex2 no drop; e_mips=0 full chain = maxmips(halved) */
   ac4_metal_wg_geometry(1024,1024,0,2,&w,&h,&mips,&drop);
   assert(drop==0&&mips==11);
   /* e_mips=0: guest gm=1 so no drop, mips=maxmips */
   ac4_metal_wg_geometry(1024,1024,0,1,&w,&h,&mips,&drop);
   assert(w==1024&&drop==0&&mips==11);
   assert(ac4_metal_maxmips(1,1)==1);
   assert(ac4_metal_maxmips(300,300)==9);
   /* graded pressure target */
   assert(ac4_metal_wg_pressure_target(1,400ull<<20)==200ull<<20);
   assert(ac4_metal_wg_pressure_target(2,400ull<<20)==128ull<<20);
   assert(ac4_metal_wg_pressure_target(2,64ull<<20)==64ull<<20);
   assert(ac4_metal_wg_pressure_target(0,400ull<<20)==400ull<<20);
   /* miss reasons first-mismatch order */
   assert(ac4_metal_wg_miss_reason(0,0,0,0)==4);
   assert(ac4_metal_wg_miss_reason(1,0,0,0)==2);
   assert(ac4_metal_wg_miss_reason(1,1,0,0)==3);
   assert(ac4_metal_wg_miss_reason(1,1,1,0)==1);
   assert(ac4_metal_wg_miss_reason(1,1,1,1)==0);
   /* budget residency counts wg, saturates */
   assert(ac4_metal_budget_resident(100,50)==150);
   assert(ac4_metal_budget_resident(~0ull-10,50)==~0ull);
   /* map coalesce opportunity predicate */
   assert(ac4_metal_map_coalesce_opp(1,7,7,3,3)==1);
   assert(ac4_metal_map_coalesce_opp(1,7,8,3,3)==0);
   assert(ac4_metal_map_coalesce_opp(1,7,7,3,4)==0);
   assert(ac4_metal_map_coalesce_opp(0,7,7,3,3)==0);
   /* phase119 budget add: kept_base (post base-drop), wg
    * subtracted only on real adoption. 2048 tex1 chain:
    * full~4 units, kept~1, wg_have=1 -> add 0 adopt,
    * add 1 miss (phase118 gave 4-1=3, extra drop). */
   assert(ac4_metal_wg_budget_add(100,100,1)==0);
   assert(ac4_metal_wg_budget_add(100,100,0)==100);
   assert(ac4_metal_wg_budget_add(120,100,1)==20);
   assert(ac4_metal_wg_budget_add(80,100,1)==0);
   /* phase119 bind-plan exact inputs: only PS UAV buffer
    * slots buffer(24+slot) slot<7 feed the skipped lens;
    * CB(0-13)/lens15/SRV buf(16-23)/UAV tex bits excluded */
   assert(ac4_metal_bind_plan_uav_lens_mask(0)==0);
   assert(ac4_metal_bind_plan_uav_lens_mask(1u<<24)==1u);
   assert(ac4_metal_bind_plan_uav_lens_mask(1u<<30)==0x40u);
   assert(ac4_metal_bind_plan_uav_lens_mask(
       (1u<<0)|(1u<<15)|(1u<<19)|(1u<<26))==0x4u);
   assert(ac4_metal_bind_plan_uav_lens_mask(0xffffffffu)==0x7fu);
   /* phase119 wg texture type vs guest type */
   assert(ac4_metal_wg_tex_type(6,512,512)==2);
   assert(ac4_metal_wg_tex_type(6,512,256)==1);
   assert(ac4_metal_wg_tex_type(12,512,512)==1);
   assert(ac4_metal_wg_tex_type(1,512,512)==0); }
 /* phase363 vb cached-res decision */
 assert(ac4_metal_vb_use_cached_res(1,0)==1);
 assert(ac4_metal_vb_use_cached_res(1,1)==0);
 assert(ac4_metal_vb_use_cached_res(0,0)==0);
 assert(ac4_metal_vb_use_cached_res(0,1)==0);
 /* phase364 eff first-tex pick: RT0 when nrtv>0 (no DS
  * fallthrough on nil RT0), DS only when nrtv==0. */
 assert(ac4_metal_eff_first_is_ds(0)==1);
 assert(ac4_metal_eff_first_is_ds(1)==0);
 assert(ac4_metal_eff_first_is_ds(8)==0);
 /* phase365 sampler cache hit decision */
 assert(ac4_metal_samp_cache_hit(7,7)==1);
 assert(ac4_metal_samp_cache_hit(7,8)==0);
 assert(ac4_metal_samp_cache_hit(0,0)==0);
 assert(ac4_metal_samp_cache_hit(7,0)==0);
 /* phase366 srv cache usable decision */
 assert(ac4_metal_srv_cache_usable(7,0)==1);
 assert(ac4_metal_srv_cache_usable(7,1)==0);
 assert(ac4_metal_srv_cache_usable(0,0)==0);
 assert(ac4_metal_srv_cache_usable(0,1)==0);
 /* phase368 cs uav cache usable decision */
 assert(ac4_metal_uav_cache_usable(7,0)==1);
 assert(ac4_metal_uav_cache_usable(7,1)==0);
 assert(ac4_metal_uav_cache_usable(0,0)==0);
 assert(ac4_metal_uav_cache_usable(0,1)==0);
 /* phase370 rt cache hit decision */
 assert(ac4_metal_rt_cache_hit(7,7,1,0)==1);
 assert(ac4_metal_rt_cache_hit(7,8,1,0)==0);
 assert(ac4_metal_rt_cache_hit(7,7,0,0)==0);
 assert(ac4_metal_rt_cache_hit(7,7,1,1)==0);
 assert(ac4_metal_rt_cache_hit(0,0,1,0)==0);
 /* phase371 cached clear/hazard res_key decision */
 assert(ac4_metal_clear_res_key(7,7,1,1,9)==9);
 assert(ac4_metal_clear_res_key(7,7,1,0,9)==7);
 assert(ac4_metal_clear_res_key(7,7,1,1,0)==7);
 assert(ac4_metal_clear_res_key(7,8,1,1,9)==0);
 assert(ac4_metal_clear_res_key(7,7,0,1,9)==0);
 assert(ac4_metal_clear_res_key(0,0,1,1,9)==0);
 /* phase372 derived pipeline-key cache decision */
 assert(ac4_metal_derived_cache_hit(1)==1);
 assert(ac4_metal_derived_cache_hit(0)==0);
 assert(ac4_metal_layout_need_update(0,0,16)==16);
 assert(ac4_metal_layout_need_update(16,8,4)==16);
 assert(ac4_metal_layout_need_update(16,16,12)==28);
 assert(ac4_metal_layout_need_update(28,0,0)==28);
 /* phase373 eff-hash cache hit decision */
 assert(ac4_metal_eff_hash_hit(1,1,1,1)==1);
 assert(ac4_metal_eff_hash_hit(0,1,1,1)==0);
 assert(ac4_metal_eff_hash_hit(1,0,1,1)==0);
 assert(ac4_metal_eff_hash_hit(1,1,0,1)==0);
 assert(ac4_metal_eff_hash_hit(1,1,1,0)==0);
 /* phase374 guard/used derived cache updates */
 assert(ac4_metal_guard_need_update(0,16)==16);
 assert(ac4_metal_guard_need_update(16,8)==16);
 assert(ac4_metal_guard_append_next(0xffffffffu,12,28)==40);
 assert(ac4_metal_guard_append_next(16,12,28)==28);
 assert(ac4_metal_guard_used_update(0,3)==(1u<<3));
 assert(ac4_metal_guard_used_update(1u<<3,20)==((1u<<3)|(1u<<15)));
 /* phase375 GS/HS stage Res cache hit contract */
 assert(ac4_metal_stage_res_hit(7,7)==1);
 assert(ac4_metal_stage_res_hit(7,8)==0);
 assert(ac4_metal_stage_res_hit(0,0)==0);
 assert(ac4_metal_stage_res_hit(7,0)==0);
 /* phase376 class-slot mask add/has */
 assert(ac4_metal_class_mask_add(0,15)==(1u<<15));
 assert(ac4_metal_class_mask_add(1u<<15,30)==((1u<<15)|(1u<<30)));
 assert(ac4_metal_class_mask_add(0,-1)==0);
 assert(ac4_metal_class_mask_add(0,32)==0);
 assert(ac4_metal_class_mask_has((1u<<15)|(1u<<30),30)==1);
 assert(ac4_metal_class_mask_has(1u<<15,14)==0);
 assert(ac4_metal_class_mask_has(0xffffffffu,-1)==0);
 assert(ac4_metal_class_mask_has(0xffffffffu,32)==0);
 /* phase377 overflow-chunk bind verdict cache slot/hit */
 assert(ac4_metal_ovf_bind_slot(0x1000)<256);
 assert(ac4_metal_ovf_bind_slot(0x12345000)==ac4_metal_ovf_bind_slot(0x12345000));
 assert(ac4_metal_ovf_bind_hit(0x12345000,3,0x12345000,3)==1);
 assert(ac4_metal_ovf_bind_hit(0x12345000,3,0x12345000,4)==0);
 assert(ac4_metal_ovf_bind_hit(0x12345000,3,0x12346000,3)==0);
 assert(ac4_metal_ovf_bind_hit(0,3,0,3)==0);
 /* phase377 note_tex_read repeat cache slot/hit */
 assert(ac4_metal_tex_read_cache_slot(0x10000)<256);
 assert(ac4_metal_tex_read_cache_slot(0x12345000)==
        ac4_metal_tex_read_cache_slot(0x12345000));
 assert(ac4_metal_tex_read_cache_hit(0x10000,0x10000,7,7)==1);
 assert(ac4_metal_tex_read_cache_hit(0x10000,0x20000,7,7)==0);
 assert(ac4_metal_tex_read_cache_hit(0x10000,0x10000,7,8)==0);
 assert(ac4_metal_tex_read_cache_hit(0,0,7,7)==0);
 /* phase378 per-PS census slot cache hit */
 assert(ac4_metal_ps_census_cache_hit(1,0xabc,0xabc,3,3)==1);
 assert(ac4_metal_ps_census_cache_hit(0,0xabc,0xabc,3,3)==0);
 assert(ac4_metal_ps_census_cache_hit(1,0xabc,0xabd,3,3)==0);
 assert(ac4_metal_ps_census_cache_hit(1,0xabc,0xabc,3,4)==0);
 /* phase379 PS UAV plan skip hit */
 assert(ac4_metal_uav_plan_hit(1,1,1,1,7,7)==1);
 assert(ac4_metal_uav_plan_hit(0,1,1,1,7,7)==0);
 assert(ac4_metal_uav_plan_hit(1,0,1,1,7,7)==0);
 assert(ac4_metal_uav_plan_hit(1,1,0,1,7,7)==0);
 assert(ac4_metal_uav_plan_hit(1,1,1,0,7,7)==0);
 assert(ac4_metal_uav_plan_hit(1,1,1,1,7,8)==0);
 /* phase380 VB plan skip hit */
 assert(ac4_metal_vb_plan_hit(1,1,1,7,7)==1);
 assert(ac4_metal_vb_plan_hit(0,1,1,7,7)==0);
 assert(ac4_metal_vb_plan_hit(1,0,1,7,7)==0);
 assert(ac4_metal_vb_plan_hit(1,1,0,7,7)==0);
 assert(ac4_metal_vb_plan_hit(1,1,1,7,8)==0);
 /* phase381 CB plan skip hit (no bp_hit needed) */
 assert(ac4_metal_cb_plan_hit(1,1,7,7)==1);
 assert(ac4_metal_cb_plan_hit(0,1,7,7)==0);
 assert(ac4_metal_cb_plan_hit(1,0,7,7)==0);
 assert(ac4_metal_cb_plan_hit(1,1,7,8)==0);
 /* phase383 fixed-state plan skip hit */
 assert(ac4_metal_fx_plan_hit(1,1,7,7)==1);
 assert(ac4_metal_fx_plan_hit(0,1,7,7)==0);
 assert(ac4_metal_fx_plan_hit(1,0,7,7)==0);
 assert(ac4_metal_fx_plan_hit(1,1,7,8)==0);
 /* phase384 last-PSO plan skip hit */
 assert(ac4_metal_pso_plan_hit(1,1,7,7)==1);
 assert(ac4_metal_pso_plan_hit(0,1,7,7)==0);
 assert(ac4_metal_pso_plan_hit(1,0,7,7)==0);
 assert(ac4_metal_pso_plan_hit(1,1,7,8)==0);
 /* phase385 fetch-guard cap plan skip hit */
 assert(ac4_metal_guard_plan_hit(1,1,7,7)==1);
 assert(ac4_metal_guard_plan_hit(0,1,7,7)==0);
 assert(ac4_metal_guard_plan_hit(1,0,7,7)==0);
 assert(ac4_metal_guard_plan_hit(1,1,7,8)==0);
 /* phase386 set-time re-resolve skip */
 assert(ac4_metal_set_res_skip(1,1,1)==1);
 assert(ac4_metal_set_res_skip(0,1,1)==0);
 assert(ac4_metal_set_res_skip(1,0,1)==0);
 assert(ac4_metal_set_res_skip(1,1,0)==0);
 assert(ac4_metal_set_res_skip(1,0,0)==0);
 /* phase387 effective-RT plan skip + slot completeness */
 assert(ac4_metal_eff_plan_hit(1,1,7,7)==1);
 assert(ac4_metal_eff_plan_hit(0,1,7,7)==0);
 assert(ac4_metal_eff_plan_hit(1,0,7,7)==0);
 assert(ac4_metal_eff_plan_hit(1,1,7,8)==0);
 assert(ac4_metal_eff_plan_slot_ok(0,0,0,0,0)==1);
 assert(ac4_metal_eff_plan_slot_ok(9,9,1,0,0)==1);
 assert(ac4_metal_eff_plan_slot_ok(9,8,1,0,0)==0);
 assert(ac4_metal_eff_plan_slot_ok(9,9,0,0,0)==0);
 assert(ac4_metal_eff_plan_slot_ok(9,9,1,1,0)==0);
 assert(ac4_metal_eff_plan_slot_ok(9,9,1,0,1)==0);
 /* phase388 CS bind-plan skip + slot completeness */
 assert(ac4_metal_cs_plan_hit(1,1,7,7)==1);
 assert(ac4_metal_cs_plan_hit(0,1,7,7)==0);
 assert(ac4_metal_cs_plan_hit(1,0,7,7)==0);
 assert(ac4_metal_cs_plan_hit(1,1,7,8)==0);
 assert(ac4_metal_cs_plan_slot_ok(0,0,0,0,0)==1);
 assert(ac4_metal_cs_plan_slot_ok(9,9,1,0,0)==1);
 assert(ac4_metal_cs_plan_slot_ok(9,8,1,0,0)==0);
 assert(ac4_metal_cs_plan_slot_ok(9,9,0,0,0)==0);
 assert(ac4_metal_cs_plan_slot_ok(9,9,1,1,0)==0);
 assert(ac4_metal_cs_plan_slot_ok(9,9,1,0,1)==0);
 /* phase389 CS tail-plan skip + covered ranges */
 assert(ac4_metal_cstail_plan_hit(1,1,1,7,7)==1);
 assert(ac4_metal_cstail_plan_hit(0,1,1,7,7)==0);
 assert(ac4_metal_cstail_plan_hit(1,0,1,7,7)==0);
 assert(ac4_metal_cstail_plan_hit(1,1,0,7,7)==0);
 assert(ac4_metal_cstail_plan_hit(1,1,1,7,8)==0);
 assert(ac4_metal_cstail_covered(0,31)==1);
 assert(ac4_metal_cstail_covered(30,31)==1);
 assert(ac4_metal_cstail_covered(31,31)==0);
 assert(ac4_metal_cstail_covered(-1,31)==0);
 assert(ac4_metal_cstail_covered(15,16)==1);
 assert(ac4_metal_cstail_covered(16,16)==0);
 /* phase390 draw clear-scan skip + slot completeness */
 assert(ac4_metal_clr_scan_hit(1,1,7,7,9,9)==1);
 assert(ac4_metal_clr_scan_hit(0,1,7,7,9,9)==0);
 assert(ac4_metal_clr_scan_hit(1,0,7,7,9,9)==0);
 assert(ac4_metal_clr_scan_hit(1,1,7,8,9,9)==0);
 assert(ac4_metal_clr_scan_hit(1,1,7,7,9,10)==0);
 /* phase392 IB span front cache: exact fields only */
 assert(ac4_metal_ib_span_front_slot(0x1234)==0x12);
 assert(ac4_metal_ib_span_front_hit(1,3,3,99,99,7,7,5,5,64,64,36,36,2,2,1,1)==1);
 assert(ac4_metal_ib_span_front_hit(0,3,3,99,99,7,7,5,5,64,64,36,36,2,2,1,1)==0);
 assert(ac4_metal_ib_span_front_hit(1,2,3,99,99,7,7,5,5,64,64,36,36,2,2,1,1)==0);
 assert(ac4_metal_ib_span_front_hit(1,3,3,98,99,7,7,5,5,64,64,36,36,2,2,1,1)==0);
 assert(ac4_metal_ib_span_front_hit(1,3,3,99,99,7,8,5,5,64,64,36,36,2,2,1,1)==0);
 assert(ac4_metal_ib_span_front_hit(1,3,3,99,99,7,7,5,6,64,64,36,36,2,2,1,1)==0);
 assert(ac4_metal_ib_span_front_hit(1,3,3,99,99,7,7,5,5,64,128,36,36,2,2,1,1)==0);
 assert(ac4_metal_ib_span_front_hit(1,3,3,99,99,7,7,5,5,64,64,36,37,2,2,1,1)==0);
 assert(ac4_metal_ib_span_front_hit(1,3,3,99,99,7,7,5,5,64,64,36,36,2,4,1,1)==0);
 assert(ac4_metal_ib_span_front_hit(1,3,3,99,99,7,7,5,5,64,64,36,36,2,2,1,0)==0);
 assert(ac4_metal_clr_slot_ok(0,0,0)==1);
 assert(ac4_metal_clr_slot_ok(9,9,1)==1);
 assert(ac4_metal_clr_slot_ok(9,8,1)==0);
 assert(ac4_metal_clr_slot_ok(9,9,0)==0);
 /* phase393 dispatch clear-scan skip */
 assert(ac4_metal_cs_clr_scan_hit(1,1,7,7,9,9)==1);
 assert(ac4_metal_cs_clr_scan_hit(0,1,7,7,9,9)==0);
 assert(ac4_metal_cs_clr_scan_hit(1,0,7,7,9,9)==0);
 assert(ac4_metal_cs_clr_scan_hit(1,1,7,8,9,9)==0);
 assert(ac4_metal_cs_clr_scan_hit(1,1,7,7,9,10)==0);
 assert(ac4_metal_cs_clr_scan_hit(1,1,8,7,9,9)==0);
 /* phase394 quarantine verdict cache */
 assert(ac4_metal_q_plan_hit(1,42,42,7,7)==1);
 assert(ac4_metal_q_plan_hit(0,42,42,7,7)==0);
 assert(ac4_metal_q_plan_hit(1,41,42,7,7)==0);
 assert(ac4_metal_q_plan_hit(1,42,42,7,8)==0);
 assert(ac4_metal_q_plan_slot(42)==ac4_metal_q_plan_slot(42));
 assert(ac4_metal_q_plan_slot(0x8000000000000000ull)<256u);
 /* phase395 VB-min scan skip */
 assert(ac4_metal_vbmin_plan_hit(1,1,9,9)==1);
 assert(ac4_metal_vbmin_plan_hit(0,1,9,9)==0);
 assert(ac4_metal_vbmin_plan_hit(1,0,9,9)==0);
 assert(ac4_metal_vbmin_plan_hit(1,1,9,10)==0);
 assert(ac4_metal_vbmin_plan_hit(1,1,10,9)==0);
 /* phase396 scene-census state no-copy */
 assert(ac4_metal_scene_state_cached(42,42)==1);
 assert(ac4_metal_scene_state_cached(0,0)==1);
 assert(ac4_metal_scene_state_cached(41,42)==0);
 assert(ac4_metal_scene_state_cached(42,0)==0);
 assert(ac4_metal_scene_state_cached(0,42)==0);
 /* phase397 eff pending-clear verdict cache */
 assert(ac4_metal_eff_clr_plan_hit(1,1,7,7,9,9)==1);
 assert(ac4_metal_eff_clr_plan_hit(0,1,7,7,9,9)==0);
 assert(ac4_metal_eff_clr_plan_hit(1,0,7,7,9,9)==0);
 assert(ac4_metal_eff_clr_plan_hit(1,1,7,8,9,9)==0);
 assert(ac4_metal_eff_clr_plan_hit(1,1,7,7,9,10)==0);
 assert(ac4_metal_eff_clr_plan_hit(1,1,8,7,10,9)==0);
 /* phase398 scissor-empty verdict cache */
 assert(ac4_metal_sc19_plan_hit(1,1,9,9)==1);
 assert(ac4_metal_sc19_plan_hit(0,1,9,9)==0);
 assert(ac4_metal_sc19_plan_hit(1,0,9,9)==0);
 assert(ac4_metal_sc19_plan_hit(1,1,9,10)==0);
 assert(ac4_metal_sc19_plan_hit(1,1,10,9)==0);
 /* phase399 layout state no-copy */
 assert(ac4_metal_layout_state_cached(42,42)==1);
 assert(ac4_metal_layout_state_cached(0,0)==1);
 assert(ac4_metal_layout_state_cached(41,42)==0);
 assert(ac4_metal_layout_state_cached(42,0)==0);
 assert(ac4_metal_layout_state_cached(0,42)==0);
 /* phase400 placeholder 14/15 plan */
 assert(ac4_metal_ph1415_plan_hit(1,1,7,7)==1);
 assert(ac4_metal_ph1415_plan_hit(0,1,7,7)==0);
 assert(ac4_metal_ph1415_plan_hit(1,0,7,7)==0);
 assert(ac4_metal_ph1415_plan_hit(1,1,7,8)==0);
 assert(ac4_metal_ph1415_plan_hit(1,1,8,7)==0);
 /* phase401 CS hazard verdict cache */
 assert(ac4_metal_hz_plan_hit(1,1,9,9)==1);
 assert(ac4_metal_hz_plan_hit(0,1,9,9)==0);
 assert(ac4_metal_hz_plan_hit(1,0,9,9)==0);
 assert(ac4_metal_hz_plan_hit(1,1,9,10)==0);
 assert(ac4_metal_hz_plan_hit(1,1,10,9)==0);
 /* phase402 cb_latest Res no-copy */
 assert(ac4_metal_cb_latest_cached(1)==1);
 assert(ac4_metal_cb_latest_cached(0)==0);
 /* phase403 fx-plan generation shortcut */
 assert(ac4_metal_fx_gen_hit(1,1,1,1,1,7,7)==1);
 assert(ac4_metal_fx_gen_hit(0,1,1,1,1,7,7)==0);
 assert(ac4_metal_fx_gen_hit(1,0,1,1,1,7,7)==0);
 assert(ac4_metal_fx_gen_hit(1,1,0,1,1,7,7)==0);
 assert(ac4_metal_fx_gen_hit(1,1,1,0,1,7,7)==0);
 assert(ac4_metal_fx_gen_hit(1,1,1,1,0,7,7)==0);
 assert(ac4_metal_fx_gen_hit(1,1,1,1,1,7,8)==0);
 /* phase404 shader Res no-copy at draw */
 assert(ac4_metal_shader_res_cached(7,7)==1);
 assert(ac4_metal_shader_res_cached(0,0)==0);
 assert(ac4_metal_shader_res_cached(7,8)==0);
 assert(ac4_metal_shader_res_cached(0,7)==0);
 assert(ac4_metal_shader_res_cached(7,0)==0);
 /* phase405 UAV-plan generation shortcut */
 assert(ac4_metal_uav_gen_hit(1,1,1,1,1,7,7)==1);
 assert(ac4_metal_uav_gen_hit(0,1,1,1,1,7,7)==0);
 assert(ac4_metal_uav_gen_hit(1,0,1,1,1,7,7)==0);
 assert(ac4_metal_uav_gen_hit(1,1,0,1,1,7,7)==0);
 assert(ac4_metal_uav_gen_hit(1,1,1,0,1,7,7)==0);
 assert(ac4_metal_uav_gen_hit(1,1,1,1,0,7,7)==0);
 assert(ac4_metal_uav_gen_hit(1,1,1,1,1,7,8)==0);
 /* phase406 PSO layout/blend Res no-copy */
 assert(ac4_metal_pso_res_cached(7,7)==1);
 assert(ac4_metal_pso_res_cached(0,0)==0);
 assert(ac4_metal_pso_res_cached(7,8)==0);
 assert(ac4_metal_pso_res_cached(0,7)==0);
 assert(ac4_metal_pso_res_cached(7,0)==0);
 /* phase407 eff-plan generation shortcut */
 assert(ac4_metal_eff_gen_hit(1,1,1,7,7)==1);
 assert(ac4_metal_eff_gen_hit(0,1,1,7,7)==0);
 assert(ac4_metal_eff_gen_hit(1,0,1,7,7)==0);
 assert(ac4_metal_eff_gen_hit(1,1,0,7,7)==0);
 assert(ac4_metal_eff_gen_hit(1,1,1,7,8)==0);
 assert(ac4_metal_eff_gen_hit(1,1,1,0,0)==1);
 /* phase408 IB Res no-copy at indexed draw */
 assert(ac4_metal_ib_res_cached(7,7)==1);
 assert(ac4_metal_ib_res_cached(0,0)==1);
 assert(ac4_metal_ib_res_cached(7,8)==0);
 assert(ac4_metal_ib_res_cached(0,7)==0);
 assert(ac4_metal_ib_res_cached(7,0)==0);
 /* phase410 VB Res no-copy */
 assert(ac4_metal_vb_res_nocopy(1)==1);
 assert(ac4_metal_vb_res_nocopy(0)==0);
 /* phase411 VB-plan generation shortcut (code in
  * phase410 commit, census/asserts completed here) */
 assert(ac4_metal_vb_gen_hit(1,1,1,7,7,9,9)==1);
 assert(ac4_metal_vb_gen_hit(0,1,1,7,7,9,9)==0);
 assert(ac4_metal_vb_gen_hit(1,0,1,7,7,9,9)==0);
 assert(ac4_metal_vb_gen_hit(1,1,0,7,7,9,9)==0);
 assert(ac4_metal_vb_gen_hit(1,1,1,7,8,9,9)==0);
 assert(ac4_metal_vb_gen_hit(1,1,1,7,7,9,10)==0);
 assert(ac4_metal_vb_gen_hit(1,1,1,0,0,0,0)==1);
 /* phase412 sampler Res no-copy: exact phase365 hit
  * references slot in place, miss/h=0 exact prior */
 assert(ac4_metal_samp_res_nocopy(7,7)==1);
 assert(ac4_metal_samp_res_nocopy(7,8)==0);
 assert(ac4_metal_samp_res_nocopy(0,0)==0);
 assert(ac4_metal_samp_res_nocopy(7,0)==0);
 /* phase413 guard-plan generation shortcut */
 assert(ac4_metal_guard_gen_hit(1,1,1,7,7,9,9)==1);
 assert(ac4_metal_guard_gen_hit(0,1,1,7,7,9,9)==0);
 assert(ac4_metal_guard_gen_hit(1,0,1,7,7,9,9)==0);
 assert(ac4_metal_guard_gen_hit(1,1,0,7,7,9,9)==0);
 assert(ac4_metal_guard_gen_hit(1,1,1,7,8,9,9)==0);
 assert(ac4_metal_guard_gen_hit(1,1,1,7,7,9,10)==0);
 assert(ac4_metal_guard_gen_hit(1,1,1,0,0,0,0)==1);
 assert(ac4_metal_samp_res_nocopy(0,7)==0);
 /* phase416 CB-plan generation shortcut: identical
  * uid/cb-gen/head/ring-gen/res-gen skips compare,
  * any mismatch exact prior compare */
 assert(ac4_metal_cb_gen_hit(1,1,1,1,7,7,9,9)==1);
 assert(ac4_metal_cb_gen_hit(0,1,1,1,7,7,9,9)==0);
 assert(ac4_metal_cb_gen_hit(1,0,1,1,7,7,9,9)==0);
 assert(ac4_metal_cb_gen_hit(1,1,0,1,7,7,9,9)==0);
 assert(ac4_metal_cb_gen_hit(1,1,1,0,7,7,9,9)==0);
 assert(ac4_metal_cb_gen_hit(1,1,1,1,7,8,9,9)==0);
 assert(ac4_metal_cb_gen_hit(1,1,1,1,7,7,9,10)==0);
 assert(ac4_metal_cb_gen_hit(1,1,1,1,0,0,0,0)==1);
 /* phase417 scene-census verdict cache: identical
  * identity+res-gen replays verdict, else exact prior */
 assert(ac4_metal_scene_verdict_hit(1,1,9,9)==1);
 assert(ac4_metal_scene_verdict_hit(0,1,9,9)==0);
 assert(ac4_metal_scene_verdict_hit(1,0,9,9)==0);
 assert(ac4_metal_scene_verdict_hit(1,1,9,10)==0);
 assert(ac4_metal_scene_verdict_hit(1,1,0,0)==1);
 /* phase418 CS-plan generation shortcut: identical
  * head/cs-gen/ring-gen/res-gen skips 76-slot
  * compare, any mismatch exact prior compare */
 assert(ac4_metal_cs_gen_hit(1,1,1,7,7,9,9)==1);
 assert(ac4_metal_cs_gen_hit(0,1,1,7,7,9,9)==0);
 assert(ac4_metal_cs_gen_hit(1,0,1,7,7,9,9)==0);
 assert(ac4_metal_cs_gen_hit(1,1,0,7,7,9,9)==0);
 assert(ac4_metal_cs_gen_hit(1,1,1,7,8,9,9)==0);
 assert(ac4_metal_cs_gen_hit(1,1,1,7,7,9,10)==0);
 assert(ac4_metal_cs_gen_hit(1,1,1,0,0,0,0)==1);
 /* phase409 PSO-plan generation shortcut */
 assert(ac4_metal_pso_gen_hit(1,1,1,1,7,7)==1);
 assert(ac4_metal_pso_gen_hit(0,1,1,1,7,7)==0);
 assert(ac4_metal_pso_gen_hit(1,0,1,1,7,7)==0);
 assert(ac4_metal_pso_gen_hit(1,1,0,1,7,7)==0);
 assert(ac4_metal_pso_gen_hit(1,1,1,0,7,7)==0);
 assert(ac4_metal_pso_gen_hit(1,1,1,1,7,8)==0);
 assert(ac4_metal_pso_gen_hit(1,1,1,1,0,0)==1);
 /* phase382 bind-plan generation shortcut hit */
 assert(ac4_metal_bp_gen_hit(1,1,1,1,7,7)==1);
 assert(ac4_metal_bp_gen_hit(0,1,1,1,7,7)==0);
 assert(ac4_metal_bp_gen_hit(1,0,1,1,7,7)==0);
 assert(ac4_metal_bp_gen_hit(1,1,0,1,7,7)==0);
 assert(ac4_metal_bp_gen_hit(1,1,1,0,7,7)==0);
 assert(ac4_metal_bp_gen_hit(1,1,1,1,7,8)==0);
 /* phase379 recorded-key cache slot/hit */
 assert(ac4_metal_rec_key_cache_slot(0x123456789abcdef0ull)<256);
 assert(ac4_metal_rec_key_cache_slot(0x123456789abcdef0ull)==
        ac4_metal_rec_key_cache_slot(0x123456789abcdef0ull));
 assert(ac4_metal_rec_key_cache_hit(1,0xfeed,0xfeed,1)==1);
 assert(ac4_metal_rec_key_cache_hit(0,0xfeed,0xfeed,1)==0);
 assert(ac4_metal_rec_key_cache_hit(1,0xfeed,0xbeef,1)==0);
 assert(ac4_metal_rec_key_cache_hit(1,0xfeed,0xfeed,0)==0);
 /* phase391 present-source log gate: sample first4 +
  * every128, change/torn rate-limited, first-err once */
 assert(ac4_metal_present_src_reason(0,0,0,0,9999)==1);
 assert(ac4_metal_present_src_reason(3,0,0,0,0)==1);
 assert(ac4_metal_present_src_reason(4,0,0,0,9999)==0);
 assert(ac4_metal_present_src_reason(128,0,0,0,0)==1);
 assert(ac4_metal_present_src_reason(129,0,0,0,9999)==0);
 assert(ac4_metal_present_src_reason(2084,1,0,0,32)==2);
 assert(ac4_metal_present_src_reason(2084,1,0,0,31)==0);
 assert(ac4_metal_present_src_reason(2084,0,1,0,16)==4);
 assert(ac4_metal_present_src_reason(2084,0,1,0,15)==0);
 assert(ac4_metal_present_src_reason(2084,0,0,1,0)==8);
 assert(ac4_metal_present_src_reason(256,1,1,1,9999)==15);
 /* phase415 swap-write census class */
 assert(ac4_metal_swap415_class(3,1,1,0,0)==1);
 assert(ac4_metal_swap415_class(0,0,1,0,0)==2);
 assert(ac4_metal_swap415_class(2,0,1,0,1)==4);
 assert(ac4_metal_swap415_class(2,1,0,1,0)==8);
 assert(ac4_metal_swap415_class(2,0,1,0,0)==0);
 assert(ac4_metal_swap415_class(0,1,0,1,1)==0);
 assert(ac4_metal_swap415_class(1,1,1,0,1)==5);
 /* phase419 SRV Res+owner no-copy: exact phase366
  * hit condition, any mismatch exact prior fill */
 assert(ac4_metal_srv_res_nocopy(7,7,1,0)==1);
 assert(ac4_metal_srv_res_nocopy(0,0,1,0)==0);
 assert(ac4_metal_srv_res_nocopy(7,8,1,0)==0);
 assert(ac4_metal_srv_res_nocopy(7,7,0,0)==0);
 assert(ac4_metal_srv_res_nocopy(7,7,1,1)==0);
 assert(ac4_metal_srv_res_nocopy(0,7,0,1)==0);
 /* phase420 strip-cut no-copy: 16-bit ranges equal the
  * widened 32-bit form (runs, min_count, truncation) */
 { const uint16_t s420[]={1,2,3,0xffff,4,5,0xffff,6,7,8,9};
   const uint32_t w420[]={1,2,3,0xffff,4,5,0xffff,6,7,8,9};
   uint32_t r16[8]={0},r32[8]={0};
   assert(ac4_metal_strip_ranges16(s420,11,3,r16,4)==2);
   assert(ac4_metal_strip_ranges(w420,11,0xffff,3,r32,4)==2);
   assert(!memcmp(r16,r32,sizeof r16));
   assert(r16[0]==0&&r16[1]==3&&r16[2]==7&&r16[3]==4);
   assert(ac4_metal_strip_ranges16(s420,11,2,r16,4)==3);
   assert(r16[2]==4&&r16[3]==2);
   assert(ac4_metal_strip_ranges16(s420,11,2,r16,1)==3);
   assert(ac4_metal_strip_ranges16(s420,0,2,r16,4)==0);
   { const uint16_t c420[]={0xffff,0xffff};
     assert(ac4_metal_strip_ranges16(c420,2,2,r16,4)==0); }
   { const uint16_t t420[]={1,2,0xffff};
     assert(ac4_metal_strip_ranges16(t420,3,2,r16,4)==1);
     assert(r16[0]==0&&r16[1]==2); } }
 /* phase422 CS UAV Res+owner no-copy: exact phase368
  * hit condition, any mismatch exact prior fill */
 assert(ac4_metal_cs_uav_res_nocopy(7,7,1,0)==1);
 assert(ac4_metal_cs_uav_res_nocopy(0,0,1,0)==0);
 assert(ac4_metal_cs_uav_res_nocopy(7,8,1,0)==0);
 assert(ac4_metal_cs_uav_res_nocopy(7,7,0,0)==0);
 assert(ac4_metal_cs_uav_res_nocopy(7,7,1,1)==0);
 assert(ac4_metal_cs_uav_res_nocopy(0,7,0,1)==0);
 /* phase423: fx depth/raster Res no-copy hit exact */
 assert(ac4_metal_fx_res_cached(7,7)==1);
 assert(ac4_metal_fx_res_cached(7,8)==0);
 assert(ac4_metal_fx_res_cached(0,0)==0);
 assert(ac4_metal_fx_res_cached(7,0)==0);
 assert(ac4_metal_fx_res_cached(0,7)==0);
 /* phase421 stack-first strip ranges: fit boundary +
  * truncated stack fill then exact heap refill equals
  * one full fill (16-bit and 32-bit) */
 assert(AC4_STRIP_RANGE_STACK_CAP==64);
 assert(ac4_metal_strip_ranges_fit(0,64));
 assert(ac4_metal_strip_ranges_fit(64,64));
 assert(!ac4_metal_strip_ranges_fit(65,64));
 { const uint16_t s421[]={1,2,3,0xffff,4,5,6,0xffff,7,8,9,0xffff,10,11,12};
   const uint32_t w421[]={1,2,3,0xffffffffu,4,5,6,0xffffffffu,7,8,9,0xffffffffu,10,11,12};
   uint32_t stk[4]={0},full[8]={0},refill[8]={0};
   assert(ac4_metal_strip_ranges16(s421,15,3,stk,2)==4);
   assert(!ac4_metal_strip_ranges_fit(4,2));
   assert(ac4_metal_strip_ranges16(s421,15,3,full,4)==4);
   assert(!memcmp(stk,full,sizeof stk));
   assert(ac4_metal_strip_ranges16(s421,15,3,refill,4)==4);
   assert(!memcmp(refill,full,sizeof full));
   memset(stk,0,sizeof stk);
   assert(ac4_metal_strip_ranges(w421,15,0xffffffffu,3,stk,2)==4);
   assert(ac4_metal_strip_ranges(w421,15,0xffffffffu,3,refill,4)==4);
   assert(!memcmp(refill,full,sizeof full)); }
 /* phase424: CS shader Res no-copy hit exact */
 assert(ac4_metal_cs_shader_res_cached(7,7)==1);
 assert(ac4_metal_cs_shader_res_cached(7,8)==0);
 assert(ac4_metal_cs_shader_res_cached(0,0)==0);
 assert(ac4_metal_cs_shader_res_cached(7,0)==0);
 assert(ac4_metal_cs_shader_res_cached(0,7)==0);
 /* phase425: GS/HS stage Res no-copy hit exact */
 assert(ac4_metal_stage_res_nocopy(7,7)==1);
 assert(ac4_metal_stage_res_nocopy(7,8)==0);
 assert(ac4_metal_stage_res_nocopy(0,0)==0);
 assert(ac4_metal_stage_res_nocopy(7,0)==0);
 assert(ac4_metal_stage_res_nocopy(0,7)==0);
 /* phase426: pass-first Res no-copy hit exact
  * (incl. 0==0, exact prior ternary condition) */
 assert(ac4_metal_pass_first_res_cached(7,7)==1);
 assert(ac4_metal_pass_first_res_cached(7,8)==0);
 assert(ac4_metal_pass_first_res_cached(0,0)==1);
 assert(ac4_metal_pass_first_res_cached(7,0)==0);
 assert(ac4_metal_pass_first_res_cached(0,7)==0);
 /* phase427: dc-sig PS Res no-copy hit exact
  * (incl. 0==0, exact prior ternary condition) */
 assert(ac4_metal_dc_sig_res_cached(7,7)==1);
 assert(ac4_metal_dc_sig_res_cached(7,8)==0);
 assert(ac4_metal_dc_sig_res_cached(0,0)==1);
 assert(ac4_metal_dc_sig_res_cached(7,0)==0);
 assert(ac4_metal_dc_sig_res_cached(0,7)==0);
 /* phase428: RT Res+owner no-copy hit exact
  * (phase370 condition: h, cached==h, has Res,
  * owner present for a view) */
 assert(ac4_metal_rt_res_nocopy(7,7,1,0)==1);
 assert(ac4_metal_rt_res_nocopy(7,8,1,0)==0);
 assert(ac4_metal_rt_res_nocopy(0,0,1,0)==0);
 assert(ac4_metal_rt_res_nocopy(7,7,0,0)==0);
 assert(ac4_metal_rt_res_nocopy(7,7,1,1)==0);
 assert(ac4_metal_rt_res_nocopy(0,7,1,0)==0);
 /* phase429: raw Res read only when no owner
  * copy is wanted; owner path exact prior */
 assert(ac4_metal_res_raw_nocopy(1,0)==1);
 assert(ac4_metal_res_raw_nocopy(1,1)==0);
 assert(ac4_metal_res_raw_nocopy(0,0)==0);
 assert(ac4_metal_res_raw_nocopy(0,1)==0);
 /* phase430: ensure-fn Res no-copy exact
  * (non-null Res referenced, null = miss/false) */
 assert(ac4_metal_ensure_fn_nocopy(1)==1);
 assert(ac4_metal_ensure_fn_nocopy(0)==0);
 assert(ac4_metal_ensure_fn_nocopy(2)==1);
 /* phase431: clear-key raw read exact
  * (non-null Res read raw, null = miss/handle key) */
 assert(ac4_metal_clear_key_nocopy(1)==1);
 assert(ac4_metal_clear_key_nocopy(0)==0);
 assert(ac4_metal_clear_key_nocopy(2)==1);
 /* phase432: sub-mip owner no-copy exact
  * (non-null owner referenced, null = miss/mips1) */
 assert(ac4_metal_sub_mip_nocopy(1)==1);
 assert(ac4_metal_sub_mip_nocopy(0)==0);
 assert(ac4_metal_sub_mip_nocopy(2)==1);
 /* phase433: ctx raw no-copy exact
  * (cache hit raw, miss exact prior find/create) */
 assert(ac4_metal_ctx_raw_nocopy(1)==1);
 assert(ac4_metal_ctx_raw_nocopy(0)==0);
 assert(ac4_metal_ctx_raw_nocopy(2)==1);
 /* phase434: set-fill direct exact
  * (non-null Res into slot, null = miss/null slots) */
 assert(ac4_metal_set_fill_nocopy(1)==1);
 assert(ac4_metal_set_fill_nocopy(0)==0);
 assert(ac4_metal_set_fill_nocopy(2)==1);
 /* phase435: lazy-fill direct exact
  * (non-null Res into slot, null = miss/null slots) */
 assert(ac4_metal_lazy_fill_nocopy(1)==1);
 assert(ac4_metal_lazy_fill_nocopy(0)==0);
 assert(ac4_metal_lazy_fill_nocopy(2)==1);
 /* phase436: VB/IB fill direct exact
  * (owner into slot, null = miss/null slot) */
 assert(ac4_metal_vb_ib_fill_nocopy(1)==1);
 assert(ac4_metal_vb_ib_fill_nocopy(0)==0);
 assert(ac4_metal_vb_ib_fill_nocopy(2)==1);
 /* phase437: OM UAV raw exact
  * (raw Res read, null = miss/null) */
 assert(ac4_metal_om_uav_res_nocopy(1)==1);
 assert(ac4_metal_om_uav_res_nocopy(0)==0);
 assert(ac4_metal_om_uav_res_nocopy(2)==1);
 /* phase438: clear-scan OM raw exact
  * (raw Res read, null = miss/null) */
 assert(ac4_metal_clr_om_res_nocopy(1)==1);
 assert(ac4_metal_clr_om_res_nocopy(0)==0);
 assert(ac4_metal_clr_om_res_nocopy(2)==1);
 /* phase439: sc19 raster raw exact
  * (raw Res read, null = miss/null) */
 assert(ac4_metal_sc19_res_nocopy(1)==1);
 assert(ac4_metal_sc19_res_nocopy(0)==0);
 assert(ac4_metal_sc19_res_nocopy(2)==1);
 /* phase440: OM UAV bind 1-resolve exact
  * (raw Res+owner, null = miss/fallback) */
 assert(ac4_metal_om_uav_bind_nocopy(1)==1);
 assert(ac4_metal_om_uav_bind_nocopy(0)==0);
 assert(ac4_metal_om_uav_bind_nocopy(2)==1);
 /* phase441: cgen bump raw exact (bump iff leaf
  * owner exists and its buf non-nil, exact prior
  * buf_of(dst,&o) && o condition) */
 assert(ac4_metal_cgen_bump_nocopy(1,1)==1);
 assert(ac4_metal_cgen_bump_nocopy(1,0)==0);
 assert(ac4_metal_cgen_bump_nocopy(0,1)==0);
 assert(ac4_metal_cgen_bump_nocopy(0,0)==0);
 /* phase442: copy tex+buf 1-resolve exact (raw
  * walk iff handle Res found, else exact prior
  * nil tex/buf + untouched null owner) */
 assert(ac4_metal_copy_res_nocopy(1)==1);
 assert(ac4_metal_copy_res_nocopy(0)==0);
 assert(ac4_metal_copy_res_nocopy(2)==1);
 /* phase443: genmips Res raw exact (raw walk iff
  * srv Res found, else exact prior nil t/null
  * owner/view-subset census untouched) */
 assert(ac4_metal_genmip_res_nocopy(1)==1);
 assert(ac4_metal_genmip_res_nocopy(0)==0);
 assert(ac4_metal_genmip_res_nocopy(2)==1);
 /* phase445: update Res raw exact (raw walk iff
  * dst Res found, else exact prior nil buf/tex
  * + untouched null owner, early return) */
 assert(ac4_metal_upd_res_nocopy(1)==1);
 assert(ac4_metal_upd_res_nocopy(0)==0);
 assert(ac4_metal_upd_res_nocopy(2)==1);
 /* phase444: clear tex+key 1-resolve exact (raw
  * walk iff handle Res found, else exact prior
  * nil tex + handle-as-key) */
 assert(ac4_metal_clear_res_nocopy(1)==1);
 assert(ac4_metal_clear_res_nocopy(0)==0);
 assert(ac4_metal_clear_res_nocopy(2)==1);
 /* phase446: miss-path raw batch exact (raw/slot
  * read iff Res found, else exact prior null) */
 assert(ac4_metal_miss_raw_nocopy(1)==1);
 assert(ac4_metal_miss_raw_nocopy(0)==0);
 assert(ac4_metal_miss_raw_nocopy(2)==1);
 /* phase447: tex/buf/owner 1-walk batch exact */
 assert(ac4_metal_tb_raw_nocopy(1)==1);
 assert(ac4_metal_tb_raw_nocopy(0)==0);
 assert(ac4_metal_tb_raw_nocopy(2)==1);
 /* phase448: dc verdict cache exact */
 assert(ac4_metal_dc_vcache_hit(1,7,7,3,3)==1);
 assert(ac4_metal_dc_vcache_hit(1,7,8,3,3)==0);
 assert(ac4_metal_dc_vcache_hit(1,7,7,3,4)==0);
 assert(ac4_metal_dc_vcache_hit(0,7,7,3,3)==0);
 assert(ac4_metal_dc_vcache_slot(0)==0);
 /* phase449: clear/res key cache exact */
 assert(ac4_metal_clr_key_cache_hit(1,7,7,3,3)==1);
 assert(ac4_metal_clr_key_cache_hit(1,7,8,3,3)==0);
 assert(ac4_metal_clr_key_cache_hit(1,7,7,3,4)==0);
 assert(ac4_metal_clr_key_cache_hit(0,7,7,3,3)==0);
 /* phase450: attach locals exact */
 assert(ac4_metal_attach_local_nocopy(1)==1);
 assert(ac4_metal_attach_local_nocopy(0)==0);
 assert(ac4_metal_attach_local_nocopy(2)==1);
 /* phase451: map-family raw exact (raw walk iff
  * Res found, else exact prior nil buf/tex +
  * null owner, callers short-circuit) */
 assert(ac4_metal_map_raw_nocopy(1)==1);
 assert(ac4_metal_map_raw_nocopy(0)==0);
 assert(ac4_metal_map_raw_nocopy(2)==1);
 /* phase452: fx attachment locals exact (size read
  * once iff attachment tex present, else exact
  * prior 0s behind the same nil guards) */
 assert(ac4_metal_fx_att_local_nocopy(1)==1);
 assert(ac4_metal_fx_att_local_nocopy(0)==0);
 assert(ac4_metal_fx_att_local_nocopy(2)==1);
 /* phase453: class property locals exact (property
  * read once iff tex present, else exact prior
  * nil verdicts/log 0) */
 assert(ac4_metal_cls_prop_local_nocopy(1)==1);
 assert(ac4_metal_cls_prop_local_nocopy(0)==0);
 assert(ac4_metal_cls_prop_local_nocopy(2)==1);
 /* phase454: pipeline/VB/IB property locals exact
  * (property read once iff object present, else
  * exact prior nil/0 verdicts) */
 assert(ac4_metal_key_prop_local_nocopy(1)==1);
 assert(ac4_metal_key_prop_local_nocopy(0)==0);
 assert(ac4_metal_key_prop_local_nocopy(2)==1);
 /* phase455: CS fill counts exact (accumulated in
  * bind loops iff plan miss, else exact prior
  * plan-hit replay) */
 assert(ac4_metal_cs_fill_nocopy(1)==1);
 assert(ac4_metal_cs_fill_nocopy(0)==0);
 assert(ac4_metal_cs_fill_nocopy(2)==1);
 /* phase456: DS attachment locals exact (da/sa
  * cached iff pass descriptor present) */
 assert(ac4_metal_ds_att_local_nocopy(1)==1);
 assert(ac4_metal_ds_att_local_nocopy(0)==0);
 assert(ac4_metal_ds_att_local_nocopy(2)==1);
 /* phase457: descprop locals exact */
 assert(ac4_metal_desc_prop_local_nocopy(1)==1);
 assert(ac4_metal_desc_prop_local_nocopy(0)==0);
 assert(ac4_metal_desc_prop_local_nocopy(2)==1);
 /* phase458: copy/resolve fmt locals exact */
 assert(ac4_metal_copy_fmt_local_nocopy(1)==1);
 assert(ac4_metal_copy_fmt_local_nocopy(0)==0);
 assert(ac4_metal_copy_fmt_local_nocopy(2)==1);
 /* phase459: copyRegion fmt locals exact */
 assert(ac4_metal_region_fmt_local_nocopy(1)==1);
 assert(ac4_metal_region_fmt_local_nocopy(0)==0);
 assert(ac4_metal_region_fmt_local_nocopy(2)==1);
 /* phase460: texprop locals exact */
 assert(ac4_metal_tex_prop_local_nocopy(1)==1);
 assert(ac4_metal_tex_prop_local_nocopy(0)==0);
 assert(ac4_metal_tex_prop_local_nocopy(2)==1);
 /* phase461: bufprop locals exact */
 assert(ac4_metal_buf_prop_local_nocopy(1)==1);
 assert(ac4_metal_buf_prop_local_nocopy(0)==0);
 assert(ac4_metal_buf_prop_local_nocopy(2)==1);
 /* phase462: texcreate locals exact */
 assert(ac4_metal_tex_create_local_nocopy(1)==1);
 assert(ac4_metal_tex_create_local_nocopy(0)==0);
 assert(ac4_metal_tex_create_local_nocopy(2)==1);
 /* phase463: view_create locals exact */
 assert(ac4_metal_view_create_local_nocopy(1)==1);
 assert(ac4_metal_view_create_local_nocopy(0)==0);
 assert(ac4_metal_view_create_local_nocopy(2)==1);
 /* phase464: present locals exact */
 assert(ac4_metal_present_local_nocopy(1)==1);
 assert(ac4_metal_present_local_nocopy(0)==0);
 assert(ac4_metal_present_local_nocopy(2)==1);
 /* phase465: create_rest locals exact */
 assert(ac4_metal_create_rest_local_nocopy(1)==1);
 assert(ac4_metal_create_rest_local_nocopy(0)==0);
 assert(ac4_metal_create_rest_local_nocopy(2)==1);
 /* phase466: map_rest locals exact */
 assert(ac4_metal_map_rest_local_nocopy(1)==1);
 assert(ac4_metal_map_rest_local_nocopy(0)==0);
 assert(ac4_metal_map_rest_local_nocopy(2)==1);
 /* phase467: replay locals exact */
 assert(ac4_metal_replay_local_nocopy(1)==1);
 assert(ac4_metal_replay_local_nocopy(0)==0);
 assert(ac4_metal_replay_local_nocopy(2)==1);
 /* phase468: endenc locals exact */
 assert(ac4_metal_endenc_local_nocopy(1)==1);
 assert(ac4_metal_endenc_local_nocopy(0)==0);
 assert(ac4_metal_endenc_local_nocopy(2)==1);
 /* phase469: commitcb locals exact */
 assert(ac4_metal_commitcb_local_nocopy(1)==1);
 assert(ac4_metal_commitcb_local_nocopy(0)==0);
 assert(ac4_metal_commitcb_local_nocopy(2)==1);
 /* phase470: ensure locals exact */
 assert(ac4_metal_ensure_local_nocopy(1)==1);
 assert(ac4_metal_ensure_local_nocopy(0)==0);
 assert(ac4_metal_ensure_local_nocopy(2)==1);
 /* phase471: swap locals exact */
 assert(ac4_metal_swap_local_nocopy(1)==1);
 assert(ac4_metal_swap_local_nocopy(0)==0);
 assert(ac4_metal_swap_local_nocopy(2)==1);
 /* phase472: statecre locals exact */
 assert(ac4_metal_statecre_local_nocopy(1)==1);
 assert(ac4_metal_statecre_local_nocopy(0)==0);
 assert(ac4_metal_statecre_local_nocopy(2)==1);
 /* phase473: release locals exact */
 assert(ac4_metal_release_local_nocopy(1)==1);
 assert(ac4_metal_release_local_nocopy(0)==0);
 assert(ac4_metal_release_local_nocopy(2)==1);
 /* phase474: cmdrec locals exact */
 assert(ac4_metal_cmdrec_local_nocopy(1)==1);
 assert(ac4_metal_cmdrec_local_nocopy(0)==0);
 assert(ac4_metal_cmdrec_local_nocopy(2)==1);
 /* phase475: ctxnote locals exact */
 assert(ac4_metal_ctxnote_local_nocopy(1)==1);
 assert(ac4_metal_ctxnote_local_nocopy(0)==0);
 assert(ac4_metal_ctxnote_local_nocopy(2)==1);
 /* phase476: prebuild locals exact */
 assert(ac4_metal_prebuild_local_nocopy(1)==1);
 assert(ac4_metal_prebuild_local_nocopy(0)==0);
 assert(ac4_metal_prebuild_local_nocopy(2)==1);
 /* phase477: bakeall locals exact */
 assert(ac4_metal_bakeall_local_nocopy(1)==1);
 assert(ac4_metal_bakeall_local_nocopy(0)==0);
 assert(ac4_metal_bakeall_local_nocopy(2)==1);
 /* phase478: wgstats locals exact */
 assert(ac4_metal_wgstats_local_nocopy(1)==1);
 assert(ac4_metal_wgstats_local_nocopy(0)==0);
 assert(ac4_metal_wgstats_local_nocopy(2)==1);
 /* phase479: statearch locals exact */
 assert(ac4_metal_statearch_local_nocopy(1)==1);
 assert(ac4_metal_statearch_local_nocopy(0)==0);
 assert(ac4_metal_statearch_local_nocopy(2)==1);
 /* phase480: initcmd locals exact */
 assert(ac4_metal_initcmd_local_nocopy(1)==1);
 assert(ac4_metal_initcmd_local_nocopy(0)==0);
 assert(ac4_metal_initcmd_local_nocopy(2)==1);
 /* phase481: clearflush locals exact */
 assert(ac4_metal_clearflush_local_nocopy(1)==1);
 assert(ac4_metal_clearflush_local_nocopy(0)==0);
 assert(ac4_metal_clearflush_local_nocopy(2)==1);
 /* phase482: storetrack locals exact */
 assert(ac4_metal_storetrack_local_nocopy(1)==1);
 assert(ac4_metal_storetrack_local_nocopy(0)==0);
 assert(ac4_metal_storetrack_local_nocopy(2)==1);
 /* phase482: notescene locals exact */
 assert(ac4_metal_notescene_local_nocopy(1)==1);
 assert(ac4_metal_notescene_local_nocopy(0)==0);
 assert(ac4_metal_notescene_local_nocopy(2)==1);
 /* phase484: ringalloc locals exact */
 assert(ac4_metal_ringalloc_local_nocopy(1)==1);
 assert(ac4_metal_ringalloc_local_nocopy(0)==0);
 assert(ac4_metal_ringalloc_local_nocopy(2)==1);
 /* phase483: dispatch locals exact */
 assert(ac4_metal_dispatch_local_nocopy(1)==1);
 assert(ac4_metal_dispatch_local_nocopy(0)==0);
 assert(ac4_metal_dispatch_local_nocopy(2)==1);
 /* phase484: ringupd locals exact */
 assert(ac4_metal_ringupd_local_nocopy(1)==1);
 assert(ac4_metal_ringupd_local_nocopy(0)==0);
 assert(ac4_metal_ringupd_local_nocopy(2)==1);
 /* phase485: resolveclear locals exact */
 assert(ac4_metal_resolveclear_local_nocopy(1)==1);
 assert(ac4_metal_resolveclear_local_nocopy(0)==0);
 assert(ac4_metal_resolveclear_local_nocopy(2)==1);
 /* phase486: bindcache locals exact */
 assert(ac4_metal_bindcache_local_nocopy(1)==1);
 assert(ac4_metal_bindcache_local_nocopy(0)==0);
 assert(ac4_metal_bindcache_local_nocopy(2)==1);
 /* phase487: srvbind locals exact */
 assert(ac4_metal_srvbind_local_nocopy(1)==1);
 assert(ac4_metal_srvbind_local_nocopy(0)==0);
 assert(ac4_metal_srvbind_local_nocopy(2)==1);
 /* phase488: lensfill locals exact */
 assert(ac4_metal_lensfill_local_nocopy(1)==1);
 assert(ac4_metal_lensfill_local_nocopy(0)==0);
 assert(ac4_metal_lensfill_local_nocopy(2)==1);
 /* phase489: classbind locals exact */
 assert(ac4_metal_classbind_local_nocopy(1)==1);
 assert(ac4_metal_classbind_local_nocopy(0)==0);
 assert(ac4_metal_classbind_local_nocopy(2)==1);
 /* phase490: rescache locals exact */
 assert(ac4_metal_rescache_local_nocopy(1)==1);
 assert(ac4_metal_rescache_local_nocopy(0)==0);
 assert(ac4_metal_rescache_local_nocopy(2)==1);
 /* phase491: shmeta locals exact */
 assert(ac4_metal_shmeta_local_nocopy(1)==1);
 assert(ac4_metal_shmeta_local_nocopy(0)==0);
 assert(ac4_metal_shmeta_local_nocopy(2)==1);
 /* phase492: cblatest locals exact */
 assert(ac4_metal_cblatest_local_nocopy(1)==1);
 assert(ac4_metal_cblatest_local_nocopy(0)==0);
 assert(ac4_metal_cblatest_local_nocopy(2)==1);
 /* phase493: evictarch locals exact */
 assert(ac4_metal_evictarch_local_nocopy(1)==1);
 assert(ac4_metal_evictarch_local_nocopy(0)==0);
 assert(ac4_metal_evictarch_local_nocopy(2)==1);
 /* phase494: pressrc locals exact */
 assert(ac4_metal_pressrc_local_nocopy(1)==1);
 assert(ac4_metal_pressrc_local_nocopy(0)==0);
 assert(ac4_metal_pressrc_local_nocopy(2)==1);
 /* phase495: maphot locals exact */
 assert(ac4_metal_maphot_local_nocopy(1)==1);
 assert(ac4_metal_maphot_local_nocopy(0)==0);
 assert(ac4_metal_maphot_local_nocopy(2)==1);
 /* phase496: wgcache locals exact */
 assert(ac4_metal_wgcache_local_nocopy(1)==1);
 assert(ac4_metal_wgcache_local_nocopy(0)==0);
 assert(ac4_metal_wgcache_local_nocopy(2)==1);
 /* phase497: copyhot locals exact */
 assert(ac4_metal_copyhot_local_nocopy(1)==1);
 assert(ac4_metal_copyhot_local_nocopy(0)==0);
 assert(ac4_metal_copyhot_local_nocopy(2)==1);
 /* phase498: psohot locals exact */
 assert(ac4_metal_psohot_local_nocopy(1)==1);
 assert(ac4_metal_psohot_local_nocopy(0)==0);
 assert(ac4_metal_psohot_local_nocopy(2)==1);
 /* phase499: preshot locals exact */
 assert(ac4_metal_preshot_local_nocopy(1)==1);
 assert(ac4_metal_preshot_local_nocopy(0)==0);
 assert(ac4_metal_preshot_local_nocopy(2)==1);
 /* phase500: drawhot locals exact */
 assert(ac4_metal_drawhot_local_nocopy(1)==1);
 assert(ac4_metal_drawhot_local_nocopy(0)==0);
 assert(ac4_metal_drawhot_local_nocopy(2)==1);
 /* phase501: recordhot locals exact */
 assert(ac4_metal_recordhot_local_nocopy(1)==1);
 assert(ac4_metal_recordhot_local_nocopy(0)==0);
 assert(ac4_metal_recordhot_local_nocopy(2)==1);
 /* phase502: guardhot locals exact */
 assert(ac4_metal_guardhot_local_nocopy(1)==1);
 assert(ac4_metal_guardhot_local_nocopy(0)==0);
 assert(ac4_metal_guardhot_local_nocopy(2)==1);
 /* phase503: applystate locals exact */
 assert(ac4_metal_applystate_local_nocopy(1)==1);
 assert(ac4_metal_applystate_local_nocopy(0)==0);
 assert(ac4_metal_applystate_local_nocopy(2)==1);
 /* phase504: renderenc locals exact */
 assert(ac4_metal_renderenc_local_nocopy(1)==1);
 assert(ac4_metal_renderenc_local_nocopy(0)==0);
 assert(ac4_metal_renderenc_local_nocopy(2)==1);
 /* phase505: pipectx locals exact */
 assert(ac4_metal_pipectx_local_nocopy(1)==1);
 assert(ac4_metal_pipectx_local_nocopy(0)==0);
 assert(ac4_metal_pipectx_local_nocopy(2)==1);
 /* phase506: replayhot locals exact */
 assert(ac4_metal_replayhot_local_nocopy(1)==1);
 assert(ac4_metal_replayhot_local_nocopy(0)==0);
 assert(ac4_metal_replayhot_local_nocopy(2)==1);
 /* phase507: endenchot locals exact */
 assert(ac4_metal_endenchot_local_nocopy(1)==1);
 assert(ac4_metal_endenchot_local_nocopy(0)==0);
 assert(ac4_metal_endenchot_local_nocopy(2)==1);
 /* phase508: census2e split exact */
 assert(ac4_metal_census2e_split_needed(140)==1);
 assert(ac4_metal_census2e_split_needed(70)==0);
 assert(ac4_metal_census2e_split_needed(101)==1);
 /* phase509: commithot locals exact */
 assert(ac4_metal_commithot_local_nocopy(1)==1);
 assert(ac4_metal_commithot_local_nocopy(0)==0);
 assert(ac4_metal_commithot_local_nocopy(2)==1);
 /* phase510: fmt18hot locals exact */
 assert(ac4_metal_fmt18hot_local_nocopy(1)==1);
 assert(ac4_metal_fmt18hot_local_nocopy(0)==0);
 assert(ac4_metal_fmt18hot_local_nocopy(2)==1);
 /* phase511: ensurecbhot locals exact */
 assert(ac4_metal_ensurecbhot_local_nocopy(1)==1);
 assert(ac4_metal_ensurecbhot_local_nocopy(0)==0);
 assert(ac4_metal_ensurecbhot_local_nocopy(2)==1);
 /* phase512: clearflushhot locals exact */
 assert(ac4_metal_clearflushhot_local_nocopy(1)==1);
 assert(ac4_metal_clearflushhot_local_nocopy(0)==0);
 assert(ac4_metal_clearflushhot_local_nocopy(2)==1);
 /* phase513: genmipshot locals exact */
 assert(ac4_metal_genmipshot_local_nocopy(1)==1);
 assert(ac4_metal_genmipshot_local_nocopy(0)==0);
 assert(ac4_metal_genmipshot_local_nocopy(2)==1);
 /* phase514: prebuildhot locals exact */
 assert(ac4_metal_prebuildhot_local_nocopy(1)==1);
 assert(ac4_metal_prebuildhot_local_nocopy(0)==0);
 assert(ac4_metal_prebuildhot_local_nocopy(2)==1);
 /* phase515: viewcreatehot locals exact */
 assert(ac4_metal_viewcreatehot_local_nocopy(1)==1);
 assert(ac4_metal_viewcreatehot_local_nocopy(0)==0);
 assert(ac4_metal_viewcreatehot_local_nocopy(2)==1);
 /* phase516: texcreatehot locals exact */
 assert(ac4_metal_texcreatehot_local_nocopy(1)==1);
 assert(ac4_metal_texcreatehot_local_nocopy(0)==0);
 assert(ac4_metal_texcreatehot_local_nocopy(2)==1);
 /* phase517: layouthot locals exact */
 assert(ac4_metal_layouthot_local_nocopy(1)==1);
 assert(ac4_metal_layouthot_local_nocopy(0)==0);
 assert(ac4_metal_layouthot_local_nocopy(2)==1);
 /* phase518: statehot locals exact */
 assert(ac4_metal_statehot_local_nocopy(1)==1);
 assert(ac4_metal_statehot_local_nocopy(0)==0);
 assert(ac4_metal_statehot_local_nocopy(2)==1);
 /* phase519: rthot locals exact */
 assert(ac4_metal_rthot_local_nocopy(1)==1);
 assert(ac4_metal_rthot_local_nocopy(0)==0);
 assert(ac4_metal_rthot_local_nocopy(2)==1);
 /* phase520: effrthot locals exact */
 assert(ac4_metal_effrthot_local_nocopy(1)==1);
 assert(ac4_metal_effrthot_local_nocopy(0)==0);
 assert(ac4_metal_effrthot_local_nocopy(2)==1);
 /* phase521: renderdeschot locals exact */
 assert(ac4_metal_renderdeschot_local_nocopy(1)==1);
 assert(ac4_metal_renderdeschot_local_nocopy(0)==0);
 assert(ac4_metal_renderdeschot_local_nocopy(2)==1);
 /* phase522: srvreshot locals exact */
 assert(ac4_metal_srvreshot_local_nocopy(1)==1);
 assert(ac4_metal_srvreshot_local_nocopy(0)==0);
 assert(ac4_metal_srvreshot_local_nocopy(2)==1);
 /* phase523: clearhot locals exact */
 assert(ac4_metal_clearhot_local_nocopy(1)==1);
 assert(ac4_metal_clearhot_local_nocopy(0)==0);
 assert(ac4_metal_clearhot_local_nocopy(2)==1);
 /* phase524: buildallhot locals exact */
 assert(ac4_metal_buildallhot_local_nocopy(1)==1);
 assert(ac4_metal_buildallhot_local_nocopy(0)==0);
 assert(ac4_metal_buildallhot_local_nocopy(2)==1);
 /* phase525: reswalkhot locals exact */
 assert(ac4_metal_reswalkhot_local_nocopy(1)==1);
 assert(ac4_metal_reswalkhot_local_nocopy(0)==0);
 assert(ac4_metal_reswalkhot_local_nocopy(2)==1);
 /* phase526: shaderhot locals exact */
 assert(ac4_metal_shaderhot_local_nocopy(1)==1);
 assert(ac4_metal_shaderhot_local_nocopy(0)==0);
 assert(ac4_metal_shaderhot_local_nocopy(2)==1);
 /* phase527: ctxhot locals exact */
 assert(ac4_metal_ctxhot_local_nocopy(1)==1);
 assert(ac4_metal_ctxhot_local_nocopy(0)==0);
 assert(ac4_metal_ctxhot_local_nocopy(2)==1);
 /* phase528: updwalkhot locals exact */
 assert(ac4_metal_updwalkhot_local_nocopy(1)==1);
 assert(ac4_metal_updwalkhot_local_nocopy(0)==0);
 assert(ac4_metal_updwalkhot_local_nocopy(2)==1);
 /* phase529: anyclr cache hit/slot exact */
 assert(ac4_metal_anyclr_cache_hit(1,1,1)==1);
 assert(ac4_metal_anyclr_cache_hit(0,1,1)==0);
 assert(ac4_metal_anyclr_cache_hit(1,0,1)==0);
 assert(ac4_metal_anyclr_cache_hit(1,1,0)==0);
 assert(ac4_metal_anyclr_cache_slot(0)<128);
 assert(ac4_metal_anyclr_cache_slot(0xdeadbeefu)==
        ac4_metal_anyclr_cache_slot(0xdeadbeefu));
 assert(ac4_metal_anyclr_cache_slot(0xffffffffu)<128);
 /* phase530: cbhandhot locals exact */
 assert(ac4_metal_cbhandhot_local_nocopy(1)==1);
 assert(ac4_metal_cbhandhot_local_nocopy(0)==0);
 assert(ac4_metal_cbhandhot_local_nocopy(2)==1);
 /* phase531: fxplanhot locals exact */
 assert(ac4_metal_fxplanhot_local_nocopy(1)==1);
 assert(ac4_metal_fxplanhot_local_nocopy(0)==0);
 assert(ac4_metal_fxplanhot_local_nocopy(2)==1);
 /* phase532: cstailhot locals exact */
 assert(ac4_metal_cstailhot_local_nocopy(1)==1);
 assert(ac4_metal_cstailhot_local_nocopy(0)==0);
 assert(ac4_metal_cstailhot_local_nocopy(2)==1);
 /* phase533: psoplanhot locals exact */
 assert(ac4_metal_psoplanhot_local_nocopy(1)==1);
 assert(ac4_metal_psoplanhot_local_nocopy(0)==0);
 assert(ac4_metal_psoplanhot_local_nocopy(2)==1);
 /* phase534: preskiphot locals exact */
 assert(ac4_metal_preskiphot_local_nocopy(1)==1);
 assert(ac4_metal_preskiphot_local_nocopy(0)==0);
 assert(ac4_metal_preskiphot_local_nocopy(2)==1);
 /* phase535: drawscanhot locals exact */
 assert(ac4_metal_drawscanhot_local_nocopy(1)==1);
 assert(ac4_metal_drawscanhot_local_nocopy(0)==0);
 assert(ac4_metal_drawscanhot_local_nocopy(2)==1);
 /* phase536: effplanhot locals exact */
 assert(ac4_metal_effplanhot_local_nocopy(1)==1);
 assert(ac4_metal_effplanhot_local_nocopy(0)==0);
 assert(ac4_metal_effplanhot_local_nocopy(2)==1);
 /* phase537: scenehot locals exact */
 assert(ac4_metal_scenehot_local_nocopy(1)==1);
 assert(ac4_metal_scenehot_local_nocopy(0)==0);
 assert(ac4_metal_scenehot_local_nocopy(2)==1);
 /* phase538: guardplanhot locals exact */
 assert(ac4_metal_guardplanhot_local_nocopy(1)==1);
 assert(ac4_metal_guardplanhot_local_nocopy(0)==0);
 assert(ac4_metal_guardplanhot_local_nocopy(2)==1);
 /* phase539: rencpasshot locals exact */
 assert(ac4_metal_rencpasshot_local_nocopy(1)==1);
 assert(ac4_metal_rencpasshot_local_nocopy(0)==0);
 assert(ac4_metal_rencpasshot_local_nocopy(2)==1);
 /* phase540: applybchot locals exact */
 assert(ac4_metal_applybchot_local_nocopy(1)==1);
 assert(ac4_metal_applybchot_local_nocopy(0)==0);
 assert(ac4_metal_applybchot_local_nocopy(2)==1);
 /* phase541: csphhot locals exact */
 assert(ac4_metal_csphhot_local_nocopy(1)==1);
 assert(ac4_metal_csphhot_local_nocopy(0)==0);
 assert(ac4_metal_csphhot_local_nocopy(2)==1);
 /* phase542: drawplanhot locals exact */
 assert(ac4_metal_drawplanhot_local_nocopy(1)==1);
 assert(ac4_metal_drawplanhot_local_nocopy(0)==0);
 assert(ac4_metal_drawplanhot_local_nocopy(2)==1);
 /* phase543: endencpasshot locals exact */
 assert(ac4_metal_endencpasshot_local_nocopy(1)==1);
 assert(ac4_metal_endencpasshot_local_nocopy(0)==0);
 assert(ac4_metal_endencpasshot_local_nocopy(2)==1);
 /* phase544: cbcommithot locals exact */
 assert(ac4_metal_cbcommithot_local_nocopy(1)==1);
 assert(ac4_metal_cbcommithot_local_nocopy(0)==0);
 assert(ac4_metal_cbcommithot_local_nocopy(2)==1);
 /* phase545: ensureflushhot locals exact */
 assert(ac4_metal_ensureflushhot_local_nocopy(1)==1);
 assert(ac4_metal_ensureflushhot_local_nocopy(0)==0);
 assert(ac4_metal_ensureflushhot_local_nocopy(2)==1);
 /* phase546: census2f split exact */
 assert(ac4_metal_census2f_split_needed(144)==1);
 assert(ac4_metal_census2f_split_needed(72)==0);
 assert(ac4_metal_census2f_split_needed(101)==1);
 /* phase547: presdirtyhot locals exact */
 assert(ac4_metal_presdirtyhot_local_nocopy(1)==1);
 assert(ac4_metal_presdirtyhot_local_nocopy(0)==0);
 assert(ac4_metal_presdirtyhot_local_nocopy(2)==1);
 /* phase548: ringalloc2hot locals exact */
 assert(ac4_metal_ringalloc2hot_local_nocopy(1)==1);
 assert(ac4_metal_ringalloc2hot_local_nocopy(0)==0);
 assert(ac4_metal_ringalloc2hot_local_nocopy(2)==1);
 /* phase549: effclrhot locals exact */
 assert(ac4_metal_effclrhot_local_nocopy(1)==1);
 assert(ac4_metal_effclrhot_local_nocopy(0)==0);
 assert(ac4_metal_effclrhot_local_nocopy(2)==1);
 /* phase548: ccbindhot locals exact */
 assert(ac4_metal_ccbindhot_local_nocopy(1)==1);
 assert(ac4_metal_ccbindhot_local_nocopy(0)==0);
 assert(ac4_metal_ccbindhot_local_nocopy(2)==1);
 /* phase550: csplanhot locals exact */
 assert(ac4_metal_csplanhot_local_nocopy(1)==1);
 assert(ac4_metal_csplanhot_local_nocopy(0)==0);
 assert(ac4_metal_csplanhot_local_nocopy(2)==1);
 /* phase551: dispatchhot2 locals exact */
 assert(ac4_metal_dispatchhot2_local_nocopy(1)==1);
 assert(ac4_metal_dispatchhot2_local_nocopy(0)==0);
 assert(ac4_metal_dispatchhot2_local_nocopy(2)==1);
 /* phase552: applyhot2 locals exact */
 assert(ac4_metal_applyhot2_local_nocopy(1)==1);
 assert(ac4_metal_applyhot2_local_nocopy(0)==0);
 assert(ac4_metal_applyhot2_local_nocopy(2)==1);
 /* phase553: recipehot locals exact */
 assert(ac4_metal_recipehot_local_nocopy(1)==1);
 assert(ac4_metal_recipehot_local_nocopy(0)==0);
 assert(ac4_metal_recipehot_local_nocopy(2)==1);
 /* phase554: shmetahot locals exact */
 assert(ac4_metal_shmetahot_local_nocopy(1)==1);
 assert(ac4_metal_shmetahot_local_nocopy(0)==0);
 assert(ac4_metal_shmetahot_local_nocopy(2)==1);
 /* phase555: statshot locals exact */
 assert(ac4_metal_statshot_local_nocopy(1)==1);
 assert(ac4_metal_statshot_local_nocopy(0)==0);
 assert(ac4_metal_statshot_local_nocopy(2)==1);
 /* phase556: pipectx2hot locals exact */
 assert(ac4_metal_pipectx2hot_local_nocopy(1)==1);
 assert(ac4_metal_pipectx2hot_local_nocopy(0)==0);
 assert(ac4_metal_pipectx2hot_local_nocopy(2)==1);
 /* phase557: guard2hot locals exact */
 assert(ac4_metal_guard2hot_local_nocopy(1)==1);
 assert(ac4_metal_guard2hot_local_nocopy(0)==0);
 assert(ac4_metal_guard2hot_local_nocopy(2)==1);
 /* phase558: texcreate2hot locals exact */
 assert(ac4_metal_texcreate2hot_local_nocopy(1)==1);
 assert(ac4_metal_texcreate2hot_local_nocopy(0)==0);
 assert(ac4_metal_texcreate2hot_local_nocopy(2)==1);
 /* phase559: endcommit2hot locals exact */
 assert(ac4_metal_endcommit2hot_local_nocopy(1)==1);
 assert(ac4_metal_endcommit2hot_local_nocopy(0)==0);
 assert(ac4_metal_endcommit2hot_local_nocopy(2)==1);
 /* phase560: drawnotehot locals exact */
 assert(ac4_metal_drawnotehot_local_nocopy(1)==1);
 assert(ac4_metal_drawnotehot_local_nocopy(0)==0);
 assert(ac4_metal_drawnotehot_local_nocopy(2)==1);
 /* phase561: renc2hot locals exact */
 assert(ac4_metal_renc2hot_local_nocopy(1)==1);
 assert(ac4_metal_renc2hot_local_nocopy(0)==0);
 assert(ac4_metal_renc2hot_local_nocopy(2)==1);
 /* phase562: pipecreatehot locals exact */
 assert(ac4_metal_pipecreatehot_local_nocopy(1)==1);
 assert(ac4_metal_pipecreatehot_local_nocopy(0)==0);
 assert(ac4_metal_pipecreatehot_local_nocopy(2)==1);
 /* phase563: pressrc2hot locals exact */
 assert(ac4_metal_pressrc2hot_local_nocopy(1)==1);
 assert(ac4_metal_pressrc2hot_local_nocopy(0)==0);
 assert(ac4_metal_pressrc2hot_local_nocopy(2)==1);
 /* phase564: wholegamehot locals exact */
 assert(ac4_metal_wholegamehot_local_nocopy(1)==1);
 assert(ac4_metal_wholegamehot_local_nocopy(0)==0);
 assert(ac4_metal_wholegamehot_local_nocopy(2)==1);
 /* phase565: relmaphot locals exact */
 assert(ac4_metal_relmaphot_local_nocopy(1)==1);
 assert(ac4_metal_relmaphot_local_nocopy(0)==0);
 assert(ac4_metal_relmaphot_local_nocopy(2)==1);
 /* phase566: ensurecb2hot locals exact */
 assert(ac4_metal_ensurecb2hot_local_nocopy(1)==1);
 assert(ac4_metal_ensurecb2hot_local_nocopy(0)==0);
 assert(ac4_metal_ensurecb2hot_local_nocopy(2)==1);
 /* phase567: pres2hot locals exact */
 assert(ac4_metal_pres2hot_local_nocopy(1)==1);
 assert(ac4_metal_pres2hot_local_nocopy(0)==0);
 assert(ac4_metal_pres2hot_local_nocopy(2)==1);
 /* phase567: reslookuphot locals exact */
 assert(ac4_metal_reslookuphot_local_nocopy(1)==1);
 assert(ac4_metal_reslookuphot_local_nocopy(0)==0);
 assert(ac4_metal_reslookuphot_local_nocopy(2)==1);
 /* phase568: initshuthot locals exact */
 assert(ac4_metal_initshuthot_local_nocopy(1)==1);
 assert(ac4_metal_initshuthot_local_nocopy(0)==0);
 assert(ac4_metal_initshuthot_local_nocopy(2)==1);
 /* phase569: ringbind2hot locals exact */
 assert(ac4_metal_ringbind2hot_local_nocopy(1)==1);
 assert(ac4_metal_ringbind2hot_local_nocopy(0)==0);
 assert(ac4_metal_ringbind2hot_local_nocopy(2)==1);
 /* phase570: prebuild2hot locals exact */
 assert(ac4_metal_prebuild2hot_local_nocopy(1)==1);
 assert(ac4_metal_prebuild2hot_local_nocopy(0)==0);
 assert(ac4_metal_prebuild2hot_local_nocopy(2)==1);
 /* phase571: reckeyhot locals exact */
 assert(ac4_metal_reckeyhot_local_nocopy(1)==1);
 assert(ac4_metal_reckeyhot_local_nocopy(0)==0);
 assert(ac4_metal_reckeyhot_local_nocopy(2)==1);
 /* phase572: statecachehot locals exact */
 assert(ac4_metal_statecachehot_local_nocopy(1)==1);
 assert(ac4_metal_statecachehot_local_nocopy(0)==0);
 assert(ac4_metal_statecachehot_local_nocopy(2)==1);
 /* phase573: pipearchivehot locals exact */
 assert(ac4_metal_pipearchivehot_local_nocopy(1)==1);
 assert(ac4_metal_pipearchivehot_local_nocopy(0)==0);
 assert(ac4_metal_pipearchivehot_local_nocopy(2)==1);
 /* phase574: clear2hot locals exact */
 assert(ac4_metal_clear2hot_local_nocopy(1)==1);
 assert(ac4_metal_clear2hot_local_nocopy(0)==0);
 assert(ac4_metal_clear2hot_local_nocopy(2)==1);
 /* phase575: tex13dstatehot locals exact */
 assert(ac4_metal_tex13dstatehot_local_nocopy(1)==1);
 assert(ac4_metal_tex13dstatehot_local_nocopy(0)==0);
 assert(ac4_metal_tex13dstatehot_local_nocopy(2)==1);
 /* phase576: unmaphot locals exact */
 assert(ac4_metal_unmaphot_local_nocopy(1)==1);
 assert(ac4_metal_unmaphot_local_nocopy(0)==0);
 assert(ac4_metal_unmaphot_local_nocopy(2)==1);
 /* phase577: texreadhot locals exact */
 assert(ac4_metal_texreadhot_local_nocopy(1)==1);
 assert(ac4_metal_texreadhot_local_nocopy(0)==0);
 assert(ac4_metal_texreadhot_local_nocopy(2)==1);
 /* phase578: passphhot locals exact (wiring repair) */
 assert(ac4_metal_passphhot_local_nocopy(1)==1);
 assert(ac4_metal_passphhot_local_nocopy(0)==0);
 assert(ac4_metal_passphhot_local_nocopy(2)==1);
 /* phase578: ccupdhot locals exact */
 assert(ac4_metal_ccupdhot_local_nocopy(1)==1);
 assert(ac4_metal_ccupdhot_local_nocopy(0)==0);
 assert(ac4_metal_ccupdhot_local_nocopy(2)==1);
 /* phase579: tailbindhot locals exact */
 assert(ac4_metal_tailbindhot_local_nocopy(1)==1);
 assert(ac4_metal_tailbindhot_local_nocopy(0)==0);
 assert(ac4_metal_tailbindhot_local_nocopy(2)==1);
 /* phase580: census2gsplit locals exact */
 assert(ac4_metal_census2gsplit_local_nocopy(1)==1);
 assert(ac4_metal_census2gsplit_local_nocopy(0)==0);
 assert(ac4_metal_census2gsplit_local_nocopy(2)==1);
 /* phase581: copyreshot locals exact */
 assert(ac4_metal_copyreshot_local_nocopy(1)==1);
 assert(ac4_metal_copyreshot_local_nocopy(0)==0);
 assert(ac4_metal_copyreshot_local_nocopy(2)==1);
 /* phase582: ctxwraphot locals exact */
 assert(ac4_metal_ctxwraphot_local_nocopy(1)==1);
 assert(ac4_metal_ctxwraphot_local_nocopy(0)==0);
 assert(ac4_metal_ctxwraphot_local_nocopy(2)==1);
 /* phase583: lookup2hot locals exact */
 assert(ac4_metal_lookup2hot_local_nocopy(1)==1);
 assert(ac4_metal_lookup2hot_local_nocopy(0)==0);
 assert(ac4_metal_lookup2hot_local_nocopy(2)==1);
 /* phase584: rawownhot locals exact */
 assert(ac4_metal_rawownhot_local_nocopy(1)==1);
 assert(ac4_metal_rawownhot_local_nocopy(0)==0);
 assert(ac4_metal_rawownhot_local_nocopy(2)==1);
 /* phase585: srvuavhot locals exact */
 assert(ac4_metal_srvuavhot_local_nocopy(1)==1);
 assert(ac4_metal_srvuavhot_local_nocopy(0)==0);
 assert(ac4_metal_srvuavhot_local_nocopy(2)==1);
 /* phase586: classlenshot locals exact */
 assert(ac4_metal_classlenshot_local_nocopy(1)==1);
 assert(ac4_metal_classlenshot_local_nocopy(0)==0);
 assert(ac4_metal_classlenshot_local_nocopy(2)==1);
 /* phase587: lastghot locals exact */
 assert(ac4_metal_lastghot_local_nocopy(1)==1);
 assert(ac4_metal_lastghot_local_nocopy(0)==0);
 assert(ac4_metal_lastghot_local_nocopy(2)==1);
 /* phase588: cmdreservehot locals exact */
 assert(ac4_metal_cmdreservehot_local_nocopy(1)==1);
 assert(ac4_metal_cmdreservehot_local_nocopy(0)==0);
 assert(ac4_metal_cmdreservehot_local_nocopy(2)==1);
 /* phase589: ctxsethot locals exact */
 assert(ac4_metal_ctxsethot_local_nocopy(1)==1);
 assert(ac4_metal_ctxsethot_local_nocopy(0)==0);
 assert(ac4_metal_ctxsethot_local_nocopy(2)==1);
 /* phase590: cbhandlerhot locals exact */
 assert(ac4_metal_cbhandlerhot_local_nocopy(1)==1);
 assert(ac4_metal_cbhandlerhot_local_nocopy(0)==0);
 assert(ac4_metal_cbhandlerhot_local_nocopy(2)==1);
 /* phase591: vecassignhot locals exact */
 assert(ac4_metal_vecassignhot_local_nocopy(1)==1);
 assert(ac4_metal_vecassignhot_local_nocopy(0)==0);
 assert(ac4_metal_vecassignhot_local_nocopy(2)==1);
 /* phase592: statemvhot locals exact */
 assert(ac4_metal_statemvhot_local_nocopy(1)==1);
 assert(ac4_metal_statemvhot_local_nocopy(0)==0);
 assert(ac4_metal_statemvhot_local_nocopy(2)==1);
 /* phase593: recipemvhot locals exact */
 assert(ac4_metal_recipemvhot_local_nocopy(1)==1);
 assert(ac4_metal_recipemvhot_local_nocopy(0)==0);
 assert(ac4_metal_recipemvhot_local_nocopy(2)==1);
 /* phase594: shaderloadhot locals exact */
 assert(ac4_metal_shaderloadhot_local_nocopy(1)==1);
 assert(ac4_metal_shaderloadhot_local_nocopy(0)==0);
 assert(ac4_metal_shaderloadhot_local_nocopy(2)==1);
 /* phase595: shmetapubhot locals exact */
 assert(ac4_metal_shmetapubhot_local_nocopy(1)==1);
 assert(ac4_metal_shmetapubhot_local_nocopy(0)==0);
 assert(ac4_metal_shmetapubhot_local_nocopy(2)==1);
 /* phase596: shparsehot locals exact */
 assert(ac4_metal_shparsehot_local_nocopy(1)==1);
 assert(ac4_metal_shparsehot_local_nocopy(0)==0);
 assert(ac4_metal_shparsehot_local_nocopy(2)==1);
 { uint32_t bm=9,tm=9,sm=9; /* phase596 single-pass exact */
   assert(ac4_metal_parse_slot_masks(
     "[[buffer(30)]] [[buffer(31)]] [[texture(0)]]"
     "[[sampler(15)]] [[sampler(16)]] [[ buffer ( 2 ) ]]"
     "[[texturex(3)]] [[color(0)]]",&bm,&tm,&sm)==1);
   assert(bm==((1u<<30)|(1u<<2))&&tm==(1u<<0)&&sm==(1u<<15));
   assert(ac4_metal_parse_slot_masks(
     "[[buffer(31)]] [[sampler(16)]]",&bm,&tm,&sm)==0);
   assert(bm==0&&tm==0&&sm==0); }
 /* phase597: buildidenthot locals exact */
 assert(ac4_metal_buildidenthot_local_nocopy(1)==1);
 assert(ac4_metal_buildidenthot_local_nocopy(0)==0);
 assert(ac4_metal_buildidenthot_local_nocopy(2)==1);
 /* phase598: archstathot locals exact */
 assert(ac4_metal_archstathot_local_nocopy(1)==1);
 assert(ac4_metal_archstathot_local_nocopy(0)==0);
 /* phase599: classscanboundhot locals exact */
 assert(ac4_metal_classscanboundhot_local_nocopy(1)==1);
 assert(ac4_metal_classscanboundhot_local_nocopy(0)==0);
 assert(ac4_metal_find_within("xx[[texture(3)]]",16,0,"[[texture(",48)==2);
 assert(ac4_metal_find_within("depth padding padding padding padding padding padding [[texture(3)]]",68,0,"[[texture(",48)==(size_t)-1);
 assert(ac4_metal_rfind_within("[[sampler(2)]] /* comparison sampler */",39,15,"[[sampler(",48)==0);
 assert(ac4_metal_rfind_within("[[sampler(2)]]",14,0,"[[texture(",48)==(size_t)-1);
 assert(ac4_metal_find_within_n("xx[[texture(3)]]",16,0,"[[texture(",10,48)==2); /*630*/
 assert(ac4_metal_rfind_within_n("[[sampler(2)]]",14,0,"[[sampler(",10,48)==0);
 /* phase600: progwritehot locals exact */
 assert(ac4_metal_progwritehot_local_nocopy(1)==1);
 assert(ac4_metal_progwritehot_local_nocopy(0)==0);
 assert(ac4_metal_write_small_file("/tmp/ac4_phase600_test.txt","v82 ident=ab n=3\n")==1);
 assert(ac4_metal_write_small_file(NULL,"x")==0);
 assert(ac4_metal_write_small_file("/tmp/ac4_phase600_test.txt",NULL)==0);
 /* phase601: buildpathhot locals exact */
 assert(ac4_metal_buildpathhot_local_nocopy(1)==1);
 assert(ac4_metal_buildpathhot_local_nocopy(0)==0);
 assert(ac4_metal_buildpathhot_local_nocopy(2)==1);
 /* phase602: shnamehot locals exact */
 assert(ac4_metal_shnamehot_local_nocopy(1)==1);
 assert(ac4_metal_shnamehot_local_nocopy(0)==0);
 { unsigned fv=0; int sg=-9; /* phase602 fast parse exact */
   assert(ac4_metal_parse_msl_name_fast("0123abcd_vs.msl",&fv,&sg)==1&&fv==0x0123abcdu&&sg==AC4_STAGE_VS);
   assert(ac4_metal_parse_msl_name_fast("ABCDEF01_ps.msl",&fv,&sg)==1&&fv==0xabcdef01u&&sg==AC4_STAGE_PS);
   assert(ac4_metal_parse_msl_name_fast("0000000f_cs.msl",&fv,&sg)==1&&fv==15u&&sg==AC4_STAGE_CS);
   assert(ac4_metal_parse_msl_name_fast("0123abcd_gs.msl",&fv,&sg)==0);
   assert(ac4_metal_parse_msl_name_fast("123abcd_vs.msl",&fv,&sg)==0);
   assert(ac4_metal_parse_msl_name_fast("0123abcd_vs.mslx",&fv,&sg)==0);
   assert(ac4_metal_parse_msl_name_fast(NULL,&fv,&sg)==0); }
 /* phase603: wgindexhot locals exact */
 assert(ac4_metal_wgindexhot_local_nocopy(1)==1);
 assert(ac4_metal_wgindexhot_local_nocopy(0)==0);
 { char lb[192]; int ll=ac4_metal_wg_index_line(lb,sizeof lb,7,0xabcULL,0x123ULL,256,128,3,1,208,4096); /* phase603 exact bytes */
   assert(ll==(int)strlen(lb));
   assert(strcmp(lb,"7 abc 123 256x128 mips=3 slices=1 fmt=208 bytes=4096\n")==0);
   assert(ac4_metal_wg_index_line(lb,8,7,0xabcULL,0x123ULL,256,128,3,1,208,4096)>8); }
 /* phase604: shpathhot locals exact */
 assert(ac4_metal_shpathhot_local_nocopy(1)==1);
 assert(ac4_metal_shpathhot_local_nocopy(0)==0);
 assert(ac4_metal_shpathhot_local_nocopy(2)==1);
 /* phase605: recipebulkhot locals exact */
 assert(ac4_metal_recipebulkhot_local_nocopy(1)==1);
 assert(ac4_metal_recipebulkhot_local_nocopy(0)==0);
 assert(ac4_metal_record_count(2500,1000)==2); /* phase605 */
 assert(ac4_metal_record_count(999,1000)==0);
 assert(ac4_metal_record_count(3000,1000)==3);
 assert(ac4_metal_record_count(3000,0)==0);
 /* phase606: bakeloghot locals exact */
 assert(ac4_metal_bakeloghot_local_nocopy(1)==1);
 assert(ac4_metal_bakeloghot_local_nocopy(0)==0);
 assert(ac4_metal_bakeloghot_local_nocopy(2)==1);
 /* phase607: recloadbulkhot locals exact */
 assert(ac4_metal_recloadbulkhot_local_nocopy(1)==1);
 assert(ac4_metal_recloadbulkhot_local_nocopy(0)==0);
 assert(ac4_metal_recloadbulkhot_local_nocopy(2)==1);
 /* phase608: dedupehashhot locals exact */
 assert(ac4_metal_dedupehashhot_local_nocopy(1)==1);
 assert(ac4_metal_dedupehashhot_local_nocopy(0)==0);
 assert(ac4_metal_dedupehashhot_local_nocopy(2)==1);
 /* phase609: archskiphot locals exact */
 assert(ac4_metal_archskiphot_local_nocopy(1)==1);
 assert(ac4_metal_archskiphot_local_nocopy(0)==0);
 assert(ac4_metal_archskiphot_local_nocopy(2)==1);
 /* phase610: buildnamehot locals exact */
 assert(ac4_metal_buildnamehot_local_nocopy(1)==1);
 assert(ac4_metal_buildnamehot_local_nocopy(0)==0);
 assert(ac4_metal_buildnamehot_local_nocopy(2)==1);
 /* phase611: progtmphot locals exact */
 assert(ac4_metal_progtmphot_local_nocopy(1)==1);
 assert(ac4_metal_progtmphot_local_nocopy(0)==0);
 assert(ac4_metal_progtmphot_local_nocopy(2)==1);
 /* phase612: recipeemplacehot locals exact */
 assert(ac4_metal_recipeemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_recipeemplacehot_local_nocopy(0)==0);
 assert(ac4_metal_recipeemplacehot_local_nocopy(2)==1);
 /* phase613: rdefhot locals exact */
 assert(ac4_metal_rdefhot_local_nocopy(1)==1);
 assert(ac4_metal_rdefhot_local_nocopy(0)==0);
 assert(ac4_metal_rdefhot_local_nocopy(2)==1);
 assert(ac4_metal_shader_class_flags("// RDEF bindings: FlowMap0, TerrainNormal1\n")==(AC4_CLS_WATER|AC4_CLS_TERRAIN)); /*613*/
 assert(ac4_metal_shader_class_flags("// RDEF bindings: WaterNorma, GBufferX, SpritesConsts\n")==(AC4_CLS_GBUFFER|AC4_CLS_PARTICLE));
 assert(ac4_metal_shader_class_flags("// RDEF bindings: x\nWaterNormal TerrainDiffuse")==0);
 assert(ac4_metal_shader_class_flags("// RDEF bindings: TextureDepthDX11 WeatherReflection")==(AC4_CLS_GBUFFER|AC4_CLS_REFLECT));
 /* phase614: slotnamehot locals exact */
 assert(ac4_metal_slotnamehot_local_nocopy(1)==1);
 assert(ac4_metal_slotnamehot_local_nocopy(0)==0);
 assert(ac4_metal_slotnamehot_local_nocopy(2)==1);
 { uint32_t bm=0,tm=0,sm=0; /*614 exact masks kept*/
   assert(ac4_metal_parse_slot_masks("[[buffer(3)]] [[texture(4)]] [[sampler(5)]] [[bufferx(6)]]",&bm,&tm,&sm)==1);
   assert(bm==(1u<<3)&&tm==(1u<<4)&&sm==(1u<<5)); }
 /* phase615: slotparsehot locals exact */
 assert(ac4_metal_slotparsehot_local_nocopy(1)==1);
 assert(ac4_metal_slotparsehot_local_nocopy(0)==0);
 assert(ac4_metal_slotparsehot_local_nocopy(2)==1);
 assert(ac4_metal_parse_slot_num("15)")==15); /*615*/
 assert(ac4_metal_parse_slot_num("0)")==0);
 assert(ac4_metal_parse_slot_num(" 30)")==30);
 assert(ac4_metal_parse_slot_num("-3)")== -3);
 assert(ac4_metal_parse_slot_num("x)")==0);
 assert(ac4_metal_parse_slot_num("99999999999)")>=31);
 assert(ac4_metal_parse_slot_num(NULL)==0);
 /* phase616: readfilehot locals exact */
 assert(ac4_metal_readfilehot_local_nocopy(1)==1);
 assert(ac4_metal_readfilehot_local_nocopy(0)==0);
 assert(ac4_metal_readfilehot_local_nocopy(2)==1);
 /* phase617: census2hsplit locals exact */
 assert(ac4_metal_census2hsplit_local_nocopy(1)==1);
 assert(ac4_metal_census2hsplit_local_nocopy(0)==0);
 assert(ac4_metal_census2hsplit_local_nocopy(2)==1);
 /* phase618: tgparsehot locals exact */
 assert(ac4_metal_tgparsehot_local_nocopy(1)==1);
 assert(ac4_metal_tgparsehot_local_nocopy(0)==0);
 assert(ac4_metal_tgparsehot_local_nocopy(2)==1);
 { uint32_t x=0,y=0,z=0; /*618 exact tg parse*/
   assert(ac4_metal_parse_thread_group("dcl_thread_group 8, 4, 1",&x,&y,&z)==3&&x==8&&y==4&&z==1);
   assert(ac4_metal_parse_thread_group("dcl_thread_group 8,4,1",&x,&y,&z)==3&&x==8&&y==4&&z==1);
   assert(ac4_metal_parse_thread_group("dcl_thread_group 8, 4",&x,&y,&z)==2);
   assert(ac4_metal_parse_thread_group("dcl_thread_group x, 4, 1",&x,&y,&z)==0);
   assert(ac4_metal_parse_thread_group("other 8, 4, 1",&x,&y,&z)==0);
   assert(ac4_metal_parse_thread_group(NULL,&x,&y,&z)==0); }
 /* phase619: buildsuffixhot locals exact */
 assert(ac4_metal_buildsuffixhot_local_nocopy(1)==1);
 assert(ac4_metal_buildsuffixhot_local_nocopy(0)==0);
 assert(ac4_metal_buildsuffixhot_local_nocopy(2)==1);
 /* phase620: wgfilehot locals exact */
 assert(ac4_metal_wgfilehot_local_nocopy(1)==1);
 assert(ac4_metal_wgfilehot_local_nocopy(0)==0);
 assert(ac4_metal_wgfilehot_local_nocopy(2)==1);
 /* phase621: progreadhot locals exact */
 assert(ac4_metal_progreadhot_local_nocopy(1)==1);
 assert(ac4_metal_progreadhot_local_nocopy(0)==0);
 assert(ac4_metal_progreadhot_local_nocopy(2)==1);
 /* phase622: identfnvhot locals exact */
 assert(ac4_metal_identfnvhot_local_nocopy(1)==1);
 assert(ac4_metal_identfnvhot_local_nocopy(0)==0);
 assert(ac4_metal_identfnvhot_local_nocopy(2)==1);
 /* phase623: wgstatehot locals exact */
 assert(ac4_metal_wgstatehot_local_nocopy(1)==1);
 assert(ac4_metal_wgstatehot_local_nocopy(0)==0);
 assert(ac4_metal_wgstatehot_local_nocopy(2)==1);
 /* phase624: uavstagehot locals exact */
 assert(ac4_metal_uavstagehot_local_nocopy(1)==1);
 assert(ac4_metal_uavstagehot_local_nocopy(0)==0);
 assert(ac4_metal_uavstagehot_local_nocopy(2)==1);
 /* phase625: identstagehot locals exact */
 assert(ac4_metal_identstagehot_local_nocopy(1)==1);
 assert(ac4_metal_identstagehot_local_nocopy(0)==0);
 assert(ac4_metal_identstagehot_local_nocopy(2)==1);
 /* phase626: fnvhexhot locals exact */
 assert(ac4_metal_fnvhexhot_local_nocopy(1)==1);
 assert(ac4_metal_fnvhexhot_local_nocopy(0)==0);
 assert(ac4_metal_fnvhexhot_local_nocopy(2)==1);
 /* phase627: fnvdechot locals exact */
 assert(ac4_metal_fnvdechot_local_nocopy(1)==1);
 assert(ac4_metal_fnvdechot_local_nocopy(0)==0);
 assert(ac4_metal_fnvdechot_local_nocopy(2)==1);
 /* phase628: vdkeyhot locals exact */
 assert(ac4_metal_vdkeyhot_local_nocopy(1)==1);
 assert(ac4_metal_vdkeyhot_local_nocopy(0)==0);
 assert(ac4_metal_vdkeyhot_local_nocopy(2)==1);
 /* phase629: findlenhot locals exact */
 assert(ac4_metal_findlenhot_local_nocopy(1)==1);
 assert(ac4_metal_findlenhot_local_nocopy(0)==0);
 assert(ac4_metal_findlenhot_local_nocopy(2)==1);
 /* phase630: withinnhot locals exact */
 assert(ac4_metal_withinnhot_local_nocopy(1)==1);
 assert(ac4_metal_withinnhot_local_nocopy(0)==0);
 assert(ac4_metal_withinnhot_local_nocopy(2)==1);
 /* phase631: slotdispatchhot locals exact */
 assert(ac4_metal_slotdispatchhot_local_nocopy(1)==1);
 assert(ac4_metal_slotdispatchhot_local_nocopy(0)==0);
 assert(ac4_metal_slotdispatchhot_local_nocopy(2)==1);
 /* phase632: coloroutshot locals exact */
 assert(ac4_metal_coloroutshot_local_nocopy(1)==1);
 assert(ac4_metal_coloroutshot_local_nocopy(0)==0);
 assert(ac4_metal_coloroutshot_local_nocopy(2)==1);
 assert(ac4_metal_color_outputs("[[color(7)]] [[color(0)]]")==8); /*632*/
 assert(ac4_metal_color_outputs("[[color(2)]]")==3);
 /* phase633: manpathhot locals exact */
 assert(ac4_metal_manpathhot_local_nocopy(1)==1);
 assert(ac4_metal_manpathhot_local_nocopy(0)==0);
 assert(ac4_metal_manpathhot_local_nocopy(2)==1);
 /* phase634: sidecarhot locals exact */
 assert(ac4_metal_sidecarhot_local_nocopy(1)==1);
 assert(ac4_metal_sidecarhot_local_nocopy(0)==0);
 assert(ac4_metal_sidecarhot_local_nocopy(2)==1);
 { char b634[32];
   assert(ac4_metal_format_u32_nl(b634,0)==2&&!strcmp(b634,"0\n"));
   assert(ac4_metal_format_u32_nl(b634,32)==3&&!strcmp(b634,"32\n"));
   assert(ac4_metal_format_u32_nl(b634,4294967295u)==11&&
          !strcmp(b634,"4294967295\n")); }
 /* phase635: shprogfmthot locals exact */
 assert(ac4_metal_shprogfmthot_local_nocopy(1)==1);
 assert(ac4_metal_shprogfmthot_local_nocopy(0)==0);
 assert(ac4_metal_shprogfmthot_local_nocopy(2)==1);
 { char b635[192];
   ac4_metal_format_shader_progress(b635,0,0,0,0,0,0,0);
   assert(!strcmp(b635,"v82 ident=0 n=0 done=0 ok=0 "
          "fail=0 cs_ok=0 cs_fail=0\n"));
   ac4_metal_format_shader_progress(b635,0xdeadbeefull,
       14194,512,500,12,30,2);
   assert(!strcmp(b635,"v82 ident=deadbeef n=14194 "
          "done=512 ok=500 fail=12 cs_ok=30 cs_fail=2\n"));
   ac4_metal_format_shader_progress(b635,
       18446744073709551615ull,4294967295u,4294967295u,
       4294967295u,4294967295u,4294967295u,4294967295u);
   assert(!strcmp(b635,"v82 ident=ffffffffffffffff "
          "n=4294967295 done=4294967295 ok=4294967295 "
          "fail=4294967295 cs_ok=4294967295 "
          "cs_fail=4294967295\n")); }
 /* phase636: wgprogfmthot locals exact */
 assert(ac4_metal_wgprogfmthot_local_nocopy(1)==1);
 assert(ac4_metal_wgprogfmthot_local_nocopy(0)==0);
 assert(ac4_metal_wgprogfmthot_local_nocopy(2)==1);
 { char b636[96];
   ac4_metal_format_wg_progress(b636,0,0);
   assert(!strcmp(b636,"v116 tex_done=0 tex_total=0\n"));
   ac4_metal_format_wg_progress(b636,64,10279);
   assert(!strcmp(b636,
          "v116 tex_done=64 tex_total=10279\n"));
   ac4_metal_format_wg_progress(b636,4294967295u,
       4294967295u);
   assert(!strcmp(b636,"v116 tex_done=4294967295 "
          "tex_total=4294967295\n")); }
 /* phase637: wgidxfmthot locals exact */
 assert(ac4_metal_wgidxfmthot_local_nocopy(1)==1);
 assert(ac4_metal_wgidxfmthot_local_nocopy(0)==0);
 assert(ac4_metal_wgidxfmthot_local_nocopy(2)==1);
 { char b637[192]; int n637;
   n637=ac4_metal_wg_index_line(b637,(int)sizeof b637,
       0,0,0,0,0,0,0,0,0);
   assert(!strcmp(b637,"0 0 0 0x0 mips=0 slices=0 "
          "fmt=0 bytes=0\n"));
   assert(n637==(int)strlen(b637));
   n637=ac4_metal_wg_index_line(b637,(int)sizeof b637,
       10278,0xdeadbeefcafeull,0x123456789abcdef0ull,
       2048,1024,11,6,208,123456789ull);
   assert(!strcmp(b637,"10278 deadbeefcafe "
          "123456789abcdef0 2048x1024 mips=11 slices=6 "
          "fmt=208 bytes=123456789\n"));
   assert(n637==(int)strlen(b637));
   n637=ac4_metal_wg_index_line(b637,(int)sizeof b637,
       4294967295u,18446744073709551615ull,
       18446744073709551615ull,4294967295u,4294967295u,
       4294967295u,4294967295u,4294967295u,
       18446744073709551615ull);
   assert(!strcmp(b637,"4294967295 ffffffffffffffff "
          "ffffffffffffffff 4294967295x4294967295 "
          "mips=4294967295 slices=4294967295 "
          "fmt=4294967295 bytes=18446744073709551615\n"));
   assert(n637==(int)strlen(b637)&&n637<192);
   /* snprintf cap verdict: truncate + would-be length */
   { char t637[8]; int m637=ac4_metal_wg_index_line(
         t637,8,10278,0xdeadbeefcafeull,0,2048,1024,
         11,6,208,123456789ull);
     assert(!strcmp(t637,"10278 d"));
     assert(m637>8); } }
 /* phase638: entrynamehot locals exact */
 assert(ac4_metal_entrynamehot_local_nocopy(1)==1);
 assert(ac4_metal_entrynamehot_local_nocopy(0)==0);
 assert(ac4_metal_entrynamehot_local_nocopy(2)==1);
 { char b638[16]; int n638;
   n638=ac4_metal_format_entry_name(b638,"vs","00000000");
   assert(n638==15&&!strcmp(b638,"ac4_vs_00000000"));
   n638=ac4_metal_format_entry_name(b638,"ps","deadbeef");
   assert(n638==15&&!strcmp(b638,"ac4_ps_deadbeef"));
   n638=ac4_metal_format_entry_name(b638,"cs","ffffffff");
   assert(n638==15&&!strcmp(b638,"ac4_cs_ffffffff")); }
 /* phase639: candpathhot locals exact */
 assert(ac4_metal_candpathhot_local_nocopy(1)==1);
 assert(ac4_metal_candpathhot_local_nocopy(0)==0);
 assert(ac4_metal_candpathhot_local_nocopy(2)==1);
 { char b639[32]; int n639;
   n639=ac4_metal_candidate_suffix(b639,0,"deadbeef",
       "3735928559",10,"vs");
   assert(n639==15&&!strcmp(b639,"deadbeef_vs.msl"));
   n639=ac4_metal_candidate_suffix(b639,1,"deadbeef",
       "3735928559",10,"ps");
   assert(n639==17&&!strcmp(b639,"3735928559_ps.msl"));
   n639=ac4_metal_candidate_suffix(b639,2,"00000001",
       "1",1,"cs");
   assert(n639==15&&!strcmp(b639,"cs_00000001.msl"));
   n639=ac4_metal_candidate_suffix(b639,3,"00000000",
       "0",1,"vs");
   assert(n639==12&&!strcmp(b639,"00000000.msl")); }
 /* phase640: readstathot locals exact */
 assert(ac4_metal_readstathot_local_nocopy(1)==1);
 assert(ac4_metal_readstathot_local_nocopy(0)==0);
 assert(ac4_metal_readstathot_local_nocopy(2)==1);
 assert(ac4_metal_readfile_size_verdict(1,12345)==12345);
 assert(ac4_metal_readfile_size_verdict(1,0)==0);
 assert(ac4_metal_readfile_size_verdict(1,-5)==0);
 assert(ac4_metal_readfile_size_verdict(0,12345)==-1);
 assert(ac4_metal_readfile_size_verdict(0,0)==-1);
 /* phase641: wgprogparsehot locals exact */
 assert(ac4_metal_wgprogparsehot_local_nocopy(1)==1);
 assert(ac4_metal_wgprogparsehot_local_nocopy(0)==0);
 assert(ac4_metal_wgprogparsehot_local_nocopy(2)==1);
 { uint32_t d641=0,t641=0;
   assert(ac4_metal_parse_wg_progress(
     "v116 tex_done=64 tex_total=10279",&d641,&t641)==2);
   assert(d641==64&&t641==10279);
   assert(ac4_metal_parse_wg_progress(
     "v116 tex_done=0 tex_total=0",&d641,&t641)==2);
   assert(d641==0&&t641==0);
   assert(ac4_metal_parse_wg_progress(
     "v116 tex_done=x tex_total=1",&d641,&t641)==0);
   assert(ac4_metal_parse_wg_progress(
     "v116 tex_done=5",&d641,&t641)==1);
   assert(ac4_metal_parse_wg_progress(
     "v116 tex_done= 5  tex_total= 9",&d641,&t641)==2);
   assert(d641==5&&t641==9);
   assert(ac4_metal_parse_wg_progress(
     "v116 tex_done=-1 tex_total=4294967295",
     &d641,&t641)==2);
   assert(d641==4294967295u&&t641==4294967295u); }
 /* phase642: shprogparsehot locals exact */
 assert(ac4_metal_shprogparsehot_local_nocopy(1)==1);
 assert(ac4_metal_shprogparsehot_local_nocopy(0)==0);
 assert(ac4_metal_shprogparsehot_local_nocopy(2)==1);
 { unsigned long long id642=0;
   uint32_t a642=0,b642=0,c642=0,d642=0,e642=0,f642=0;
   assert(ac4_metal_parse_shader_progress(
     "v82 ident=1a2b n=14194 done=512 ok=500 fail=12 "
     "cs_ok=30 cs_fail=1",&id642,&a642,&b642,&c642,
     &d642,&e642,&f642)==7);
   assert(id642==0x1a2bull&&a642==14194&&b642==512&&
     c642==500&&d642==12&&e642==30&&f642==1);
   assert(ac4_metal_parse_shader_progress(
     "v82 ident=0XFF n=1 done=1 ok=1 fail=0 cs_ok=0 "
     "cs_fail=0",&id642,&a642,&b642,&c642,&d642,
     &e642,&f642)==7);
   assert(id642==255ull);
   assert(ac4_metal_parse_shader_progress(
     "v82 ident=ff n=10 done=3",&id642,&a642,&b642,
     &c642,&d642,&e642,&f642)==3);
   assert(ac4_metal_parse_shader_progress(
     "v82 ident=zz n=1",&id642,&a642,&b642,&c642,
     &d642,&e642,&f642)==0);
   assert(ac4_metal_parse_shader_progress(
     "v83 ident=ff n=1 done=1 ok=1 fail=0 cs_ok=0 "
     "cs_fail=0",&id642,&a642,&b642,&c642,&d642,
     &e642,&f642)==0); }
 /* phase643: srclocalshot locals exact */
 assert(ac4_metal_srclocalshot_local_nocopy(1)==1);
 assert(ac4_metal_srclocalshot_local_nocopy(0)==0);
 assert(ac4_metal_srclocalshot_local_nocopy(2)==1);
 /* phase644: entrycstrhot locals exact */
 assert(ac4_metal_entrycstrhot_local_nocopy(1)==1);
 assert(ac4_metal_entrycstrhot_local_nocopy(0)==0);
 assert(ac4_metal_entrycstrhot_local_nocopy(2)==1);
 /* phase645: phmslhot locals exact */
 assert(ac4_metal_phmslhot_local_nocopy(1)==1);
 assert(ac4_metal_phmslhot_local_nocopy(0)==0);
 assert(ac4_metal_phmslhot_local_nocopy(2)==1);
 /* phase646: stagenamehot locals exact */
 assert(ac4_metal_stage_from_2name("vs")==AC4_STAGE_VS);
 assert(ac4_metal_stage_from_2name("ps")==AC4_STAGE_PS);
 assert(ac4_metal_stage_from_2name("cs")==AC4_STAGE_CS);
 assert(ac4_metal_stage_from_2name("gs")==-1);
 assert(ac4_metal_stage_from_2name("vsx")==-1);
 assert(ac4_metal_stage_from_2name("")==-1);
 assert(ac4_metal_stagenamehot_local_nocopy(1)==1);
 assert(ac4_metal_stagenamehot_local_nocopy(0)==0);
 assert(ac4_metal_stagenamehot_local_nocopy(2)==1);
 /* phase647: identlenhot locals exact */
 { size_t ln647=99; uint64_t id647=ac4_metal_ident_fold_name(1469598103934665603ull,"abc_vs.msl",&ln647);
   assert(ln647==10); uint64_t ref647=1469598103934665603ull;
   for(const char *p647="abc_vs.msl";*p647;p647++){ref647^=(uint8_t)*p647;ref647*=1099511628211ull;}
   assert(id647==ref647); }
 { size_t ln647=99; assert(ac4_metal_ident_fold_name(42,"",&ln647)==42&&ln647==0); }
 assert(ac4_metal_ident_fold_name(7,"x",NULL)!=7);
 assert(ac4_metal_identlenhot_local_nocopy(1)==1);
 assert(ac4_metal_identlenhot_local_nocopy(0)==0);
 assert(ac4_metal_identlenhot_local_nocopy(2)==1);
 /* phase648: entrynshot locals exact */
 assert(ac4_metal_entrynshot_local_nocopy(1)==1);
 assert(ac4_metal_entrynshot_local_nocopy(0)==0);
 assert(ac4_metal_entrynshot_local_nocopy(2)==1);
 /* phase649: pipekeyhot locals exact */
 assert(ac4_metal_pipekeyhot_local_nocopy(1)==1);
 assert(ac4_metal_pipekeyhot_local_nocopy(0)==0);
 assert(ac4_metal_pipekeyhot_local_nocopy(2)==1);
 /* phase650: evictbatchhot locals exact */
 assert(ac4_metal_evictbatchhot_local_nocopy(1)==1);
 assert(ac4_metal_evictbatchhot_local_nocopy(0)==0);
 assert(ac4_metal_evictbatchhot_local_nocopy(2)==1);
 /* phase651: recloadkeyhot locals exact */
 assert(ac4_metal_recloadkeyhot_local_nocopy(1)==1);
 assert(ac4_metal_recloadkeyhot_local_nocopy(0)==0);
 assert(ac4_metal_recloadkeyhot_local_nocopy(2)==1);
 /* phase652: statstop4hot locals exact */
 assert(ac4_metal_statstop4hot_local_nocopy(1)==1);
 assert(ac4_metal_statstop4hot_local_nocopy(0)==0);
 assert(ac4_metal_statstop4hot_local_nocopy(2)==1);
 /* phase653: census2isplit locals exact */
 assert(ac4_metal_census2isplit_local_nocopy(1)==1);
 assert(ac4_metal_census2isplit_local_nocopy(0)==0);
 assert(ac4_metal_census2isplit_local_nocopy(2)==1);
 /* phase654: census2jarghot exact */
 assert(ac4_metal_census2jarghot_local_nocopy(1)==1);
 assert(ac4_metal_census2jarghot_local_nocopy(0)==0);
 assert(ac4_metal_census2jarghot_local_nocopy(2)==1);
 /* phase655: ovfcompacthot exact */
 assert(ac4_metal_ovf_chunk_keep(5,10,5)==0);
 assert(ac4_metal_ovf_chunk_keep(10,10,99)==1);
 assert(ac4_metal_ovf_chunk_keep(5,10,4)==1);
 assert(ac4_metal_ovfcompacthot_local_nocopy(1)==1);
 /* phase656: framepcthot exact */
 { uint32_t a=9,b=9; ac4_metal_frame_order_idx(120,&a,&b); assert(a==60&&b==114); }
 { uint32_t a=9,b=9; ac4_metal_frame_order_idx(1,&a,&b); assert(a==0&&b==0); }
 { uint32_t a=9,b=9; ac4_metal_frame_order_idx(20,&a,&b); assert(a==10&&b==19); }
 assert(ac4_metal_framepcthot_local_nocopy(1)==1);
 /* phase657: metavecskiphot exact */
 assert(ac4_metal_meta_vec_assign_needed(1,1)==1);
 assert(ac4_metal_meta_vec_assign_needed(0,1)==0);
 assert(ac4_metal_meta_vec_assign_needed(0,0)==1);
 assert(ac4_metal_metavecskiphot_local_nocopy(1)==1);
 /* phase658: clearkeyvechot exact */
 assert(ac4_metal_clear_keys_cap(3,7)==7);
 assert(ac4_metal_clear_keys_cap(9,2)==9);
 assert(ac4_metal_clear_keys_cap(0,0)==0);
 assert(ac4_metal_clearkeyvechot_local_nocopy(1)==1);
 /* phase659: faultkeyfillhot exact */
 assert(ac4_metal_fault_same_key(7,7,1)==1);
 assert(ac4_metal_fault_same_key(7,8,1)==0);
 assert(ac4_metal_fault_same_key(0,0,1)==0);
 assert(ac4_metal_faultkeyfillhot_local_nocopy(1)==1);
 /* phase660: prestexhot exact */
 assert(ac4_metal_pres_swap_authoritative(1,1)==1);
 assert(ac4_metal_pres_swap_authoritative(1,0)==0);
 assert(ac4_metal_pres_swap_authoritative(0,1)==0);
 assert(ac4_metal_prestexhot_local_nocopy(1)==1);
 /* phase661: presspendhot exact */
 assert(ac4_metal_press_staging_free(1,1)==1);
 assert(ac4_metal_press_staging_free(0,0)==1);
 assert(ac4_metal_press_staging_free(0,1)==0);
 assert(ac4_metal_presspendhot_local_nocopy(1)==1);
 /* phase662: vbwordsbulkhot exact */
 assert(ac4_metal_vb_words_bulk(2)==1);
 assert(ac4_metal_vb_words_bulk(1)==0);
 assert(ac4_metal_vb_words_bulk(0)==0);
 assert(ac4_metal_vbwordsbulkhot_local_nocopy(1)==1);
 /* phase663: rtpadresizehot exact */
 assert(ac4_metal_rt_pad_count(0)==8);
 assert(ac4_metal_rt_pad_count(3)==5);
 assert(ac4_metal_rt_pad_count(8)==0);
 assert(ac4_metal_rtpadresizehot_local_nocopy(1)==1);
 /* phase664: rtuavbulkhot exact */
 assert(ac4_metal_rtuav_hs_total(0)==9);
 assert(ac4_metal_rtuav_hs_total(4)==13);
 assert(ac4_metal_rtuav_hs_total(100)==73);
 assert(ac4_metal_rtuavbulkhot_local_nocopy(1)==1);
 /* phase665: framepctskiphot exact */
 assert(ac4_metal_frame_p50_nth_needed(0,0)==0);
 assert(ac4_metal_frame_p50_nth_needed(10,19)==1);
 assert(ac4_metal_frame_p50_nth_needed(5,5)==0);
 assert(ac4_metal_framepctskiphot_local_nocopy(1)==1);
 /* phase666: dclearnorderhot exact */
 assert(ac4_metal_dc_learn_new(0,0)==1);
 assert(ac4_metal_dc_learn_new(1,0)==0);
 assert(ac4_metal_dc_learn_new(0,1)==0);
 assert(ac4_metal_dc_learn_new(1,1)==0);
 assert(ac4_metal_dclearnorderhot_local_nocopy(1)==1);
 /* phase667: frameheadhot exact */
 assert(ac4_metal_frame_head_next(0)==1);
 assert(ac4_metal_frame_head_next(118)==119);
 assert(ac4_metal_frame_head_next(119)==0);
 assert(ac4_metal_frameheadhot_local_nocopy(1)==1);
 /* phase668: submipmodhot exact */
 assert(ac4_metal_sub_mip_kept(0,0)==1);
 assert(ac4_metal_sub_mip_kept(0,1)==0);
 assert(ac4_metal_sub_mip_kept(3,3)==1);
 assert(ac4_metal_sub_mip_kept(2,3)==0);
 assert(ac4_metal_submipmodhot_local_nocopy(1)==1);
 /* phase669: framep95maxhot exact */
 assert(ac4_metal_frame_p95_is_max(0,1)==1);
 assert(ac4_metal_frame_p95_is_max(19,20)==1);
 assert(ac4_metal_frame_p95_is_max(19,21)==0);
 assert(ac4_metal_frame_p95_is_max(0,120)==0);
 assert(ac4_metal_framep95maxhot_local_nocopy(1)==1);
 /* phase670: clearanybreakhot exact */
 assert(ac4_metal_clear_any_scan_needed(0,0,3)==1);
 assert(ac4_metal_clear_any_scan_needed(1,1,3)==0);
 assert(ac4_metal_clear_any_scan_needed(0,3,3)==0);
 assert(ac4_metal_clearanybreakhot_local_nocopy(1)==1);
 /* phase671: ibscanhot exact */
 assert(ac4_metal_ib_scan_is16(2)==1);
 assert(ac4_metal_ib_scan_is16(4)==0);
 assert(ac4_metal_ib_scan_is16(0)==0);
 assert(ac4_metal_ibscanhot_local_nocopy(1)==1);
 /* phase672: greyfillhot exact */
 assert(ac4_metal_grey_fill_total(0)==0);
 assert(ac4_metal_grey_fill_total(31)==16);
 assert(ac4_metal_grey_fill_total(1048576)==1048576);
 assert(ac4_metal_greyfillhot_local_nocopy(1)==1);
 /* phase673: effclrcounthot exact */
 assert(ac4_metal_eff_clear_count_needed(0)==1);
 assert(ac4_metal_eff_clear_count_needed(1)==0);
 assert(ac4_metal_eff_clear_count_needed(2)==0);
 assert(ac4_metal_effclrcounthot_local_nocopy(1)==1);
 /* phase674: pipefailhot exact */
 assert(ac4_metal_pipe_failed_maybe(1)==0);
 assert(ac4_metal_pipe_failed_maybe(0)==1);
 assert(ac4_metal_pipe_failed_maybe(2)==0);
 assert(ac4_metal_pipefailhot_local_nocopy(1)==1);
 /* phase675: fncachehot exact */
 assert(ac4_metal_fn_cache_maybe(1)==0);
 assert(ac4_metal_fn_cache_maybe(0)==1);
 assert(ac4_metal_fn_cache_maybe(2)==0);
 assert(ac4_metal_fncachehot_local_nocopy(1)==1);
 /* phase676: dcvhot exact */
 assert(ac4_metal_dc_set_maybe(1)==0);
 assert(ac4_metal_dc_set_maybe(0)==1);
 assert(ac4_metal_dc_set_maybe(2)==0);
 assert(ac4_metal_dcvhot_local_nocopy(1)==1);
 /* phase677: reccounthot exact */
 assert(ac4_metal_recipe_hash_maybe(1)==0);
 assert(ac4_metal_recipe_hash_maybe(0)==1);
 assert(ac4_metal_recipe_hash_maybe(2)==0);
 assert(ac4_metal_reccounthot_local_nocopy(1)==1);
 /* phase678: vdinststephot exact */
 assert(ac4_metal_vd_inst_step_rate(0)==1);
 assert(ac4_metal_vd_inst_step_rate(1)==1);
 assert(ac4_metal_vd_inst_step_rate(7)==7);
 assert(ac4_metal_vdinststephot_local_nocopy(1)==1);
 /* phase679: stripscanhot exact */
 assert(ac4_metal_strip_cut_value(2)==0xffffu);
 assert(ac4_metal_strip_cut_value(4)==0xffffffffu);
 assert(ac4_metal_strip_cut_value(0)==0xffffffffu);
 assert(ac4_metal_stripscanhot_local_nocopy(1)==1);
 /* phase680: vdkeymovehot exact */
 assert(ac4_metal_vd_cache_insert_ok(0)==1);
 assert(ac4_metal_vd_cache_insert_ok(8191)==1);
 assert(ac4_metal_vd_cache_insert_ok(8192)==0);
 assert(ac4_metal_vdkeymovehot_local_nocopy(1)==1);
 /* phase681: ibspaninserthot exact */
 assert(ac4_metal_ib_span_cache_clear(0)==0);
 assert(ac4_metal_ib_span_cache_clear(16384)==0);
 assert(ac4_metal_ib_span_cache_clear(16385)==1);
 assert(ac4_metal_ibspaninserthot_local_nocopy(1)==1);
 /* phase682: ctxinserthot exact */
 assert(ac4_metal_ctx_found(0)==0);
 assert(ac4_metal_ctx_found(1)==1);
 assert(ac4_metal_ctx_found(7)==1);
 assert(ac4_metal_ctxinserthot_local_nocopy(1)==1);
 /* phase683: listinserthot exact */
 assert(ac4_metal_def_finish_immediate(0)==1);
 assert(ac4_metal_def_finish_immediate(1)==0);
 assert(ac4_metal_def_finish_immediate(7)==0);
 assert(ac4_metal_listinserthot_local_nocopy(1)==1);
 /* phase684: progmodhot exact */
 assert(ac4_metal_counter_due_pow2(0,31)==1);
 assert(ac4_metal_counter_due_pow2(32,31)==1);
 assert(ac4_metal_counter_due_pow2(33,31)==0);
 assert(ac4_metal_counter_due_pow2(16,15)==1);
 assert(ac4_metal_counter_due_pow2(17,15)==0);
 assert(ac4_metal_progmodhot_local_nocopy(1)==1);
 /* phase685: identpathhot exact */
 assert(ac4_metal_manifest_suffix_len()==20);
 assert(ac4_metal_manifest_suffix_len()==strlen("/shader_manifest.txt"));
 assert(ac4_metal_identpathhot_local_nocopy(1)==1);
 assert(ac4_metal_identpathhot_local_nocopy(0)==0);
 /* phase686: pipeinserthot exact */
 assert(ac4_metal_pipe_live_cap(0)==4096u);
 assert(ac4_metal_pipe_live_cap(4096)==4096u);
 assert(ac4_metal_pipe_live_cap(8192)==8192u);
 assert(ac4_metal_pipeinserthot_local_nocopy(1)==1);
 /* phase687: pendmapinserthot exact */
 assert(ac4_metal_map_stage_too_large(0)==0);
 assert(ac4_metal_map_stage_too_large(256ull<<20)==0);
 assert(ac4_metal_map_stage_too_large((256ull<<20)+1)==1);
 assert(ac4_metal_pendmapinserthot_local_nocopy(1)==1);
 /* phase688: aliasinserthot exact */
 assert(ac4_metal_alias_ok(0,1)==0);
 assert(ac4_metal_alias_ok(1,1)==0);
 assert(ac4_metal_alias_ok(1,2)==1);
 assert(ac4_metal_aliasinserthot_local_nocopy(1)==1);
 /* phase689: streakresethot exact */
 assert(ac4_metal_dc_sig_ok(0)==0);
 assert(ac4_metal_dc_sig_ok(1)==1);
 assert(ac4_metal_dc_sig_ok(8192)==1);
 assert(ac4_metal_streakresethot_local_nocopy(1)==1);
 /* phase694: clrrtvinserthot exact */
 assert(ac4_metal_clear_rtv_key_present(0)==0);
 assert(ac4_metal_clear_rtv_key_present(1)==1);
 assert(ac4_metal_clear_rtv_key_present(8192)==1);
 assert(ac4_metal_clrrtvinserthot_local_nocopy(1)==1);
 /* phase691: clrdsvinserthot exact */
 assert(ac4_metal_clear_dsv_key_present(0)==0);
 assert(ac4_metal_clear_dsv_key_present(1)==1);
 assert(ac4_metal_clear_dsv_key_present(8192)==1);
 assert(ac4_metal_clrdsvinserthot_local_nocopy(1)==1);
 /* phase692: blendinserthot exact */
 assert(ac4_metal_blend_state_kind_ok(0)==1);
 assert(ac4_metal_blend_state_kind_ok(1)==0);
 assert(ac4_metal_blend_state_kind_ok(3)==0);
 assert(ac4_metal_blendinserthot_local_nocopy(1)==1);
 /* phase693: storeemplacehot exact */
 assert(ac4_metal_store_track_key_ok(0,0)==0);
 assert(ac4_metal_store_track_key_ok(4096,0)==1);
 assert(ac4_metal_store_track_key_ok(4096,1)==1);
 assert(ac4_metal_store_track_key_ok(4096,2)==0);
 assert(ac4_metal_storeemplacehot_local_nocopy(1)==1);
 /* phase694: census2jsplit exact */
 assert(ac4_metal_census2jsplit_local_nocopy(1)==1);
 assert(ac4_metal_census2jsplit_local_nocopy(0)==0);
 assert(ac4_metal_census2jsplit_local_nocopy(2)==1);
 /* phase695: dclearncounthot exact */
 assert(ac4_metal_dc_learn_count_needed(1)==0);
 assert(ac4_metal_dc_learn_count_needed(0)==1);
 assert(ac4_metal_dclearncounthot_local_nocopy(1)==1);
 assert(ac4_metal_dclearncounthot_local_nocopy(0)==0);
 /* phase696: ovfmovehot exact */
 assert(ac4_metal_ovf_chunk_ok(0)==0);
 assert(ac4_metal_ovf_chunk_ok(2097152)==1);
 assert(ac4_metal_ovfmovehot_local_nocopy(1)==1);
 assert(ac4_metal_ovfmovehot_local_nocopy(0)==0);
 /* phase697: cbdonehot exact */
 assert(ac4_metal_cb_done_ahead_maybe(1)==0);
 assert(ac4_metal_cb_done_ahead_maybe(0)==1);
 assert(ac4_metal_cbdonehot_local_nocopy(1)==1);
 assert(ac4_metal_cbdonehot_local_nocopy(0)==0);
 /* phase698: streakinchot exact */
 assert(ac4_metal_streak_next(0)==1);
 assert(ac4_metal_streak_next(1)==2);
 assert(ac4_metal_streakinchot_local_nocopy(1)==1);
 assert(ac4_metal_streakinchot_local_nocopy(0)==0);
 /* phase699: dcerasehot exact */
 assert(ac4_metal_dc_erase_maybe(1)==0);
 assert(ac4_metal_dc_erase_maybe(0)==1);
 assert(ac4_metal_dcerasehot_local_nocopy(1)==1);
 assert(ac4_metal_dcerasehot_local_nocopy(0)==0);
 /* phase700: clrfindhot exact */
 assert(ac4_metal_clear_find_maybe(1)==0);
 assert(ac4_metal_clear_find_maybe(0)==1);
 assert(ac4_metal_clrfindhot_local_nocopy(1)==1);
 assert(ac4_metal_clrfindhot_local_nocopy(0)==0);
 /* phase701: fnfindhot exact */
 assert(ac4_metal_fn_find_maybe(1)==0);
 assert(ac4_metal_fn_find_maybe(0)==1);
 assert(ac4_metal_fnfindhot_local_nocopy(1)==1);
 assert(ac4_metal_fnfindhot_local_nocopy(0)==0);
 /* phase702: vtxfindhot exact */
 assert(ac4_metal_vtx_find_maybe(1)==0);
 assert(ac4_metal_vtx_find_maybe(0)==1);
 assert(ac4_metal_vtxfindhot_local_nocopy(1)==1);
 assert(ac4_metal_vtxfindhot_local_nocopy(0)==0);
 /* phase703: dcerasefixhot exact */
 assert(ac4_metal_dc_erase_fix_maybe(1)==0);
 assert(ac4_metal_dc_erase_fix_maybe(0)==1);
 assert(ac4_metal_dcerasefixhot_local_nocopy(1)==1);
 assert(ac4_metal_dcerasefixhot_local_nocopy(0)==0);
 /* phase704: pipefindhot exact */
 assert(ac4_metal_pipe_find_maybe(1)==0);
 assert(ac4_metal_pipe_find_maybe(0)==1);
 assert(ac4_metal_pipefindhot_local_nocopy(1)==1);
 assert(ac4_metal_pipefindhot_local_nocopy(0)==0);
 /* phase705: metafindhot exact */
 assert(ac4_metal_meta_find_maybe(1)==0);
 assert(ac4_metal_meta_find_maybe(0)==1);
 assert(ac4_metal_metafindhot_local_nocopy(1)==1);
 assert(ac4_metal_metafindhot_local_nocopy(0)==0);
 /* phase706: resfindhot exact */
 assert(ac4_metal_res_find_maybe(1)==0);
 assert(ac4_metal_res_find_maybe(0)==1);
 assert(ac4_metal_resfindhot_local_nocopy(1)==1);
 assert(ac4_metal_resfindhot_local_nocopy(0)==0);
 /* phase707: wgfindhot exact */
 assert(ac4_metal_wg_find_maybe(1)==0);
 assert(ac4_metal_wg_find_maybe(0)==1);
 assert(ac4_metal_wgfindhot_local_nocopy(1)==1);
 assert(ac4_metal_wgfindhot_local_nocopy(0)==0);
 /* phase708: pendfindhot exact */
 assert(ac4_metal_pend_find_maybe(1)==0);
 assert(ac4_metal_pend_find_maybe(0)==1);
 assert(ac4_metal_pendfindhot_local_nocopy(1)==1);
 assert(ac4_metal_pendfindhot_local_nocopy(0)==0);
 /* phase709: ibspanfindhot exact */
 assert(ac4_metal_ibspan_find_maybe(1)==0);
 assert(ac4_metal_ibspan_find_maybe(0)==1);
 assert(ac4_metal_ibspanfindhot_local_nocopy(1)==1);
 assert(ac4_metal_ibspanfindhot_local_nocopy(0)==0);
 /* phase710: listfindhot exact */
 assert(ac4_metal_list_find_maybe(1)==0);
 assert(ac4_metal_list_find_maybe(0)==1);
 assert(ac4_metal_listfindhot_local_nocopy(1)==1);
 assert(ac4_metal_listfindhot_local_nocopy(0)==0);
 /* phase711: fnbyfnvfindhot exact */
 assert(ac4_metal_fn_by_fnv_find_maybe(1)==0);
 assert(ac4_metal_fn_by_fnv_find_maybe(0)==1);
 assert(ac4_metal_fnbyfnvfindhot_local_nocopy(1)==1);
 assert(ac4_metal_fnbyfnvfindhot_local_nocopy(0)==0);
 /* phase712: blendfindhot exact */
 assert(ac4_metal_blend_find_maybe(1)==0);
 assert(ac4_metal_blend_find_maybe(0)==1);
 assert(ac4_metal_blendfindhot_local_nocopy(1)==1);
 assert(ac4_metal_blendfindhot_local_nocopy(0)==0);
 /* phase713: placefindhot exact */
 assert(ac4_metal_place_find_maybe(1)==0);
 assert(ac4_metal_place_find_maybe(0)==1);
 assert(ac4_metal_placefindhot_local_nocopy(1)==1);
 assert(ac4_metal_placefindhot_local_nocopy(0)==0);
 /* phase714: wgfind2hot exact */
 assert(ac4_metal_wg2_find_maybe(1)==0);
 assert(ac4_metal_wg2_find_maybe(0)==1);
 assert(ac4_metal_wgfind2hot_local_nocopy(1)==1);
 assert(ac4_metal_wgfind2hot_local_nocopy(0)==0);
 /* phase715: relerasehot exact */
 assert(ac4_metal_rel_erase_maybe(1)==0);
 assert(ac4_metal_rel_erase_maybe(0)==1);
 assert(ac4_metal_relerasehot_local_nocopy(1)==1);
 assert(ac4_metal_relerasehot_local_nocopy(0)==0);
 /* phase716: clrflusherasehot exact */
 assert(ac4_metal_clrflush_erase_maybe(1)==0);
 assert(ac4_metal_clrflush_erase_maybe(0)==1);
 assert(ac4_metal_clrflusherasehot_local_nocopy(1)==1);
 assert(ac4_metal_clrflusherasehot_local_nocopy(0)==0);
 /* phase717: slotclearhot exact */
 assert(ac4_metal_slot_clear_maybe(1)==0);
 assert(ac4_metal_slot_clear_maybe(0)==1);
 assert(ac4_metal_slotclearhot_local_nocopy(1)==1);
 assert(ac4_metal_slotclearhot_local_nocopy(0)==0);
 /* phase718: census2ksplit exact */
 assert(ac4_metal_census2ksplit_local_nocopy(1)==1);
 assert(ac4_metal_census2ksplit_local_nocopy(0)==0);
 assert(ac4_metal_census2ksplit_local_nocopy(2)==1);
 /* phase719: trackfindhot exact */
 assert(ac4_metal_track_find_maybe(1)==0);
 assert(ac4_metal_track_find_maybe(0)==1);
 assert(ac4_metal_trackfindhot_local_nocopy(1)==1);
 assert(ac4_metal_trackfindhot_local_nocopy(0)==0);
 /* phase720: clrkeyclearhot exact */
 assert(ac4_metal_clrkey_clear_maybe(1)==0);
 assert(ac4_metal_clrkey_clear_maybe(0)==1);
 assert(ac4_metal_clrkeyclearhot_local_nocopy(1)==1);
 assert(ac4_metal_clrkeyclearhot_local_nocopy(0)==0);
 /* phase721: ctxlogclearhot exact */
 assert(ac4_metal_ctxlog_clear_maybe(1)==0);
 assert(ac4_metal_ctxlog_clear_maybe(0)==1);
 assert(ac4_metal_ctxlogclearhot_local_nocopy(1)==1);
 assert(ac4_metal_ctxlogclearhot_local_nocopy(0)==0);
 /* phase722: tgfindhot exact */
 assert(ac4_metal_tgfindhot_maybe(1)==0);
 assert(ac4_metal_tgfindhot_maybe(0)==1);
 assert(ac4_metal_tgfindhot_local_nocopy(1)==1);
 assert(ac4_metal_tgfindhot_local_nocopy(0)==0);
 /* phase723: identpclearhot exact */
 assert(ac4_metal_identpclearhot_maybe(1)==0);
 assert(ac4_metal_identpclearhot_maybe(0)==1);
 assert(ac4_metal_identpclearhot_local_nocopy(1)==1);
 assert(ac4_metal_identpclearhot_local_nocopy(0)==0);
 /* phase724: candpclearhot exact */
 assert(ac4_metal_candpclearhot_maybe(1)==0);
 assert(ac4_metal_candpclearhot_maybe(0)==1);
 assert(ac4_metal_candpclearhot_local_nocopy(1)==1);
 assert(ac4_metal_candpclearhot_local_nocopy(0)==0);
 /* phase725: shutclearhot exact */
 assert(ac4_metal_shutclearhot_maybe(1)==0);
 assert(ac4_metal_shutclearhot_maybe(0)==1);
 assert(ac4_metal_shutclearhot_local_nocopy(1)==1);
 assert(ac4_metal_shutclearhot_local_nocopy(0)==0);
 /* phase726: dcclearhot exact */
 assert(ac4_metal_dcclearhot_maybe(1)==0);
 assert(ac4_metal_dcclearhot_maybe(0)==1);
 assert(ac4_metal_dcclearhot_local_nocopy(1)==1);
 assert(ac4_metal_dcclearhot_local_nocopy(0)==0);
 /* phase727: pressfnclearhot exact */
 assert(ac4_metal_pressfnclearhot_maybe(1)==0);
 assert(ac4_metal_pressfnclearhot_maybe(0)==1);
 assert(ac4_metal_pressfnclearhot_local_nocopy(1)==1);
 assert(ac4_metal_pressfnclearhot_local_nocopy(0)==0);
 /* phase728: bakedirclrhot exact */
 assert(ac4_metal_bakedirclrhot_maybe(1)==0);
 assert(ac4_metal_bakedirclrhot_maybe(0)==1);
 assert(ac4_metal_bakedirclrhot_local_nocopy(1)==1);
 assert(ac4_metal_bakedirclrhot_local_nocopy(0)==0);
 /* phase729: readresizehot exact */
 assert(ac4_metal_readresizehot_maybe(5,5)==0);
 assert(ac4_metal_readresizehot_maybe(5,3)==1);
 assert(ac4_metal_readresizehot_local_nocopy(1)==1);
 assert(ac4_metal_readresizehot_local_nocopy(0)==0);
 /* phase730: clruavwordshot exact */
 assert(ac4_metal_clruavwordshot_maybe(1)==1);
 assert(ac4_metal_clruavwordshot_maybe(0)==0);
 assert(ac4_metal_clruavwordshot_local_nocopy(1)==1);
 assert(ac4_metal_clruavwordshot_local_nocopy(0)==0);
 /* phase731: mapstagehot exact */
 assert(ac4_metal_mapstagehot_maybe(1)==1);
 assert(ac4_metal_mapstagehot_maybe(0)==0);
 assert(ac4_metal_mapstagehot_local_nocopy(1)==1);
 assert(ac4_metal_mapstagehot_local_nocopy(0)==0);
 /* phase732: statewordshot exact */
 assert(ac4_metal_statewordshot_maybe(1)==1);
 assert(ac4_metal_statewordshot_maybe(0)==0);
 assert(ac4_metal_statewordshot_local_nocopy(1)==1);
 assert(ac4_metal_statewordshot_local_nocopy(0)==0);
 /* phase733: elemshot exact */
 assert(ac4_metal_elemshot_maybe(1)==1);
 assert(ac4_metal_elemshot_maybe(0)==0);
 assert(ac4_metal_elemshot_local_nocopy(1)==1);
 assert(ac4_metal_elemshot_local_nocopy(0)==0);
 /* phase734: cmdhshot exact */
 assert(ac4_metal_cmdhshot_maybe(1)==1);
 assert(ac4_metal_cmdhshot_maybe(0)==0);
 assert(ac4_metal_cmdhshot_local_nocopy(1)==1);
 assert(ac4_metal_cmdhshot_local_nocopy(0)==0);
 /* phase735: csprevcpyhot exact */
 assert(ac4_metal_csprevcpyhot_maybe(1)==1);
 assert(ac4_metal_csprevcpyhot_maybe(0)==0);
 assert(ac4_metal_csprevcpyhot_local_nocopy(1)==1);
 assert(ac4_metal_csprevcpyhot_local_nocopy(0)==0);
 /* phase736: recipereadhot exact */
 assert(ac4_metal_recipereadhot_maybe(5,3)==1);
 assert(ac4_metal_recipereadhot_maybe(5,5)==0);
 assert(ac4_metal_recipereadhot_local_nocopy(1)==1);
 assert(ac4_metal_recipereadhot_local_nocopy(0)==0);
 /* phase737: vbwordshot exact */
 assert(ac4_metal_vbwordshot_maybe(1)==1);
 assert(ac4_metal_vbwordshot_maybe(0)==0);
 assert(ac4_metal_vbwordshot_local_nocopy(1)==1);
 assert(ac4_metal_vbwordshot_local_nocopy(0)==0);
 /* phase738: rtuavhshot exact */
 assert(ac4_metal_rtuavhshot_maybe(1)==1);
 assert(ac4_metal_rtuavhshot_maybe(0)==0);
 assert(ac4_metal_rtuavhshot_local_nocopy(1)==1);
 assert(ac4_metal_rtuavhshot_local_nocopy(0)==0);
 /* phase739: ovfresizehot exact */
 assert(ac4_metal_ovfresizehot_maybe(1)==1);
 assert(ac4_metal_ovfresizehot_maybe(0)==0);
 assert(ac4_metal_ovfresizehot_local_nocopy(1)==1);
 assert(ac4_metal_ovfresizehot_local_nocopy(0)==0);
 /* phase740: elemcopyhot exact */
 assert(ac4_metal_elemcopyhot_maybe(1)==1);
 assert(ac4_metal_elemcopyhot_maybe(0)==0);
 assert(ac4_metal_elemcopyhot_local_nocopy(1)==1);
 assert(ac4_metal_elemcopyhot_local_nocopy(0)==0);
 /* phase741: vdkeyapphot exact */
 assert(ac4_metal_vdkeyapphot_maybe(1)==1);
 assert(ac4_metal_vdkeyapphot_maybe(0)==0);
 assert(ac4_metal_vdkeyapphot_local_nocopy(1)==1);
 assert(ac4_metal_vdkeyapphot_local_nocopy(0)==0);
 /* phase742: scwordshot exact */
 assert(ac4_metal_scwordshot_maybe(1)==1);
 assert(ac4_metal_scwordshot_maybe(0)==0);
 assert(ac4_metal_scwordshot_local_nocopy(1)==1);
 assert(ac4_metal_scwordshot_local_nocopy(0)==0);
 /* phase743: updbyteshot exact */
 assert(ac4_metal_updbyteshot_maybe(1)==1);
 assert(ac4_metal_updbyteshot_maybe(0)==0);
 assert(ac4_metal_updbyteshot_local_nocopy(1)==1);
 assert(ac4_metal_updbyteshot_local_nocopy(0)==0);
 /* phase744: clruavvalhot exact */
 assert(ac4_metal_clruavvalhot_maybe(1)==1);
 assert(ac4_metal_clruavvalhot_maybe(0)==0);
 assert(ac4_metal_clruavvalhot_local_nocopy(1)==1);
 assert(ac4_metal_clruavvalhot_local_nocopy(0)==0);
 /* phase745: cpyregwordshot exact */
 assert(ac4_metal_cpyregwordshot_maybe(1)==1);
 assert(ac4_metal_cpyregwordshot_maybe(0)==0);
 assert(ac4_metal_cpyregwordshot_local_nocopy(1)==1);
 assert(ac4_metal_cpyregwordshot_local_nocopy(0)==0);
 /* phase746: resolvewordshot exact */
 assert(ac4_metal_resolvewordshot_maybe(1)==1);
 assert(ac4_metal_resolvewordshot_maybe(0)==0);
 assert(ac4_metal_resolvewordshot_local_nocopy(1)==1);
 assert(ac4_metal_resolvewordshot_local_nocopy(0)==0);
 /* phase747: wgdepthwordshot exact */
 assert(ac4_metal_wgdepthwordshot_maybe(1)==1);
 assert(ac4_metal_wgdepthwordshot_maybe(0)==0);
 assert(ac4_metal_wgdepthwordshot_local_nocopy(1)==1);
 assert(ac4_metal_wgdepthwordshot_local_nocopy(0)==0);
 /* phase748: wgsamplerwordshot exact */
 assert(ac4_metal_wgsamplerwordshot_maybe(1)==1);
 assert(ac4_metal_wgsamplerwordshot_maybe(0)==0);
 assert(ac4_metal_wgsamplerwordshot_local_nocopy(1)==1);
 assert(ac4_metal_wgsamplerwordshot_local_nocopy(0)==0);
 /* phase749: metaslotcopyhot exact */
 assert(ac4_metal_metaslotcopyhot_maybe(1)==1);
 assert(ac4_metal_metaslotcopyhot_maybe(0)==0);
 assert(ac4_metal_metaslotcopyhot_local_nocopy(1)==1);
 assert(ac4_metal_metaslotcopyhot_local_nocopy(0)==0);
 /* phase750: defstatewordshot exact */
 assert(ac4_metal_defstatewordshot_maybe(1)==1);
 assert(ac4_metal_defstatewordshot_maybe(0)==0);
 assert(ac4_metal_defstatewordshot_local_nocopy(1)==1);
 assert(ac4_metal_defstatewordshot_local_nocopy(0)==0);
 /* phase751: recipeelemshot exact */
 assert(ac4_metal_recipeelemshot_maybe(1)==1);
 assert(ac4_metal_recipeelemshot_maybe(0)==0);
 assert(ac4_metal_recipeelemshot_local_nocopy(1)==1);
 assert(ac4_metal_recipeelemshot_local_nocopy(0)==0);
 /* phase752: vpwordshot exact */
 assert(ac4_metal_vpwordshot_maybe(1)==1);
 assert(ac4_metal_vpwordshot_maybe(0)==0);
 assert(ac4_metal_vpwordshot_local_nocopy(1)==1);
 assert(ac4_metal_vpwordshot_local_nocopy(0)==0);
 /* phase753: uavstage2hot exact */
 assert(ac4_metal_uavstage2hot_maybe(1)==1);
 assert(ac4_metal_uavstage2hot_maybe(0)==0);
 assert(ac4_metal_uavstage2hot_local_nocopy(1)==1);
 assert(ac4_metal_uavstage2hot_local_nocopy(0)==0);
 /* phase754: greybufhot exact */
 assert(ac4_metal_greybufhot_maybe(1)==1);
 assert(ac4_metal_greybufhot_maybe(0)==0);
 assert(ac4_metal_greybufhot_local_nocopy(1)==1);
 assert(ac4_metal_greybufhot_local_nocopy(0)==0);
 /* phase755: downsamplehot exact */
 assert(ac4_metal_downsamplehot_maybe(1)==1);
 assert(ac4_metal_downsamplehot_maybe(0)==0);
 assert(ac4_metal_downsamplehot_local_nocopy(1)==1);
 assert(ac4_metal_downsamplehot_local_nocopy(0)==0);
 /* phase756: striprangehot exact */
 assert(ac4_metal_striprangehot_maybe(1)==1);
 assert(ac4_metal_striprangehot_maybe(0)==0);
 assert(ac4_metal_striprangehot_local_nocopy(1)==1);
 assert(ac4_metal_striprangehot_local_nocopy(0)==0);
 /* phase757: census2lsplit exact */
 assert(ac4_metal_census2lsplit_local_nocopy(1)==1);
 assert(ac4_metal_census2lsplit_local_nocopy(0)==0);
 assert(ac4_metal_census2lsplit_local_nocopy(2)==1);
 /* phase757: rawrecipehot exact (parallel worker, integrated) */
 assert(ac4_metal_rawrecipehot_maybe(1)==1);
 assert(ac4_metal_rawrecipehot_maybe(0)==0);
 assert(ac4_metal_rawrecipehot_local_nocopy(1)==1);
 assert(ac4_metal_rawrecipehot_local_nocopy(0)==0);
 /* phase758: vdkeylenhot exact */
 assert(ac4_metal_vdkeylenhot_maybe(1)==1);
 assert(ac4_metal_vdkeylenhot_maybe(0)==0);
 assert(ac4_metal_vdkeylenhot_local_nocopy(1)==1);
 assert(ac4_metal_vdkeylenhot_local_nocopy(0)==0);
 /* phase759: recemplacehot exact */
 assert(ac4_metal_recemplacehot_maybe(1)==1);
 assert(ac4_metal_recemplacehot_maybe(0)==0);
 assert(ac4_metal_recemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_recemplacehot_local_nocopy(0)==0);
 /* phase760: progpathhot exact */
 assert(ac4_metal_progpathhot_maybe(1)==1);
 assert(ac4_metal_progpathhot_maybe(0)==0);
 assert(ac4_metal_progpathhot_local_nocopy(1)==1);
 assert(ac4_metal_progpathhot_local_nocopy(0)==0);
 /* phase761: faultsorthot exact */
 assert(ac4_metal_faultsorthot_maybe(1)==0);
 assert(ac4_metal_faultsorthot_maybe(0)==1);
 assert(ac4_metal_faultsorthot_local_nocopy(1)==1);
 assert(ac4_metal_faultsorthot_local_nocopy(0)==0);
 /* phase762: frametrivhot exact */
 assert(ac4_metal_frametrivhot_maybe(1)==0);
 assert(ac4_metal_frametrivhot_maybe(0)==1);
 assert(ac4_metal_frametrivhot_local_nocopy(1)==1);
 assert(ac4_metal_frametrivhot_local_nocopy(0)==0);
 /* phase763: recipededuphot exact */
 assert(ac4_metal_recipededuphot_maybe(1)==1);
 assert(ac4_metal_recipededuphot_maybe(0)==0);
 assert(ac4_metal_recipededuphot_local_nocopy(1)==1);
 assert(ac4_metal_recipededuphot_local_nocopy(0)==0);
 /* phase764: stateenthot exact */
 assert(ac4_metal_stateenthot_maybe(1)==1);
 assert(ac4_metal_stateenthot_maybe(0)==0);
 assert(ac4_metal_stateenthot_local_nocopy(1)==1);
 assert(ac4_metal_stateenthot_local_nocopy(0)==0);
 /* phase765: seedrecipehot exact */
 assert(ac4_metal_seedrecipehot_maybe(1)==1);
 assert(ac4_metal_seedrecipehot_maybe(0)==0);
 assert(ac4_metal_seedrecipehot_local_nocopy(1)==1);
 assert(ac4_metal_seedrecipehot_local_nocopy(0)==0);
 /* phase766: evictcandhot exact */
 assert(ac4_metal_evictcandhot_maybe(1)==1);
 assert(ac4_metal_evictcandhot_maybe(0)==0);
 assert(ac4_metal_evictcandhot_local_nocopy(1)==1);
 assert(ac4_metal_evictcandhot_local_nocopy(0)==0);
 /* phase767: logemplacehot exact */
 assert(ac4_metal_logemplacehot_maybe(1)==1);
 assert(ac4_metal_logemplacehot_maybe(0)==0);
 assert(ac4_metal_logemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_logemplacehot_local_nocopy(0)==0);
 /* phase768: recpathhot exact */
 assert(ac4_metal_recpathhot_maybe(1)==1);
 assert(ac4_metal_recpathhot_maybe(0)==0);
 assert(ac4_metal_recpathhot_local_nocopy(1)==1);
 assert(ac4_metal_recpathhot_local_nocopy(0)==0);
 /* phase769: keyspathhot exact */
 assert(ac4_metal_keyspathhot_maybe(1)==1);
 assert(ac4_metal_keyspathhot_maybe(0)==0);
 assert(ac4_metal_keyspathhot_local_nocopy(1)==1);
 assert(ac4_metal_keyspathhot_local_nocopy(0)==0);
 /* phase770: rectmppathhot exact */
 assert(ac4_metal_rectmppathhot_maybe(1)==1);
 assert(ac4_metal_rectmppathhot_maybe(0)==0);
 assert(ac4_metal_rectmppathhot_local_nocopy(1)==1);
 assert(ac4_metal_rectmppathhot_local_nocopy(0)==0);
 /* phase771: sidecarpathhot exact */
 assert(ac4_metal_sidecarpathhot_maybe(1)==1);
 assert(ac4_metal_sidecarpathhot_maybe(0)==0);
 assert(ac4_metal_sidecarpathhot_local_nocopy(1)==1);
 assert(ac4_metal_sidecarpathhot_local_nocopy(0)==0);
 /* phase772: bakelogpathhot exact */
 assert(ac4_metal_bakelogpathhot_maybe(1)==1);
 assert(ac4_metal_bakelogpathhot_maybe(0)==0);
 assert(ac4_metal_bakelogpathhot_local_nocopy(1)==1);
 assert(ac4_metal_bakelogpathhot_local_nocopy(0)==0);
 /* phase773: seedkeyspathhot exact */
 assert(ac4_metal_seedkeyspathhot_maybe(1)==1);
 assert(ac4_metal_seedkeyspathhot_maybe(0)==0);
 assert(ac4_metal_seedkeyspathhot_local_nocopy(1)==1);
 assert(ac4_metal_seedkeyspathhot_local_nocopy(0)==0);
 /* phase774: wgpathshot exact */
 assert(ac4_metal_wgpathshot_maybe(1)==1);
 assert(ac4_metal_wgpathshot_maybe(0)==0);
 assert(ac4_metal_wgpathshot_local_nocopy(1)==1);
 assert(ac4_metal_wgpathshot_local_nocopy(0)==0);
 /* phase775: wgtmppathhot exact */
 assert(ac4_metal_wgtmppathhot_maybe(1)==1);
 assert(ac4_metal_wgtmppathhot_maybe(0)==0);
 assert(ac4_metal_wgtmppathhot_local_nocopy(1)==1);
 assert(ac4_metal_wgtmppathhot_local_nocopy(0)==0);
 /* phase776: slotemplacehot exact */
 assert(ac4_metal_slotemplacehot_maybe(1)==1);
 assert(ac4_metal_slotemplacehot_maybe(0)==0);
 assert(ac4_metal_slotemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_slotemplacehot_local_nocopy(0)==0);
 /* phase777: clrkeyemplacehot exact */
 assert(ac4_metal_clrkeyemplacehot_maybe(1)==1);
 assert(ac4_metal_clrkeyemplacehot_maybe(0)==0);
 assert(ac4_metal_clrkeyemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_clrkeyemplacehot_local_nocopy(0)==0);
 /* phase778: wglruemplacehot exact */
 assert(ac4_metal_wglruemplacehot_maybe(1)==1);
 assert(ac4_metal_wglruemplacehot_maybe(0)==0);
 assert(ac4_metal_wglruemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_wglruemplacehot_local_nocopy(0)==0);
 /* phase779: rtdsvemplacehot exact */
 assert(ac4_metal_rtdsvemplacehot_maybe(1)==1);
 assert(ac4_metal_rtdsvemplacehot_maybe(0)==0);
 assert(ac4_metal_rtdsvemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_rtdsvemplacehot_local_nocopy(0)==0);
 /* phase780: ovfchunkemplacehot exact */
 assert(ac4_metal_ovfchunkemplacehot_maybe(1)==1);
 assert(ac4_metal_ovfchunkemplacehot_maybe(0)==0);
 assert(ac4_metal_ovfchunkemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_ovfchunkemplacehot_local_nocopy(0)==0);
 /* phase781: candpathappendhot exact */
 assert(ac4_metal_candpathappendhot_maybe(1)==1);
 assert(ac4_metal_candpathappendhot_maybe(0)==0);
 assert(ac4_metal_candpathappendhot_local_nocopy(1)==1);
 assert(ac4_metal_candpathappendhot_local_nocopy(0)==0);
 /* phase782: identpathappendhot exact */
 assert(ac4_metal_identpathappendhot_maybe(1)==1);
 assert(ac4_metal_identpathappendhot_maybe(0)==0);
 assert(ac4_metal_identpathappendhot_local_nocopy(1)==1);
 assert(ac4_metal_identpathappendhot_local_nocopy(0)==0);
 /* phase783: vdkeyappendhot exact */
 assert(ac4_metal_vdkeyappendhot_maybe(1)==1);
 assert(ac4_metal_vdkeyappendhot_maybe(0)==0);
 assert(ac4_metal_vdkeyappendhot_local_nocopy(1)==1);
 assert(ac4_metal_vdkeyappendhot_local_nocopy(0)==0);
 /* phase784: dcemplacehot exact */
 assert(ac4_metal_dcemplacehot_maybe(1)==1);
 assert(ac4_metal_dcemplacehot_maybe(0)==0);
 assert(ac4_metal_dcemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_dcemplacehot_local_nocopy(0)==0);
 /* phase785: stdepdcemplacehot exact */
 assert(ac4_metal_stdepdcemplacehot_maybe(1)==1);
 assert(ac4_metal_stdepdcemplacehot_maybe(0)==0);
 assert(ac4_metal_stdepdcemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_stdepdcemplacehot_local_nocopy(0)==0);
 /* phase786: recipehashemplacehot exact */
 assert(ac4_metal_recipehashemplacehot_maybe(1)==1);
 assert(ac4_metal_recipehashemplacehot_maybe(0)==0);
 assert(ac4_metal_recipehashemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_recipehashemplacehot_local_nocopy(0)==0);
 /* phase787: pipefailemplacehot exact */
 assert(ac4_metal_pipefailemplacehot_maybe(1)==1);
 assert(ac4_metal_pipefailemplacehot_maybe(0)==0);
 assert(ac4_metal_pipefailemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_pipefailemplacehot_local_nocopy(0)==0);
 /* phase788: cbdonefixhot exact */
 assert(ac4_metal_cbdonefixhot_maybe(1)==1);
 assert(ac4_metal_cbdonefixhot_maybe(0)==0);
 assert(ac4_metal_cbdonefixhot_local_nocopy(1)==1);
 assert(ac4_metal_cbdonefixhot_local_nocopy(0)==0);
 /* phase789: reckeysetemplacehot exact */
 assert(ac4_metal_reckeysetemplacehot_maybe(1)==1);
 assert(ac4_metal_reckeysetemplacehot_maybe(0)==0);
 assert(ac4_metal_reckeysetemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_reckeysetemplacehot_local_nocopy(0)==0);
 /* phase790: seedhashemplacehot exact */
 assert(ac4_metal_seedhashemplacehot_maybe(1)==1);
 assert(ac4_metal_seedhashemplacehot_maybe(0)==0);
 assert(ac4_metal_seedhashemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_seedhashemplacehot_local_nocopy(0)==0);
 /* phase791: seenemplacehot exact */
 assert(ac4_metal_seenemplacehot_maybe(1)==1);
 assert(ac4_metal_seenemplacehot_maybe(0)==0);
 assert(ac4_metal_seenemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_seenemplacehot_local_nocopy(0)==0);
 /* phase792: fncounthot exact */
 assert(ac4_metal_fncounthot_maybe(1)==1);
 assert(ac4_metal_fncounthot_maybe(0)==0);
 assert(ac4_metal_fncounthot_local_nocopy(1)==1);
 assert(ac4_metal_fncounthot_local_nocopy(0)==0);
 /* phase793: clrcounthot exact */
 assert(ac4_metal_clrcounthot_maybe(1)==1);
 assert(ac4_metal_clrcounthot_maybe(0)==0);
 assert(ac4_metal_clrcounthot_local_nocopy(1)==1);
 assert(ac4_metal_clrcounthot_local_nocopy(0)==0);
 /* phase794: dccounthot exact */
 assert(ac4_metal_dccounthot_maybe(1)==1);
 assert(ac4_metal_dccounthot_maybe(0)==0);
 assert(ac4_metal_dccounthot_local_nocopy(1)==1);
 assert(ac4_metal_dccounthot_local_nocopy(0)==0);
 /* phase795: pendcounthot exact */
 assert(ac4_metal_pendcounthot_maybe(1)==1);
 assert(ac4_metal_pendcounthot_maybe(0)==0);
 assert(ac4_metal_pendcounthot_local_nocopy(1)==1);
 assert(ac4_metal_pendcounthot_local_nocopy(0)==0);
 /* phase796: census2msplit exact */
 assert(ac4_metal_census2msplit_local_nocopy(1)==1);
 assert(ac4_metal_census2msplit_local_nocopy(0)==0);
 assert(ac4_metal_census2msplit_local_nocopy(2)==1);
 /* phase797: resassignhot exact */
 assert(ac4_metal_resassignhot_maybe(1)==1);
 assert(ac4_metal_resassignhot_maybe(0)==0);
 assert(ac4_metal_resassignhot_local_nocopy(1)==1);
 assert(ac4_metal_resassignhot_local_nocopy(0)==0);
 /* phase798: readfilebufhot exact */
 assert(ac4_metal_readfilebufhot_maybe(1)==1);
 assert(ac4_metal_readfilebufhot_maybe(0)==0);
 assert(ac4_metal_readfilebufhot_local_nocopy(1)==1);
 assert(ac4_metal_readfilebufhot_local_nocopy(0)==0);
 /* phase799: manpathappendhot exact */
 assert(ac4_metal_manpathappendhot_maybe(1)==1);
 assert(ac4_metal_manpathappendhot_maybe(0)==0);
 assert(ac4_metal_manpathappendhot_local_nocopy(1)==1);
 assert(ac4_metal_manpathappendhot_local_nocopy(0)==0);
 /* phase800: dclearnfindhot exact */
 assert(ac4_metal_dclearnfindhot_maybe(1)==1);
 assert(ac4_metal_dclearnfindhot_maybe(0)==0);
 assert(ac4_metal_dclearnfindhot_local_nocopy(1)==1);
 assert(ac4_metal_dclearnfindhot_local_nocopy(0)==0);
 /* phase801: recfindhot exact */
 assert(ac4_metal_recfindhot_maybe(1)==1);
 assert(ac4_metal_recfindhot_maybe(0)==0);
 assert(ac4_metal_recfindhot_local_nocopy(1)==1);
 assert(ac4_metal_recfindhot_local_nocopy(0)==0);
 /* phase802: pipefailfindhot exact */
 assert(ac4_metal_pipefailfindhot_maybe(1)==1);
 assert(ac4_metal_pipefailfindhot_maybe(0)==0);
 assert(ac4_metal_pipefailfindhot_local_nocopy(1)==1);
 assert(ac4_metal_pipefailfindhot_local_nocopy(0)==0);
 /* phase803: proglinehot exact */
 assert(ac4_metal_proglinehot_maybe(1)==1);
 assert(ac4_metal_proglinehot_maybe(0)==0);
 assert(ac4_metal_proglinehot_local_nocopy(1)==1);
 assert(ac4_metal_proglinehot_local_nocopy(0)==0);
 /* phase804: recpathappendhot exact */
 assert(ac4_metal_recpathappendhot_maybe(1)==1);
 assert(ac4_metal_recpathappendhot_maybe(0)==0);
 assert(ac4_metal_recpathappendhot_local_nocopy(1)==1);
 assert(ac4_metal_recpathappendhot_local_nocopy(0)==0);
 /* phase805: keyspathappendhot exact */
 assert(ac4_metal_keyspathappendhot_maybe(1)==1);
 assert(ac4_metal_keyspathappendhot_maybe(0)==0);
 assert(ac4_metal_keyspathappendhot_local_nocopy(1)==1);
 assert(ac4_metal_keyspathappendhot_local_nocopy(0)==0);
 /* phase806: rectmpappendhot exact */
 assert(ac4_metal_rectmpappendhot_maybe(1)==1);
 assert(ac4_metal_rectmpappendhot_maybe(0)==0);
 assert(ac4_metal_rectmpappendhot_local_nocopy(1)==1);
 assert(ac4_metal_rectmpappendhot_local_nocopy(0)==0);
 /* phase807: sidecarappendhot exact */
 assert(ac4_metal_sidecarappendhot_maybe(1)==1);
 assert(ac4_metal_sidecarappendhot_maybe(0)==0);
 assert(ac4_metal_sidecarappendhot_local_nocopy(1)==1);
 assert(ac4_metal_sidecarappendhot_local_nocopy(0)==0);
 /* phase808: bakelogappendhot exact */
 assert(ac4_metal_bakelogappendhot_maybe(1)==1);
 assert(ac4_metal_bakelogappendhot_maybe(0)==0);
 assert(ac4_metal_bakelogappendhot_local_nocopy(1)==1);
 assert(ac4_metal_bakelogappendhot_local_nocopy(0)==0);
 /* phase809: keystmpappendhot exact */
 assert(ac4_metal_keystmpappendhot_maybe(1)==1);
 assert(ac4_metal_keystmpappendhot_maybe(0)==0);
 assert(ac4_metal_keystmpappendhot_local_nocopy(1)==1);
 assert(ac4_metal_keystmpappendhot_local_nocopy(0)==0);
 /* phase810: seedkeysappendhot exact */
 assert(ac4_metal_seedkeysappendhot_maybe(1)==1);
 assert(ac4_metal_seedkeysappendhot_maybe(0)==0);
 assert(ac4_metal_seedkeysappendhot_local_nocopy(1)==1);
 assert(ac4_metal_seedkeysappendhot_local_nocopy(0)==0);
 /* phase811: progappendhot exact */
 assert(ac4_metal_progappendhot_maybe(1)==1);
 assert(ac4_metal_progappendhot_maybe(0)==0);
 assert(ac4_metal_progappendhot_local_nocopy(1)==1);
 assert(ac4_metal_progappendhot_local_nocopy(0)==0);
 /* phase812: wgpathsappendhot exact */
 assert(ac4_metal_wgpathsappendhot_maybe(1)==1);
 assert(ac4_metal_wgpathsappendhot_maybe(0)==0);
 assert(ac4_metal_wgpathsappendhot_local_nocopy(1)==1);
 assert(ac4_metal_wgpathsappendhot_local_nocopy(0)==0);
 /* phase813: wgtmpappendhot exact */
 assert(ac4_metal_wgtmpappendhot_maybe(1)==1);
 assert(ac4_metal_wgtmpappendhot_maybe(0)==0);
 assert(ac4_metal_wgtmpappendhot_local_nocopy(1)==1);
 assert(ac4_metal_wgtmpappendhot_local_nocopy(0)==0);
 /* phase814: buflensfindhot exact */
 assert(ac4_metal_buflensfindhot_maybe(1)==1);
 assert(ac4_metal_buflensfindhot_maybe(0)==0);
 assert(ac4_metal_buflensfindhot_local_nocopy(1)==1);
 assert(ac4_metal_buflensfindhot_local_nocopy(0)==0);
 /* phase815: discardfindhot exact */
 assert(ac4_metal_discardfindhot_maybe(1)==1);
 assert(ac4_metal_discardfindhot_maybe(0)==0);
 assert(ac4_metal_discardfindhot_local_nocopy(1)==1);
 assert(ac4_metal_discardfindhot_local_nocopy(0)==0);
 /* phase816: countfindhot exact */
 assert(ac4_metal_countfindhot_maybe(1)==1);
 assert(ac4_metal_countfindhot_maybe(0)==0);
 assert(ac4_metal_countfindhot_local_nocopy(1)==1);
 assert(ac4_metal_countfindhot_local_nocopy(0)==0);
 /* phase817: depthfindhot exact */
 assert(ac4_metal_depthfindhot_maybe(1)==1);
 assert(ac4_metal_depthfindhot_maybe(0)==0);
 assert(ac4_metal_depthfindhot_local_nocopy(1)==1);
 assert(ac4_metal_depthfindhot_local_nocopy(0)==0);
 /* phase818: cmpfindhot exact */
 assert(ac4_metal_cmpfindhot_maybe(1)==1);
 assert(ac4_metal_cmpfindhot_maybe(0)==0);
 assert(ac4_metal_cmpfindhot_local_nocopy(1)==1);
 assert(ac4_metal_cmpfindhot_local_nocopy(0)==0);
 /* phase819: tex3dfindhot exact */
 assert(ac4_metal_tex3dfindhot_maybe(1)==1);
 assert(ac4_metal_tex3dfindhot_maybe(0)==0);
 assert(ac4_metal_tex3dfindhot_local_nocopy(1)==1);
 assert(ac4_metal_tex3dfindhot_local_nocopy(0)==0);
 /* phase820: msfindhot exact */
 assert(ac4_metal_msfindhot_maybe(1)==1);
 assert(ac4_metal_msfindhot_maybe(0)==0);
 assert(ac4_metal_msfindhot_local_nocopy(1)==1);
 assert(ac4_metal_msfindhot_local_nocopy(0)==0);
 /* phase821: cubefindhot exact */
 assert(ac4_metal_cubefindhot_maybe(1)==1);
 assert(ac4_metal_cubefindhot_maybe(0)==0);
 assert(ac4_metal_cubefindhot_local_nocopy(1)==1);
 assert(ac4_metal_cubefindhot_local_nocopy(0)==0);
 /* phase822: arrayfindhot exact */
 assert(ac4_metal_arrayfindhot_maybe(1)==1);
 assert(ac4_metal_arrayfindhot_maybe(0)==0);
 assert(ac4_metal_arrayfindhot_local_nocopy(1)==1);
 assert(ac4_metal_arrayfindhot_local_nocopy(0)==0);
 /* phase823: tgstrfindhot exact */
 assert(ac4_metal_tgstrfindhot_maybe(1)==1);
 assert(ac4_metal_tgstrfindhot_maybe(0)==0);
 assert(ac4_metal_tgstrfindhot_local_nocopy(1)==1);
 assert(ac4_metal_tgstrfindhot_local_nocopy(0)==0);
 /* phase824: cmpslotemplacehot exact */
 assert(ac4_metal_cmpslotemplacehot_maybe(1)==1);
 assert(ac4_metal_cmpslotemplacehot_maybe(0)==0);
 assert(ac4_metal_cmpslotemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_cmpslotemplacehot_local_nocopy(0)==0);
 /* phase825: tex3dslotemplacehot exact */
 assert(ac4_metal_tex3dslotemplacehot_maybe(1)==1);
 assert(ac4_metal_tex3dslotemplacehot_maybe(0)==0);
 assert(ac4_metal_tex3dslotemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_tex3dslotemplacehot_local_nocopy(0)==0);
 /* phase826: msslotemplacehot exact */
 assert(ac4_metal_msslotemplacehot_maybe(1)==1);
 assert(ac4_metal_msslotemplacehot_maybe(0)==0);
 assert(ac4_metal_msslotemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_msslotemplacehot_local_nocopy(0)==0);
 /* phase827: cubeslotemplacehot exact */
 assert(ac4_metal_cubeslotemplacehot_maybe(1)==1);
 assert(ac4_metal_cubeslotemplacehot_maybe(0)==0);
 assert(ac4_metal_cubeslotemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_cubeslotemplacehot_local_nocopy(0)==0);
 /* phase828: seedrecfindhot exact */
 assert(ac4_metal_seedrecfindhot_maybe(1)==1);
 assert(ac4_metal_seedrecfindhot_maybe(0)==0);
 assert(ac4_metal_seedrecfindhot_local_nocopy(1)==1);
 assert(ac4_metal_seedrecfindhot_local_nocopy(0)==0);
 /* phase829: hsresizehot exact */
 assert(ac4_metal_hsresizehot_maybe(1)==1);
 assert(ac4_metal_hsresizehot_maybe(0)==0);
 assert(ac4_metal_hsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_hsresizehot_local_nocopy(0)==0);
 /* phase830: archpathstrhot exact */
 assert(ac4_metal_archpathstrhot_maybe(1)==1);
 assert(ac4_metal_archpathstrhot_maybe(0)==0);
 assert(ac4_metal_archpathstrhot_local_nocopy(1)==1);
 assert(ac4_metal_archpathstrhot_local_nocopy(0)==0);
 /* phase831: dirpathstrhot exact */
 assert(ac4_metal_dirpathstrhot_maybe(1)==1);
 assert(ac4_metal_dirpathstrhot_maybe(0)==0);
 assert(ac4_metal_dirpathstrhot_local_nocopy(1)==1);
 assert(ac4_metal_dirpathstrhot_local_nocopy(0)==0);
 /* phase832: archloadpathstrhot exact */
 assert(ac4_metal_archloadpathstrhot_maybe(1)==1);
 assert(ac4_metal_archloadpathstrhot_maybe(0)==0);
 assert(ac4_metal_archloadpathstrhot_local_nocopy(1)==1);
 assert(ac4_metal_archloadpathstrhot_local_nocopy(0)==0);
 /* phase833: mslsorthot exact */
 assert(ac4_metal_mslsorthot_maybe(1)==1);
 assert(ac4_metal_mslsorthot_maybe(0)==0);
 assert(ac4_metal_mslsorthot_local_nocopy(1)==1);
 assert(ac4_metal_mslsorthot_local_nocopy(0)==0);
 /* phase834: msllenhot exact */
 assert(ac4_metal_msllenhot_maybe(1)==1);
 assert(ac4_metal_msllenhot_maybe(0)==0);
 assert(ac4_metal_msllenhot_local_nocopy(1)==1);
 assert(ac4_metal_msllenhot_local_nocopy(0)==0);
 /* phase835: fnfirsthot exact */
 assert(ac4_metal_fnfirsthot_maybe(1)==1);
 assert(ac4_metal_fnfirsthot_maybe(0)==0);
 assert(ac4_metal_fnfirsthot_local_nocopy(1)==1);
 assert(ac4_metal_fnfirsthot_local_nocopy(0)==0);
 /* phase836: arrayslotemplacehot exact */
 assert(ac4_metal_arrayslotemplacehot_maybe(1)==1);
 assert(ac4_metal_arrayslotemplacehot_maybe(0)==0);
 assert(ac4_metal_arrayslotemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_arrayslotemplacehot_local_nocopy(0)==0);
 /* phase837: clrdsvkeyemplacehot exact */
 assert(ac4_metal_clrdsvkeyemplacehot_maybe(1)==1);
 assert(ac4_metal_clrdsvkeyemplacehot_maybe(0)==0);
 assert(ac4_metal_clrdsvkeyemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_clrdsvkeyemplacehot_local_nocopy(0)==0);
 /* phase838: recipedstemplacehot exact */
 assert(ac4_metal_recipedstemplacehot_maybe(1)==1);
 assert(ac4_metal_recipedstemplacehot_maybe(0)==0);
 assert(ac4_metal_recipedstemplacehot_local_nocopy(1)==1);
 assert(ac4_metal_recipedstemplacehot_local_nocopy(0)==0);
 /* phase839: countassignhot exact */
 assert(ac4_metal_countassignhot_maybe(1)==1);
 assert(ac4_metal_countassignhot_maybe(0)==0);
 assert(ac4_metal_countassignhot_local_nocopy(1)==1);
 assert(ac4_metal_countassignhot_local_nocopy(0)==0);
 /* phase840: lensassignhot exact */
 assert(ac4_metal_lensassignhot_maybe(1)==1);
 assert(ac4_metal_lensassignhot_maybe(0)==0);
 assert(ac4_metal_lensassignhot_local_nocopy(1)==1);
 assert(ac4_metal_lensassignhot_local_nocopy(0)==0);
 /* phase841: placeassignhot exact */
 assert(ac4_metal_placeassignhot_maybe(1)==1);
 assert(ac4_metal_placeassignhot_maybe(0)==0);
 assert(ac4_metal_placeassignhot_local_nocopy(1)==1);
 assert(ac4_metal_placeassignhot_local_nocopy(0)==0);
 /* phase842: classassignhot exact */
 assert(ac4_metal_classassignhot_maybe(1)==1);
 assert(ac4_metal_classassignhot_maybe(0)==0);
 assert(ac4_metal_classassignhot_local_nocopy(1)==1);
 assert(ac4_metal_classassignhot_local_nocopy(0)==0);
 /* phase843: fnassignhot exact */
 assert(ac4_metal_fnassignhot_maybe(1)==1);
 assert(ac4_metal_fnassignhot_maybe(0)==0);
 assert(ac4_metal_fnassignhot_local_nocopy(1)==1);
 assert(ac4_metal_fnassignhot_local_nocopy(0)==0);
 /* phase844: census2nsplit exact */
 assert(ac4_metal_census2nsplit_local_nocopy(1)==1);
 assert(ac4_metal_census2nsplit_local_nocopy(0)==0);
 assert(ac4_metal_census2nsplit_local_nocopy(2)==1);
 /* phase845: tgassignhot exact */
 assert(ac4_metal_tgassignhot_maybe(1)==1);
 assert(ac4_metal_tgassignhot_maybe(0)==0);
 assert(ac4_metal_tgassignhot_local_nocopy(1)==1);
 assert(ac4_metal_tgassignhot_local_nocopy(0)==0);
 /* phase846: maskassignhot exact */
 assert(ac4_metal_maskassignhot_maybe(1)==1);
 assert(ac4_metal_maskassignhot_maybe(0)==0);
 assert(ac4_metal_maskassignhot_local_nocopy(1)==1);
 assert(ac4_metal_maskassignhot_local_nocopy(0)==0);
 /* phase847: depthassignhot exact */
 assert(ac4_metal_depthassignhot_maybe(1)==1);
 assert(ac4_metal_depthassignhot_maybe(0)==0);
 assert(ac4_metal_depthassignhot_local_nocopy(1)==1);
 assert(ac4_metal_depthassignhot_local_nocopy(0)==0);
 /* phase848: cmpassignhot exact */
 assert(ac4_metal_cmpassignhot_maybe(1)==1);
 assert(ac4_metal_cmpassignhot_maybe(0)==0);
 assert(ac4_metal_cmpassignhot_local_nocopy(1)==1);
 assert(ac4_metal_cmpassignhot_local_nocopy(0)==0);
 /* phase849: tex3dassignhot exact */
 assert(ac4_metal_tex3dassignhot_maybe(1)==1);
 assert(ac4_metal_tex3dassignhot_maybe(0)==0);
 assert(ac4_metal_tex3dassignhot_local_nocopy(1)==1);
 assert(ac4_metal_tex3dassignhot_local_nocopy(0)==0);
 /* phase850: msassignhot exact */
 assert(ac4_metal_msassignhot_maybe(1)==1);
 assert(ac4_metal_msassignhot_maybe(0)==0);
 assert(ac4_metal_msassignhot_local_nocopy(1)==1);
 assert(ac4_metal_msassignhot_local_nocopy(0)==0);
 /* phase851: cubeassignhot exact */
 assert(ac4_metal_cubeassignhot_maybe(1)==1);
 assert(ac4_metal_cubeassignhot_maybe(0)==0);
 assert(ac4_metal_cubeassignhot_local_nocopy(1)==1);
 assert(ac4_metal_cubeassignhot_local_nocopy(0)==0);
 /* phase852: arrayassignhot exact */
 assert(ac4_metal_arrayassignhot_maybe(1)==1);
 assert(ac4_metal_arrayassignhot_maybe(0)==0);
 assert(ac4_metal_arrayassignhot_local_nocopy(1)==1);
 assert(ac4_metal_arrayassignhot_local_nocopy(0)==0);
 /* phase853: ensfnassignhot exact */
 assert(ac4_metal_ensfnassignhot_maybe(1)==1);
 assert(ac4_metal_ensfnassignhot_maybe(0)==0);
 assert(ac4_metal_ensfnassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ensfnassignhot_local_nocopy(0)==0);
 /* phase854: ensplaceassignhot exact */
 assert(ac4_metal_ensplaceassignhot_maybe(1)==1);
 assert(ac4_metal_ensplaceassignhot_maybe(0)==0);
 assert(ac4_metal_ensplaceassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ensplaceassignhot_local_nocopy(0)==0);
 /* phase855: ensdepthassignhot exact */
 assert(ac4_metal_ensdepthassignhot_maybe(1)==1);
 assert(ac4_metal_ensdepthassignhot_maybe(0)==0);
 assert(ac4_metal_ensdepthassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ensdepthassignhot_local_nocopy(0)==0);
 /* phase856: enscmpassignhot exact */
 assert(ac4_metal_enscmpassignhot_maybe(1)==1);
 assert(ac4_metal_enscmpassignhot_maybe(0)==0);
 assert(ac4_metal_enscmpassignhot_local_nocopy(1)==1);
 assert(ac4_metal_enscmpassignhot_local_nocopy(0)==0);
 /* phase857: enstex3dassignhot exact */
 assert(ac4_metal_enstex3dassignhot_maybe(1)==1);
 assert(ac4_metal_enstex3dassignhot_maybe(0)==0);
 assert(ac4_metal_enstex3dassignhot_local_nocopy(1)==1);
 assert(ac4_metal_enstex3dassignhot_local_nocopy(0)==0);
 /* phase858: ensmsassignhot exact */
 assert(ac4_metal_ensmsassignhot_maybe(1)==1);
 assert(ac4_metal_ensmsassignhot_maybe(0)==0);
 assert(ac4_metal_ensmsassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ensmsassignhot_local_nocopy(0)==0);
 /* phase859: enscubeassignhot exact */
 assert(ac4_metal_enscubeassignhot_maybe(1)==1);
 assert(ac4_metal_enscubeassignhot_maybe(0)==0);
 assert(ac4_metal_enscubeassignhot_local_nocopy(1)==1);
 assert(ac4_metal_enscubeassignhot_local_nocopy(0)==0);
 /* phase860: ensarrayassignhot exact */
 assert(ac4_metal_ensarrayassignhot_maybe(1)==1);
 assert(ac4_metal_ensarrayassignhot_maybe(0)==0);
 assert(ac4_metal_ensarrayassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ensarrayassignhot_local_nocopy(0)==0);
 /* phase861: enslensassignhot exact */
 assert(ac4_metal_enslensassignhot_maybe(1)==1);
 assert(ac4_metal_enslensassignhot_maybe(0)==0);
 assert(ac4_metal_enslensassignhot_local_nocopy(1)==1);
 assert(ac4_metal_enslensassignhot_local_nocopy(0)==0);
 /* phase862: enscountassignhot exact */
 assert(ac4_metal_enscountassignhot_maybe(1)==1);
 assert(ac4_metal_enscountassignhot_maybe(0)==0);
 assert(ac4_metal_enscountassignhot_local_nocopy(1)==1);
 assert(ac4_metal_enscountassignhot_local_nocopy(0)==0);
 /* phase863: ensmaskassignhot exact */
 assert(ac4_metal_ensmaskassignhot_maybe(1)==1);
 assert(ac4_metal_ensmaskassignhot_maybe(0)==0);
 assert(ac4_metal_ensmaskassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ensmaskassignhot_local_nocopy(0)==0);
 /* phase864: ensclassassignhot exact */
 assert(ac4_metal_ensclassassignhot_maybe(1)==1);
 assert(ac4_metal_ensclassassignhot_maybe(0)==0);
 assert(ac4_metal_ensclassassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ensclassassignhot_local_nocopy(0)==0);
 /* phase865: enstgassignhot exact */
 assert(ac4_metal_enstgassignhot_maybe(1)==1);
 assert(ac4_metal_enstgassignhot_maybe(0)==0);
 assert(ac4_metal_enstgassignhot_local_nocopy(1)==1);
 assert(ac4_metal_enstgassignhot_local_nocopy(0)==0);
 /* phase866: vdcacheassignhot exact */
 assert(ac4_metal_vdcacheassignhot_maybe(1)==1);
 assert(ac4_metal_vdcacheassignhot_maybe(0)==0);
 assert(ac4_metal_vdcacheassignhot_local_nocopy(1)==1);
 assert(ac4_metal_vdcacheassignhot_local_nocopy(0)==0);
 /* phase867: wgcacheassignhot exact */
 assert(ac4_metal_wgcacheassignhot_maybe(1)==1);
 assert(ac4_metal_wgcacheassignhot_maybe(0)==0);
 assert(ac4_metal_wgcacheassignhot_local_nocopy(1)==1);
 assert(ac4_metal_wgcacheassignhot_local_nocopy(0)==0);
 /* phase868: pipeassignhot exact */
 assert(ac4_metal_pipeassignhot_maybe(1)==1);
 assert(ac4_metal_pipeassignhot_maybe(0)==0);
 assert(ac4_metal_pipeassignhot_local_nocopy(1)==1);
 assert(ac4_metal_pipeassignhot_local_nocopy(0)==0);
 /* phase869: cpipeassignhot exact */
 assert(ac4_metal_cpipeassignhot_maybe(1)==1);
 assert(ac4_metal_cpipeassignhot_maybe(0)==0);
 assert(ac4_metal_cpipeassignhot_local_nocopy(1)==1);
 assert(ac4_metal_cpipeassignhot_local_nocopy(0)==0);
 /* phase870: ibspanassignhot exact */
 assert(ac4_metal_ibspanassignhot_maybe(1)==1);
 assert(ac4_metal_ibspanassignhot_maybe(0)==0);
 assert(ac4_metal_ibspanassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ibspanassignhot_local_nocopy(0)==0);
 /* phase871: ctxaliasassignhot exact */
 assert(ac4_metal_ctxaliasassignhot_maybe(1)==1);
 assert(ac4_metal_ctxaliasassignhot_maybe(0)==0);
 assert(ac4_metal_ctxaliasassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ctxaliasassignhot_local_nocopy(0)==0);
 /* phase872: ctxstoreassignhot exact */
 assert(ac4_metal_ctxstoreassignhot_maybe(1)==1);
 assert(ac4_metal_ctxstoreassignhot_maybe(0)==0);
 assert(ac4_metal_ctxstoreassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ctxstoreassignhot_local_nocopy(0)==0);
 /* phase873: ststreakassignhot exact */
 assert(ac4_metal_ststreakassignhot_maybe(1)==1);
 assert(ac4_metal_ststreakassignhot_maybe(0)==0);
 assert(ac4_metal_ststreakassignhot_local_nocopy(1)==1);
 assert(ac4_metal_ststreakassignhot_local_nocopy(0)==0);
 /* phase874: depstreakassignhot exact */
 assert(ac4_metal_depstreakassignhot_maybe(1)==1);
 assert(ac4_metal_depstreakassignhot_maybe(0)==0);
 assert(ac4_metal_depstreakassignhot_local_nocopy(1)==1);
 assert(ac4_metal_depstreakassignhot_local_nocopy(0)==0);
 /* phase875: resaliasassignhot exact */
 assert(ac4_metal_resaliasassignhot_maybe(1)==1);
 assert(ac4_metal_resaliasassignhot_maybe(0)==0);
 assert(ac4_metal_resaliasassignhot_local_nocopy(1)==1);
 assert(ac4_metal_resaliasassignhot_local_nocopy(0)==0);
 /* phase876: census2osplit exact */
 assert(ac4_metal_census2osplit_local_nocopy(1)==1);
 assert(ac4_metal_census2osplit_local_nocopy(0)==0);
 /* phase877: clrrtvassignhot exact */
 assert(ac4_metal_clrrtvassignhot_maybe(1)==1);
 assert(ac4_metal_clrrtvassignhot_maybe(0)==0);
 assert(ac4_metal_clrrtvassignhot_local_nocopy(1)==1);
 assert(ac4_metal_clrrtvassignhot_local_nocopy(0)==0);
 /* phase878: clrdsvassignhot exact */
 assert(ac4_metal_clrdsvassignhot_maybe(1)==1);
 assert(ac4_metal_clrdsvassignhot_maybe(0)==0);
 assert(ac4_metal_clrdsvassignhot_local_nocopy(1)==1);
 assert(ac4_metal_clrdsvassignhot_local_nocopy(0)==0);
 /* phase879: pendmapassignhot exact */
 assert(ac4_metal_pendmapassignhot_maybe(1)==1);
 assert(ac4_metal_pendmapassignhot_maybe(0)==0);
 assert(ac4_metal_pendmapassignhot_local_nocopy(1)==1);
 assert(ac4_metal_pendmapassignhot_local_nocopy(0)==0);
 /* phase880: blendassignhot exact */
 assert(ac4_metal_blendassignhot_maybe(1)==1);
 assert(ac4_metal_blendassignhot_maybe(0)==0);
 assert(ac4_metal_blendassignhot_local_nocopy(1)==1);
 assert(ac4_metal_blendassignhot_local_nocopy(0)==0);
 /* phase881: listassignhot exact */
 assert(ac4_metal_listassignhot_maybe(1)==1);
 assert(ac4_metal_listassignhot_maybe(0)==0);
 assert(ac4_metal_listassignhot_local_nocopy(1)==1);
 assert(ac4_metal_listassignhot_local_nocopy(0)==0);
 /* phase882: resstoreassignhot exact */
 assert(ac4_metal_resstoreassignhot_maybe(1)==1);
 assert(ac4_metal_resstoreassignhot_maybe(0)==0);
 assert(ac4_metal_resstoreassignhot_local_nocopy(1)==1);
 assert(ac4_metal_resstoreassignhot_local_nocopy(0)==0);
 /* phase883: metaslotresizehot exact */
 assert(ac4_metal_metaslotresizehot_maybe(1)==1);
 assert(ac4_metal_metaslotresizehot_maybe(0)==0);
 assert(ac4_metal_metaslotresizehot_local_nocopy(1)==1);
 assert(ac4_metal_metaslotresizehot_local_nocopy(0)==0);
 /* phase884: csprevresizehot exact */
 assert(ac4_metal_csprevresizehot_maybe(1)==1);
 assert(ac4_metal_csprevresizehot_maybe(0)==0);
 assert(ac4_metal_csprevresizehot_local_nocopy(1)==1);
 assert(ac4_metal_csprevresizehot_local_nocopy(0)==0);
 /* phase885: mapstageresizehot exact */
 assert(ac4_metal_mapstageresizehot_maybe(1)==1);
 assert(ac4_metal_mapstageresizehot_maybe(0)==0);
 assert(ac4_metal_mapstageresizehot_local_nocopy(1)==1);
 assert(ac4_metal_mapstageresizehot_local_nocopy(0)==0);
 /* phase886: layoutelemsresizehot exact */
 assert(ac4_metal_layoutelemsresizehot_maybe(1)==1);
 assert(ac4_metal_layoutelemsresizehot_maybe(0)==0);
 assert(ac4_metal_layoutelemsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_layoutelemsresizehot_local_nocopy(0)==0);
 /* phase887: statewordsresizehot exact */
 assert(ac4_metal_statewordsresizehot_maybe(1)==1);
 assert(ac4_metal_statewordsresizehot_maybe(0)==0);
 assert(ac4_metal_statewordsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_statewordsresizehot_local_nocopy(0)==0);
 /* phase888: cmdhsresizehot exact */
 assert(ac4_metal_cmdhsresizehot_maybe(1)==1);
 assert(ac4_metal_cmdhsresizehot_maybe(0)==0);
 assert(ac4_metal_cmdhsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_cmdhsresizehot_local_nocopy(0)==0);
 /* phase889: vbwordsresizehot exact */
 assert(ac4_metal_vbwordsresizehot_maybe(1)==1);
 assert(ac4_metal_vbwordsresizehot_maybe(0)==0);
 assert(ac4_metal_vbwordsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_vbwordsresizehot_local_nocopy(0)==0);
 /* phase890: cpyregwordsresizehot exact */
 assert(ac4_metal_cpyregwordsresizehot_maybe(1)==1);
 assert(ac4_metal_cpyregwordsresizehot_maybe(0)==0);
 assert(ac4_metal_cpyregwordsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_cpyregwordsresizehot_local_nocopy(0)==0);
 /* phase891: resolvewordsresizehot exact */
 assert(ac4_metal_resolvewordsresizehot_maybe(1)==1);
 assert(ac4_metal_resolvewordsresizehot_maybe(0)==0);
 assert(ac4_metal_resolvewordsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_resolvewordsresizehot_local_nocopy(0)==0);
 /* phase892: elemcopyresizehot exact */
 assert(ac4_metal_elemcopyresizehot_maybe(1)==1);
 assert(ac4_metal_elemcopyresizehot_maybe(0)==0);
 assert(ac4_metal_elemcopyresizehot_local_nocopy(1)==1);
 assert(ac4_metal_elemcopyresizehot_local_nocopy(0)==0);
 /* phase893: defdwresizehot exact */
 assert(ac4_metal_defdwresizehot_maybe(1)==1);
 assert(ac4_metal_defdwresizehot_maybe(0)==0);
 assert(ac4_metal_defdwresizehot_local_nocopy(1)==1);
 assert(ac4_metal_defdwresizehot_local_nocopy(0)==0);
 /* phase894: defswresizehot exact */
 assert(ac4_metal_defswresizehot_maybe(1)==1);
 assert(ac4_metal_defswresizehot_maybe(0)==0);
 assert(ac4_metal_defswresizehot_local_nocopy(1)==1);
 assert(ac4_metal_defswresizehot_local_nocopy(0)==0);
 /* phase895: clruavwordsresizehot exact */
 assert(ac4_metal_clruavwordsresizehot_maybe(1)==1);
 assert(ac4_metal_clruavwordsresizehot_maybe(0)==0);
 assert(ac4_metal_clruavwordsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_clruavwordsresizehot_local_nocopy(0)==0);
 /* phase896: rtuavhsresizehot exact */
 assert(ac4_metal_rtuavhsresizehot_maybe(1)==1);
 assert(ac4_metal_rtuavhsresizehot_maybe(0)==0);
 assert(ac4_metal_rtuavhsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_rtuavhsresizehot_local_nocopy(0)==0);
 /* phase897: recipeelemsresizehot exact */
 assert(ac4_metal_recipeelemsresizehot_maybe(1)==1);
 assert(ac4_metal_recipeelemsresizehot_maybe(0)==0);
 assert(ac4_metal_recipeelemsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_recipeelemsresizehot_local_nocopy(0)==0);
 /* phase898: wgdepthwordsresizehot exact */
 assert(ac4_metal_wgdepthwordsresizehot_maybe(1)==1);
 assert(ac4_metal_wgdepthwordsresizehot_maybe(0)==0);
 assert(ac4_metal_wgdepthwordsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_wgdepthwordsresizehot_local_nocopy(0)==0);
 /* phase899: wgsamplerwordsresizehot exact */
 assert(ac4_metal_wgsamplerwordsresizehot_maybe(1)==1);
 assert(ac4_metal_wgsamplerwordsresizehot_maybe(0)==0);
 assert(ac4_metal_wgsamplerwordsresizehot_local_nocopy(1)==1);
 assert(ac4_metal_wgsamplerwordsresizehot_local_nocopy(0)==0);
 /* phase900: vpwordsassignhot exact */
 assert(ac4_metal_vpwordsassignhot_maybe(1)==1);
 assert(ac4_metal_vpwordsassignhot_maybe(0)==0);
 assert(ac4_metal_vpwordsassignhot_local_nocopy(1)==1);
 assert(ac4_metal_vpwordsassignhot_local_nocopy(0)==0);
 /* phase901: scwordsassignhot exact */
 assert(ac4_metal_scwordsassignhot_maybe(1)==1);
 assert(ac4_metal_scwordsassignhot_maybe(0)==0);
 assert(ac4_metal_scwordsassignhot_local_nocopy(1)==1);
 assert(ac4_metal_scwordsassignhot_local_nocopy(0)==0);
 /* phase902: updbytesassignhot exact */
 assert(ac4_metal_updbytesassignhot_maybe(1)==1);
 assert(ac4_metal_updbytesassignhot_maybe(0)==0);
 assert(ac4_metal_updbytesassignhot_local_nocopy(1)==1);
 assert(ac4_metal_updbytesassignhot_local_nocopy(0)==0);
 /* phase903: clruavvalassignhot exact */
 assert(ac4_metal_clruavvalassignhot_maybe(1)==1);
 assert(ac4_metal_clruavvalassignhot_maybe(0)==0);
 assert(ac4_metal_clruavvalassignhot_local_nocopy(1)==1);
 assert(ac4_metal_clruavvalassignhot_local_nocopy(0)==0);
 /* phase904: statedepwordsassignhot exact */
 assert(ac4_metal_statedepwordsassignhot_maybe(1)==1);
 assert(ac4_metal_statedepwordsassignhot_maybe(0)==0);
 assert(ac4_metal_statedepwordsassignhot_local_nocopy(1)==1);
 assert(ac4_metal_statedepwordsassignhot_local_nocopy(0)==0);
 /* phase905: statesampwordsassignhot exact */
 assert(ac4_metal_statesampwordsassignhot_maybe(1)==1);
 assert(ac4_metal_statesampwordsassignhot_maybe(0)==0);
 assert(ac4_metal_statesampwordsassignhot_local_nocopy(1)==1);
 assert(ac4_metal_statesampwordsassignhot_local_nocopy(0)==0);
 /* phase906: blendfactorassignhot exact */
 assert(ac4_metal_blendfactorassignhot_maybe(1)==1);
 assert(ac4_metal_blendfactorassignhot_maybe(0)==0);
 assert(ac4_metal_blendfactorassignhot_local_nocopy(1)==1);
 assert(ac4_metal_blendfactorassignhot_local_nocopy(0)==0);
 /* phase907: clrrtvrgbaassignhot exact */
 assert(ac4_metal_clrrtvrgbaassignhot_maybe(1)==1);
 assert(ac4_metal_clrrtvrgbaassignhot_maybe(0)==0);
 assert(ac4_metal_clrrtvrgbaassignhot_local_nocopy(1)==1);
 assert(ac4_metal_clrrtvrgbaassignhot_local_nocopy(0)==0);
 /* phase910: fault-taint hold exact */
 assert(ac4_metal_swap910_hold(1,2,0,1,0)==1);
 assert(ac4_metal_swap910_hold(1,2,0,1,3)==0);
 assert(ac4_metal_swap910_hold(1,2,1,1,0)==0);
 assert(ac4_metal_swap910_hold(0,2,0,1,0)==0);
 assert(ac4_metal_swap910_hold(1,0,0,1,0)==0);
 assert(ac4_metal_swap910_hold(1,2,0,0,0)==0);
 assert(ac4_metal_swap910_recover(1,1,1)==1);
 assert(ac4_metal_swap910_recover(1,0,1)==0);
 /* phase911: nowrite hold exact */
 assert(ac4_metal_swap911_hold(0,1)==1);
 assert(ac4_metal_swap911_hold(0,0)==0);
 assert(ac4_metal_swap911_hold(1,1)==0);
 assert(ac4_metal_swap911_hold(0,2)==0);
 /* phase912: blit class exact */
 assert(ac4_metal_swap912_class(1,3,1)==1);
 assert(ac4_metal_swap912_class(1,3,0)==2);
 assert(ac4_metal_swap912_class(0,3,1)==0);
 assert(ac4_metal_swap912_class(1,0,0)==0);
 /* phase913: attach bytes exact */
 assert(ac4_metal_attach913_bytes(640,360,4)==921600);
 assert(ac4_metal_attach913_bytes(0,360,4)==0);
 assert(ac4_metal_attach913_local_nocopy(1)==1);
 assert(ac4_metal_attach913_local_nocopy(0)==0);
 /* phase914: depth attach bytes exact */
 assert(ac4_metal_dattach914_bytes(640,360,5)==1152000);
 assert(ac4_metal_dattach914_bytes(640,360,1)==230400);
 assert(ac4_metal_dattach914_local_nocopy(1)==1);
 assert(ac4_metal_dattach914_local_nocopy(0)==0);
 /* phase915: bind reset skip exact */
 assert(ac4_metal_bindreset915_skip(1)==1);
 assert(ac4_metal_bindreset915_skip(0)==0);
 /* phase916: swap fold exact */
 assert(ac4_metal_swapfold916_is_swap(1,0)==1);
 assert(ac4_metal_swapfold916_is_swap(0,1)==1);
 assert(ac4_metal_swapfold916_is_swap(0,0)==0);
 assert(ac4_metal_swapfold916_local_nocopy(1)==1);
 /* phase917: pending-clear reuse exact */
 assert(ac4_metal_pendclr917_reuse(1)==1);
 assert(ac4_metal_pendclr917_reuse(0)==0);
 /* phase918: nil-slot reset skip exact */
 assert(ac4_metal_passdesc918_skip(1)==1);
 assert(ac4_metal_passdesc918_skip(0)==0);
 /* phase919: known load-action exact */
 assert(ac4_metal_attachla919_known(0)==1);
 assert(ac4_metal_attachla919_known(1)==1);
 assert(ac4_metal_attachla919_known(2)==1);
 assert(ac4_metal_attachla919_known(3)==0);
 /* phase921 */
 assert(ac4_metal_storela921_known(1)==1);
 assert(ac4_metal_storela921_known(0)==1);
 assert(ac4_metal_storela921_known(2)==0);
 assert(ac4_metal_storela921_known(-1)==0);
 /* phase922 */
 assert(ac4_metal_depthla922_known(1)==1);
 assert(ac4_metal_depthla922_known(0)==1);
 assert(ac4_metal_depthla922_known(2)==0);
 assert(ac4_metal_depthla922_known(-1)==0);
 /* phase923 */
 assert(ac4_metal_swapla923_known(1)==1);
 assert(ac4_metal_swapla923_known(0)==1);
 assert(ac4_metal_swapla923_known(2)==0);
 assert(ac4_metal_swapla923_known(-1)==0);
 /* phase924 */
 assert(ac4_metal_attachdead924_dead(1)==1);
 assert(ac4_metal_attachdead924_dead(0)==0);
 assert(ac4_metal_attachdead924_dead(2)==1);
 assert(ac4_metal_attachdead924_dead(-1)==1);
 /* phase925 */
 assert(ac4_metal_attachmsaa925_bytes(100,1)==100);
 assert(ac4_metal_attachmsaa925_bytes(100,4)==400);
 assert(ac4_metal_attachmsaa925_bytes(0,4)==0);
 assert(ac4_metal_attachmsaa925_bytes(640*360*4,2)==640*360*4*2);
 /* phase926 */
 assert(ac4_metal_dattachmsaa926_bytes(100,1)==100);
 assert(ac4_metal_dattachmsaa926_bytes(100,4)==400);
 assert(ac4_metal_dattachmsaa926_bytes(0,4)==0);
 assert(ac4_metal_dattachmsaa926_bytes(640*360*4,2)==640*360*4*2);
 /* phase927 */
 assert(ac4_metal_stencilfmt927_known(0)==1);
 assert(ac4_metal_stencilfmt927_known(1)==1);
 assert(ac4_metal_stencilfmt927_known(2)==0);
 assert(ac4_metal_stencilfmt927_known(-1)==0);
 /* phase928 */
 assert(ac4_metal_dsvslot928_known(0)==1);
 assert(ac4_metal_dsvslot928_known(1)==1);
 assert(ac4_metal_dsvslot928_known(2)==0);
 assert(ac4_metal_dsvslot928_known(-1)==0);
 /* phase929 */
 assert(ac4_metal_swap929_known(0)==1);
 assert(ac4_metal_swap929_known(1)==1);
 assert(ac4_metal_swap929_known(2)==0);
 assert(ac4_metal_swap929_known(-1)==0);
 /* phase930 */
 assert(ac4_metal_loadla930_known(0)==1);
 assert(ac4_metal_loadla930_known(1)==1);
 assert(ac4_metal_loadla930_known(2)==0);
 assert(ac4_metal_loadla930_known(-1)==0);
 /* phase931 */
 assert(ac4_metal_clrflags931_known(0)==1);
 assert(ac4_metal_clrflags931_known(1)==1);
 assert(ac4_metal_clrflags931_known(2)==0);
 assert(ac4_metal_clrflags931_known(-1)==0);
 /* phase932 */
 assert(ac4_metal_singlesample932_known(0)==1);
 assert(ac4_metal_singlesample932_known(1)==1);
 assert(ac4_metal_singlesample932_known(2)==0);
 assert(ac4_metal_singlesample932_known(-1)==0);
 /* phase933 */
 assert(ac4_metal_nrtv933_known(0)==1);
 assert(ac4_metal_nrtv933_known(8)==1);
 assert(ac4_metal_nrtv933_known(9)==0);
 assert(ac4_metal_nrtv933_known(-1)==0);
 /* phase934 */
 assert(ac4_metal_hasrenc934_known(0)==1);
 assert(ac4_metal_hasrenc934_known(1)==1);
 assert(ac4_metal_hasrenc934_known(2)==0);
 assert(ac4_metal_hasrenc934_known(-1)==0);
 /* phase935 */
 assert(ac4_metal_rtv935_known(0)==1);
 assert(ac4_metal_rtv935_known(1)==1);
 assert(ac4_metal_rtv935_known(2)==0);
 assert(ac4_metal_rtv935_known(-1)==0);
 /* phase936 */
 assert(ac4_metal_hasclr936_known(0)==1);
 assert(ac4_metal_hasclr936_known(1)==1);
 assert(ac4_metal_hasclr936_known(2)==0);
 assert(ac4_metal_hasclr936_known(-1)==0);
 /* phase937 */
 assert(ac4_metal_csingle937_known(0)==1);
 assert(ac4_metal_csingle937_known(1)==1);
 assert(ac4_metal_csingle937_known(2)==0);
 assert(ac4_metal_csingle937_known(-1)==0);
 /* phase938 */
 assert(ac4_metal_fallback938_known(0)==1);
 assert(ac4_metal_fallback938_known(1)==1);
 assert(ac4_metal_fallback938_known(2)==0);
 assert(ac4_metal_fallback938_known(-1)==0);
 /* phase939 */
 assert(ac4_metal_hascolor939_known(0)==1);
 assert(ac4_metal_hascolor939_known(1)==1);
 assert(ac4_metal_hascolor939_known(2)==0);
 assert(ac4_metal_hascolor939_known(-1)==0);
 /* phase940 */
 assert(ac4_metal_dsv940_known(0)==1);
 assert(ac4_metal_dsv940_known(1)==1);
 assert(ac4_metal_dsv940_known(2)==0);
 assert(ac4_metal_dsv940_known(-1)==0);
 /* phase942 */
 assert(ac4_metal_dstex942_known(0)==1);
 assert(ac4_metal_dstex942_known(1)==1);
 assert(ac4_metal_dstex942_known(2)==0);
 assert(ac4_metal_dstex942_known(-1)==0);
 /* phase943 */
 assert(ac4_metal_hasds943_known(0)==1);
 assert(ac4_metal_hasds943_known(1)==1);
 assert(ac4_metal_hasds943_known(2)==0);
 assert(ac4_metal_hasds943_known(-1)==0);
 /* phase944 */
 assert(ac4_metal_passwh944_known(0)==1);
 assert(ac4_metal_passwh944_known(1)==1);
 assert(ac4_metal_passwh944_known(2)==0);
 assert(ac4_metal_passwh944_known(-1)==0);
 /* phase945 */
 assert(ac4_metal_rtvlim945_known(0)==1);
 assert(ac4_metal_rtvlim945_known(1)==1);
 assert(ac4_metal_rtvlim945_known(2)==0);
 assert(ac4_metal_rtvlim945_known(-1)==0);
 /* phase946 */
 assert(ac4_metal_passpix946_known(0)==1);
 assert(ac4_metal_passpix946_known(1)==1);
 assert(ac4_metal_passpix946_known(2)==0);
 assert(ac4_metal_passpix946_known(-1)==0);
 /* phase947 */
 assert(ac4_metal_passmrt947_known(0)==1);
 assert(ac4_metal_passmrt947_known(1)==1);
 assert(ac4_metal_passmrt947_known(2)==0);
 assert(ac4_metal_passmrt947_known(-1)==0);
 /* phase948 */
 assert(ac4_metal_passmsaa948_known(0)==1);
 assert(ac4_metal_passmsaa948_known(1)==1);
 assert(ac4_metal_passmsaa948_known(2)==0);
 assert(ac4_metal_passmsaa948_known(-1)==0);
 /* phase949 */
 assert(ac4_metal_dsonly949_known(0)==1);
 assert(ac4_metal_dsonly949_known(1)==1);
 assert(ac4_metal_dsonly949_known(2)==0);
 assert(ac4_metal_dsonly949_known(-1)==0);
 /* phase950 */
 assert(ac4_metal_colords950_known(0)==1);
 assert(ac4_metal_colords950_known(1)==1);
 assert(ac4_metal_colords950_known(2)==0);
 assert(ac4_metal_colords950_known(-1)==0);
 /* phase951 */
 assert(ac4_metal_depthdcbytes951_known(0)==1);
 assert(ac4_metal_depthdcbytes951_known(1)==1);
 assert(ac4_metal_depthdcbytes951_known(2)==0);
 assert(ac4_metal_depthdcbytes951_known(-1)==0);
 /* phase952 */
 assert(ac4_metal_depthflag952_known(0)==1);
 assert(ac4_metal_depthflag952_known(1)==1);
 assert(ac4_metal_depthflag952_known(2)==0);
 assert(ac4_metal_depthflag952_known(-1)==0);
 /* phase953 */
 assert(ac4_metal_stencilflag953_known(0)==1);
 assert(ac4_metal_stencilflag953_known(1)==1);
 assert(ac4_metal_stencilflag953_known(2)==0);
 assert(ac4_metal_stencilflag953_known(-1)==0);
 /* phase954 */
 assert(ac4_metal_stencildcbytes954_known(0)==1);
 assert(ac4_metal_stencildcbytes954_known(1)==1);
 assert(ac4_metal_stencildcbytes954_known(2)==0);
 assert(ac4_metal_stencildcbytes954_known(-1)==0);
 /* phase955 */
 assert(ac4_metal_nocolor955_known(0)==1);
 assert(ac4_metal_nocolor955_known(1)==1);
 assert(ac4_metal_nocolor955_known(2)==0);
 assert(ac4_metal_nocolor955_known(-1)==0);
 /* phase956 */
 assert(ac4_metal_passatlas956_known(0)==1);
 assert(ac4_metal_passatlas956_known(1)==1);
 assert(ac4_metal_passatlas956_known(2)==0);
 assert(ac4_metal_passatlas956_known(-1)==0);
 /* phase957 */
 assert(ac4_metal_stclear957_known(0)==1);
 assert(ac4_metal_stclear957_known(1)==1);
 assert(ac4_metal_stclear957_known(2)==0);
 assert(ac4_metal_stclear957_known(-1)==0);
 /* phase958 */
 assert(ac4_metal_depthclear958_known(0)==1);
 assert(ac4_metal_depthclear958_known(1)==1);
 assert(ac4_metal_depthclear958_known(2)==0);
 assert(ac4_metal_depthclear958_known(-1)==0);
 /* phase959 */
 assert(ac4_metal_colnods959_known(0)==1);
 assert(ac4_metal_colnods959_known(1)==1);
 assert(ac4_metal_colnods959_known(2)==0);
 assert(ac4_metal_colnods959_known(-1)==0);
 /* phase960 */
 assert(ac4_metal_dssmall960_known(0)==1);
 assert(ac4_metal_dssmall960_known(1)==1);
 assert(ac4_metal_dssmall960_known(2)==0);
 assert(ac4_metal_dssmall960_known(-1)==0);
 /* phase961 */
 assert(ac4_metal_attachbytes961_known(0)==1);
 assert(ac4_metal_attachbytes961_known(1)==1);
 assert(ac4_metal_attachbytes961_known(2)==0);
 assert(ac4_metal_attachbytes961_known(-1)==0);
 /* phase962 */
 assert(ac4_metal_dattachbytes962_known(0)==1);
 assert(ac4_metal_dattachbytes962_known(1)==1);
 assert(ac4_metal_dattachbytes962_known(2)==0);
 assert(ac4_metal_dattachbytes962_known(-1)==0);
 /* phase963 */
 assert(ac4_metal_dcsigstate963_known(0)==1);
 assert(ac4_metal_dcsigstate963_known(1)==1);
 assert(ac4_metal_dcsigstate963_known(2)==0);
 assert(ac4_metal_dcsigstate963_known(-1)==0);
 /* phase964 */
 assert(ac4_metal_passsnap964_known(0)==1);
 assert(ac4_metal_passsnap964_known(1)==1);
 assert(ac4_metal_passsnap964_known(2)==0);
 assert(ac4_metal_passsnap964_known(-1)==0);
 /* phase966 */
 assert(ac4_metal_clrrgba966_known(0)==1);
 assert(ac4_metal_clrrgba966_known(1)==1);
 assert(ac4_metal_clrrgba966_known(2)==0);
 assert(ac4_metal_clrrgba966_known(-1)==0);
 /* phase967 */
 assert(ac4_metal_depthclr967_known(0)==1);
 assert(ac4_metal_depthclr967_known(1)==1);
 assert(ac4_metal_depthclr967_known(2)==0);
 assert(ac4_metal_depthclr967_known(-1)==0);
 /* phase968 */
 assert(ac4_metal_passload968_known(0)==1);
 assert(ac4_metal_passload968_known(1)==1);
 assert(ac4_metal_passload968_known(2)==0);
 assert(ac4_metal_passload968_known(-1)==0);
 /* phase972 */
 assert(ac4_metal_efftex972_known(0)==1);
 assert(ac4_metal_efftex972_known(1)==1);
 assert(ac4_metal_efftex972_known(2)==0);
 assert(ac4_metal_efftex972_known(-1)==0);
 /* phase973 */
 assert(ac4_metal_psslot973_known(0)==1);
 assert(ac4_metal_psslot973_known(1)==1);
 assert(ac4_metal_psslot973_known(2)==0);
 assert(ac4_metal_psslot973_known(-1)==0);
 /* phase974 */
 assert(ac4_metal_dcgen974_known(0)==1);
 assert(ac4_metal_dcgen974_known(1)==1);
 assert(ac4_metal_dcgen974_known(2)==0);
 assert(ac4_metal_dcgen974_known(-1)==0);
 /* phase975 */
 assert(ac4_metal_passany975_known(0)==1);
 assert(ac4_metal_passany975_known(1)==1);
 assert(ac4_metal_passany975_known(2)==0);
 assert(ac4_metal_passany975_known(-1)==0);
 /* phase977 */
 assert(ac4_metal_effrtv977_known(0)==1);
 assert(ac4_metal_effrtv977_known(1)==1);
 assert(ac4_metal_effrtv977_known(2)==0);
 assert(ac4_metal_effrtv977_known(-1)==0);
 /* phase978 */
 assert(ac4_metal_catt978_known(0)==1);
 assert(ac4_metal_catt978_known(1)==1);
 assert(ac4_metal_catt978_known(2)==0);
 assert(ac4_metal_catt978_known(-1)==0);
 /* phase979 */
 assert(ac4_metal_dcvpsc979_known(0)==1);
 assert(ac4_metal_dcvpsc979_known(1)==1);
 assert(ac4_metal_dcvpsc979_known(2)==0);
 assert(ac4_metal_dcvpsc979_known(-1)==0);
 /* phase980 */
 assert(ac4_metal_dcsets980_known(0)==1);
 assert(ac4_metal_dcsets980_known(1)==1);
 assert(ac4_metal_dcsets980_known(2)==0);
 assert(ac4_metal_dcsets980_known(-1)==0);
 /* phase981 */
 assert(ac4_metal_rtres981_known(0)==1);
 assert(ac4_metal_rtres981_known(1)==1);
 assert(ac4_metal_rtres981_known(2)==0);
 assert(ac4_metal_rtres981_known(-1)==0);
 /* phase982 */
 assert(ac4_metal_swaptex982_known(0)==1);
 assert(ac4_metal_swaptex982_known(1)==1);
 assert(ac4_metal_swaptex982_known(2)==0);
 assert(ac4_metal_swaptex982_known(-1)==0);
 /* phase983 */
 assert(ac4_metal_dclrarr983_known(0)==1);
 assert(ac4_metal_dclrarr983_known(1)==1);
 assert(ac4_metal_dclrarr983_known(2)==0);
 assert(ac4_metal_dclrarr983_known(-1)==0);
 /* phase984 */
 assert(ac4_metal_psres984_known(0)==1);
 assert(ac4_metal_psres984_known(1)==1);
 assert(ac4_metal_psres984_known(2)==0);
 assert(ac4_metal_psres984_known(-1)==0);
 /* phase985 */
 assert(ac4_metal_swaph985_known(0)==1);
 assert(ac4_metal_swaph985_known(1)==1);
 assert(ac4_metal_swaph985_known(2)==0);
 assert(ac4_metal_swaph985_known(-1)==0);
 /* phase986 */
 assert(ac4_metal_clrend986_known(0)==1);
 assert(ac4_metal_clrend986_known(1)==1);
 assert(ac4_metal_clrend986_known(2)==0);
 assert(ac4_metal_clrend986_known(-1)==0);
 /* phase988 */
 assert(ac4_metal_cldend988_known(0)==1);
 assert(ac4_metal_cldend988_known(1)==1);
 assert(ac4_metal_cldend988_known(2)==0);
 assert(ac4_metal_cldend988_known(-1)==0);
 /* phase989 */
 assert(ac4_metal_snapbase989_known(0)==1);
 assert(ac4_metal_snapbase989_known(1)==1);
 assert(ac4_metal_snapbase989_known(2)==0);
 assert(ac4_metal_snapbase989_known(-1)==0);
 /* phase990 */
 assert(ac4_metal_clrempty990_known(0)==1);
 assert(ac4_metal_clrempty990_known(1)==1);
 assert(ac4_metal_clrempty990_known(2)==0);
 assert(ac4_metal_clrempty990_known(-1)==0);
 /* phase991 */
 assert(ac4_metal_swtex991_known(0)==1);
 assert(ac4_metal_swtex991_known(1)==1);
 assert(ac4_metal_swtex991_known(2)==0);
 assert(ac4_metal_swtex991_known(-1)==0);
 /* phase992 */
 assert(ac4_metal_cldempty992_known(0)==1);
 assert(ac4_metal_cldempty992_known(1)==1);
 assert(ac4_metal_cldempty992_known(2)==0);
 assert(ac4_metal_cldempty992_known(-1)==0);
 /* phase993 */
 assert(ac4_metal_attachla993_known(0)==1);
 assert(ac4_metal_attachla993_known(1)==1);
 assert(ac4_metal_attachla993_known(2)==0);
 assert(ac4_metal_attachla993_known(-1)==0);
 /* phase994 */
 assert(ac4_metal_hasaw994_known(0)==1);
 assert(ac4_metal_hasaw994_known(1)==1);
 assert(ac4_metal_hasaw994_known(2)==0);
 assert(ac4_metal_hasaw994_known(-1)==0);
 /* phase995 */
 assert(ac4_metal_catt995_known(0)==1);
 assert(ac4_metal_catt995_known(1)==1);
 assert(ac4_metal_catt995_known(2)==0);
 assert(ac4_metal_catt995_known(-1)==0);
 /* phase996 */
 assert(ac4_metal_hasstencil996_known(0)==1);
 assert(ac4_metal_hasstencil996_known(1)==1);
 assert(ac4_metal_hasstencil996_known(2)==0);
 assert(ac4_metal_hasstencil996_known(-1)==0);
 /* phase997 */
 assert(ac4_metal_depthdc997_known(0)==1);
 assert(ac4_metal_depthdc997_known(1)==1);
 assert(ac4_metal_depthdc997_known(2)==0);
 assert(ac4_metal_depthdc997_known(-1)==0);
 /* phase998 */
 assert(ac4_metal_streset998_known(0)==1);
 assert(ac4_metal_streset998_known(1)==1);
 assert(ac4_metal_streset998_known(2)==0);
 assert(ac4_metal_streset998_known(-1)==0);
 /* phase999 */
 assert(ac4_metal_hast999_known(0)==1);
 assert(ac4_metal_hast999_known(1)==1);
 assert(ac4_metal_hast999_known(2)==0);
 assert(ac4_metal_hast999_known(-1)==0);
 /* phase1000 */
 assert(ac4_metal_dattachlocal1000_known(0)==1);
 assert(ac4_metal_dattachlocal1000_known(1)==1);
 assert(ac4_metal_dattachlocal1000_known(2)==0);
 assert(ac4_metal_dattachlocal1000_known(-1)==0);
 /* phase1001 */
 assert(ac4_metal_cattachlocal1001_known(0)==1);
 assert(ac4_metal_cattachlocal1001_known(1)==1);
 assert(ac4_metal_cattachlocal1001_known(2)==0);
 assert(ac4_metal_cattachlocal1001_known(-1)==0);
 /* phase1002 */
 assert(ac4_metal_snapalias1002_known(0)==1);
 assert(ac4_metal_snapalias1002_known(1)==1);
 assert(ac4_metal_snapalias1002_known(2)==0);
 assert(ac4_metal_snapalias1002_known(-1)==0);
 /* phase1003 */
 assert(ac4_metal_dtexguard1003_known(0)==1);
 assert(ac4_metal_dtexguard1003_known(1)==1);
 assert(ac4_metal_dtexguard1003_known(2)==0);
 assert(ac4_metal_dtexguard1003_known(-1)==0);
 /* phase1004 */
 assert(ac4_metal_dccount1004_known(0)==1);
 assert(ac4_metal_dccount1004_known(1)==1);
 assert(ac4_metal_dccount1004_known(2)==0);
 assert(ac4_metal_dccount1004_known(-1)==0);
 /* phase1005 */
 assert(ac4_metal_clalias1005_known(0)==1);
 assert(ac4_metal_clalias1005_known(1)==1);
 assert(ac4_metal_clalias1005_known(2)==0);
 assert(ac4_metal_clalias1005_known(-1)==0);
 /* phase1006 */
 assert(ac4_metal_dbsalias1006_known(0)==1);
 assert(ac4_metal_dbsalias1006_known(1)==1);
 assert(ac4_metal_dbsalias1006_known(2)==0);
 assert(ac4_metal_dbsalias1006_known(-1)==0);
 /* phase1007 */
 assert(ac4_metal_swtexalias1007_known(0)==1);
 assert(ac4_metal_swtexalias1007_known(1)==1);
 assert(ac4_metal_swtexalias1007_known(2)==0);
 assert(ac4_metal_swtexalias1007_known(-1)==0);
 /* phase1008 */
 assert(ac4_metal_sbfix1008_known(0)==1);
 assert(ac4_metal_sbfix1008_known(1)==1);
 assert(ac4_metal_sbfix1008_known(2)==0);
 assert(ac4_metal_sbfix1008_known(-1)==0);
 /* phase1009 */
 assert(ac4_metal_laalias1009_known(0)==1);
 assert(ac4_metal_laalias1009_known(1)==1);
 assert(ac4_metal_laalias1009_known(2)==0);
 assert(ac4_metal_laalias1009_known(-1)==0);
 /* phase1010 */
 assert(ac4_metal_sbalias1010_known(0)==1);
 assert(ac4_metal_sbalias1010_known(1)==1);
 assert(ac4_metal_sbalias1010_known(2)==0);
 assert(ac4_metal_sbalias1010_known(-1)==0);
 assert(ac4_metal_dbsalias1015_known(0)==1);
 assert(ac4_metal_dbsalias1015_known(1)==1);
 assert(ac4_metal_dbsalias1015_known(2)==0);
 assert(ac4_metal_dbsalias1015_known(-1)==0);
 assert(ac4_metal_sb954alias1016_known(0)==1);
 assert(ac4_metal_sb954alias1016_known(1)==1);
 assert(ac4_metal_sb954alias1016_known(2)==0);
 assert(ac4_metal_sb954alias1016_known(-1)==0);
 assert(ac4_metal_sb951alias1017_known(0)==1);
 assert(ac4_metal_sb951alias1017_known(1)==1);
 assert(ac4_metal_sb951alias1017_known(2)==0);
 assert(ac4_metal_sb951alias1017_known(-1)==0);
 assert(ac4_metal_hastalias1018_known(0)==1);
 assert(ac4_metal_hastalias1018_known(1)==1);
 assert(ac4_metal_hastalias1018_known(2)==0);
 assert(ac4_metal_hastalias1018_known(-1)==0);
 assert(ac4_metal_hasdsalias1019_known(0)==1);
 assert(ac4_metal_hasdsalias1019_known(1)==1);
 assert(ac4_metal_hasdsalias1019_known(2)==0);
 assert(ac4_metal_hasdsalias1019_known(-1)==0);
 assert(ac4_metal_hasstencilalias1020_known(0)==1);
 assert(ac4_metal_hasstencilalias1020_known(1)==1);
 assert(ac4_metal_hasstencilalias1020_known(2)==0);
 assert(ac4_metal_hasstencilalias1020_known(-1)==0);
 assert(ac4_metal_passanyalias1021_known(0)==1);
 assert(ac4_metal_passanyalias1021_known(1)==1);
 assert(ac4_metal_passanyalias1021_known(2)==0);
 assert(ac4_metal_passanyalias1021_known(-1)==0);
 assert(ac4_metal_dcstatealias1022_known(0)==1);
 assert(ac4_metal_dcstatealias1022_known(1)==1);
 assert(ac4_metal_dcstatealias1022_known(2)==0);
 assert(ac4_metal_dcstatealias1022_known(-1)==0);
 assert(ac4_metal_dcrasteralias1023_known(0)==1);
 assert(ac4_metal_dcrasteralias1023_known(1)==1);
 assert(ac4_metal_dcrasteralias1023_known(2)==0);
 assert(ac4_metal_dcrasteralias1023_known(-1)==0);
 assert(ac4_metal_dcvpscalias1024_known(0)==1);
 assert(ac4_metal_dcvpscalias1024_known(1)==1);
 assert(ac4_metal_dcvpscalias1024_known(2)==0);
 assert(ac4_metal_dcvpscalias1024_known(-1)==0);
 assert(ac4_metal_snapptralias1025_known(0)==1);
 assert(ac4_metal_snapptralias1025_known(1)==1);
 assert(ac4_metal_snapptralias1025_known(2)==0);
 assert(ac4_metal_snapptralias1025_known(-1)==0);
 assert(ac4_metal_nocoloralias1026_known(0)==1);
 assert(ac4_metal_nocoloralias1026_known(1)==1);
 assert(ac4_metal_nocoloralias1026_known(2)==0);
 assert(ac4_metal_nocoloralias1026_known(-1)==0);
 assert(ac4_metal_passmrtalias1027_known(0)==1);
 assert(ac4_metal_passmrtalias1027_known(1)==1);
 assert(ac4_metal_passmrtalias1027_known(2)==0);
 assert(ac4_metal_passmrtalias1027_known(-1)==0);
 assert(ac4_metal_colordsalias1028_known(0)==1);
 assert(ac4_metal_colordsalias1028_known(1)==1);
 assert(ac4_metal_colordsalias1028_known(2)==0);
 assert(ac4_metal_colordsalias1028_known(-1)==0);
 assert(ac4_metal_colnodsalias1029_known(0)==1);
 assert(ac4_metal_colnodsalias1029_known(1)==1);
 assert(ac4_metal_colnodsalias1029_known(2)==0);
 assert(ac4_metal_colnodsalias1029_known(-1)==0);
 assert(ac4_metal_passmsaaalias1030_known(0)==1);
 assert(ac4_metal_passmsaaalias1030_known(1)==1);
 assert(ac4_metal_passmsaaalias1030_known(2)==0);
 assert(ac4_metal_passmsaaalias1030_known(-1)==0);
 assert(ac4_metal_dsonlyalias1031_known(0)==1);
 assert(ac4_metal_dsonlyalias1031_known(1)==1);
 assert(ac4_metal_dsonlyalias1031_known(2)==0);
 assert(ac4_metal_dsonlyalias1031_known(-1)==0);
 assert(ac4_metal_census2p7split1032_known(0)==1);
 assert(ac4_metal_census2p7split1032_known(1)==1);
 assert(ac4_metal_census2p7split1032_known(2)==0);
 assert(ac4_metal_census2p7split1032_known(-1)==0);
 assert(ac4_metal_dssmallalias1033_known(0)==1);
 assert(ac4_metal_dssmallalias1033_known(1)==1);
 assert(ac4_metal_dssmallalias1033_known(2)==0);
 assert(ac4_metal_dssmallalias1033_known(-1)==0);
 assert(ac4_metal_stclearalias1034_known(0)==1);
 assert(ac4_metal_stclearalias1034_known(1)==1);
 assert(ac4_metal_stclearalias1034_known(2)==0);
 assert(ac4_metal_stclearalias1034_known(-1)==0);
 assert(ac4_metal_depthclearalias1035_known(0)==1);
 assert(ac4_metal_depthclearalias1035_known(1)==1);
 assert(ac4_metal_depthclearalias1035_known(2)==0);
 assert(ac4_metal_depthclearalias1035_known(-1)==0);
 assert(ac4_metal_isswapalias1036_known(0)==1);
 assert(ac4_metal_isswapalias1036_known(1)==1);
 assert(ac4_metal_isswapalias1036_known(2)==0);
 assert(ac4_metal_isswapalias1036_known(-1)==0);
 assert(ac4_metal_csinglealias1037_known(0)==1);
 assert(ac4_metal_csinglealias1037_known(1)==1);
 assert(ac4_metal_csinglealias1037_known(2)==0);
 assert(ac4_metal_csinglealias1037_known(-1)==0);
 assert(ac4_metal_loadlaalias1038_known(0)==1);
 assert(ac4_metal_loadlaalias1038_known(1)==1);
 assert(ac4_metal_loadlaalias1038_known(2)==0);
 assert(ac4_metal_loadlaalias1038_known(-1)==0);
 assert(ac4_metal_hasawalias1039_known(0)==1);
 assert(ac4_metal_hasawalias1039_known(1)==1);
 assert(ac4_metal_hasawalias1039_known(2)==0);
 assert(ac4_metal_hasawalias1039_known(-1)==0);
 assert(ac4_metal_hasrencalias1040_known(0)==1);
 assert(ac4_metal_hasrencalias1040_known(1)==1);
 assert(ac4_metal_hasrencalias1040_known(2)==0);
 assert(ac4_metal_hasrencalias1040_known(-1)==0);
 assert(ac4_metal_dcgenalias1041_known(0)==1);
 assert(ac4_metal_dcgenalias1041_known(1)==1);
 assert(ac4_metal_dcgenalias1041_known(2)==0);
 assert(ac4_metal_dcgenalias1041_known(-1)==0);
 assert(ac4_metal_fallbackalias1042_known(0)==1);
 assert(ac4_metal_fallbackalias1042_known(1)==1);
 assert(ac4_metal_fallbackalias1042_known(2)==0);
 assert(ac4_metal_fallbackalias1042_known(-1)==0);
 assert(ac4_metal_nrtvalias1043_known(0)==1);
 assert(ac4_metal_nrtvalias1043_known(1)==1);
 assert(ac4_metal_nrtvalias1043_known(2)==0);
 assert(ac4_metal_nrtvalias1043_known(-1)==0);
 assert(ac4_metal_dstexalias1044_known(0)==1);
 assert(ac4_metal_dstexalias1044_known(1)==1);
 assert(ac4_metal_dstexalias1044_known(2)==0);
 assert(ac4_metal_dstexalias1044_known(-1)==0);
 assert(ac4_metal_etexalias1045_known(0)==1);
 assert(ac4_metal_etexalias1045_known(1)==1);
 assert(ac4_metal_etexalias1045_known(2)==0);
 assert(ac4_metal_etexalias1045_known(-1)==0);
 assert(ac4_metal_ertvalias1046_known(0)==1);
 assert(ac4_metal_ertvalias1046_known(1)==1);
 assert(ac4_metal_ertvalias1046_known(2)==0);
 assert(ac4_metal_ertvalias1046_known(-1)==0);
 assert(ac4_metal_swaphalias1047_known(0)==1);
 assert(ac4_metal_swaphalias1047_known(1)==1);
 assert(ac4_metal_swaphalias1047_known(2)==0);
 assert(ac4_metal_swaphalias1047_known(-1)==0);
 assert(ac4_metal_cattalias1048_known(0)==1);
 assert(ac4_metal_cattalias1048_known(1)==1);
 assert(ac4_metal_cattalias1048_known(2)==0);
 assert(ac4_metal_cattalias1048_known(-1)==0);
 assert(ac4_metal_rtvlimalias1049_known(0)==1);
 assert(ac4_metal_rtvlimalias1049_known(1)==1);
 assert(ac4_metal_rtvlimalias1049_known(2)==0);
 assert(ac4_metal_rtvlimalias1049_known(-1)==0);
 assert(ac4_metal_pshalias1050_known(0)==1);
 assert(ac4_metal_pshalias1050_known(1)==1);
 assert(ac4_metal_pshalias1050_known(2)==0);
 assert(ac4_metal_pshalias1050_known(-1)==0);
 assert(ac4_metal_swtexalias1051_known(0)==1);
 assert(ac4_metal_swtexalias1051_known(1)==1);
 assert(ac4_metal_swtexalias1051_known(2)==0);
 assert(ac4_metal_swtexalias1051_known(-1)==0);
 assert(ac4_metal_census2p8split1052_known(0)==1);
 assert(ac4_metal_census2p8split1052_known(1)==1);
 assert(ac4_metal_census2p8split1052_known(2)==0);
 assert(ac4_metal_census2p8split1052_known(-1)==0);
 assert(ac4_metal_clrendalias1053_known(0)==1);
 assert(ac4_metal_clrendalias1053_known(1)==1);
 assert(ac4_metal_clrendalias1053_known(2)==0);
 assert(ac4_metal_clrendalias1053_known(-1)==0);
 assert(ac4_metal_cldemptyalias1054_known(0)==1);
 assert(ac4_metal_cldemptyalias1054_known(1)==1);
 assert(ac4_metal_cldemptyalias1054_known(2)==0);
 assert(ac4_metal_cldemptyalias1054_known(-1)==0);
 assert(ac4_metal_laalias1055_known(0)==1);
 assert(ac4_metal_laalias1055_known(1)==1);
 assert(ac4_metal_laalias1055_known(2)==0);
 assert(ac4_metal_laalias1055_known(-1)==0);
 assert(ac4_metal_psresalias1056_known(0)==1);
 assert(ac4_metal_psresalias1056_known(1)==1);
 assert(ac4_metal_psresalias1056_known(2)==0);
 assert(ac4_metal_psresalias1056_known(-1)==0);
 assert(ac4_metal_dcsetsalias1057_known(0)==1);
 assert(ac4_metal_dcsetsalias1057_known(1)==1);
 assert(ac4_metal_dcsetsalias1057_known(2)==0);
 assert(ac4_metal_dcsetsalias1057_known(-1)==0);
 assert(ac4_metal_rtresalias1058_known(0)==1);
 assert(ac4_metal_rtresalias1058_known(1)==1);
 assert(ac4_metal_rtresalias1058_known(2)==0);
 assert(ac4_metal_rtresalias1058_known(-1)==0);
 assert(ac4_metal_clremptyalias1059_known(0)==1);
 assert(ac4_metal_clremptyalias1059_known(1)==1);
 assert(ac4_metal_clremptyalias1059_known(2)==0);
 assert(ac4_metal_clremptyalias1059_known(-1)==0);
 assert(ac4_metal_rtvlimfix1060_known(0)==1);
 assert(ac4_metal_rtvlimfix1060_known(1)==1);
 assert(ac4_metal_rtvlimfix1060_known(2)==0);
 assert(ac4_metal_rtvlimfix1060_known(-1)==0);
 assert(ac4_metal_hascoloralias1061_known(0)==1);
 assert(ac4_metal_hascoloralias1061_known(1)==1);
 assert(ac4_metal_hascoloralias1061_known(2)==0);
 assert(ac4_metal_hascoloralias1061_known(-1)==0);
 assert(ac4_metal_passwhalias1062_known(0)==1);
 assert(ac4_metal_passwhalias1062_known(1)==1);
 assert(ac4_metal_passwhalias1062_known(2)==0);
 assert(ac4_metal_passwhalias1062_known(-1)==0);
 assert(ac4_metal_passatlasalias1063_known(0)==1);
 assert(ac4_metal_passatlasalias1063_known(1)==1);
 assert(ac4_metal_passatlasalias1063_known(2)==0);
 assert(ac4_metal_passatlasalias1063_known(-1)==0);
 assert(ac4_metal_singlealias1064_known(0)==1);
 assert(ac4_metal_singlealias1064_known(1)==1);
 assert(ac4_metal_singlealias1064_known(2)==0);
 assert(ac4_metal_singlealias1064_known(-1)==0);
 assert(ac4_metal_dsvslotalias1065_known(0)==1);
 assert(ac4_metal_dsvslotalias1065_known(1)==1);
 assert(ac4_metal_dsvslotalias1065_known(2)==0);
 assert(ac4_metal_dsvslotalias1065_known(-1)==0);
 assert(ac4_metal_stencilflagalias1066_known(0)==1);
 assert(ac4_metal_stencilflagalias1066_known(1)==1);
 assert(ac4_metal_stencilflagalias1066_known(2)==0);
 assert(ac4_metal_stencilflagalias1066_known(-1)==0);
 assert(ac4_metal_depthflagalias1067_known(0)==1);
 assert(ac4_metal_depthflagalias1067_known(1)==1);
 assert(ac4_metal_depthflagalias1067_known(2)==0);
 assert(ac4_metal_depthflagalias1067_known(-1)==0);
 assert(ac4_metal_eligalias1068_known(0)==1);
 assert(ac4_metal_eligalias1068_known(1)==1);
 assert(ac4_metal_eligalias1068_known(2)==0);
 assert(ac4_metal_eligalias1068_known(-1)==0);
 assert(ac4_metal_hasclralias1069_known(0)==1);
 assert(ac4_metal_hasclralias1069_known(1)==1);
 assert(ac4_metal_hasclralias1069_known(2)==0);
 assert(ac4_metal_hasclralias1069_known(-1)==0);
 assert(ac4_metal_cflagsalias1070_known(0)==1);
 assert(ac4_metal_cflagsalias1070_known(1)==1);
 assert(ac4_metal_cflagsalias1070_known(2)==0);
 assert(ac4_metal_cflagsalias1070_known(-1)==0);
 assert(ac4_metal_dclalias1071_known(0)==1);
 assert(ac4_metal_dclalias1071_known(1)==1);
 assert(ac4_metal_dclalias1071_known(2)==0);
 assert(ac4_metal_dclalias1071_known(-1)==0);
 assert(ac4_metal_clr966alias1072_known(0)==1);
 assert(ac4_metal_clr966alias1072_known(1)==1);
 assert(ac4_metal_clr966alias1072_known(2)==0);
 assert(ac4_metal_clr966alias1072_known(-1)==0);
 assert(ac4_metal_rtv935alias1073_known(0)==1);
 assert(ac4_metal_rtv935alias1073_known(1)==1);
 assert(ac4_metal_rtv935alias1073_known(2)==0);
 assert(ac4_metal_rtv935alias1073_known(-1)==0);
 assert(ac4_metal_dsv940alias1074_known(0)==1);
 assert(ac4_metal_dsv940alias1074_known(1)==1);
 assert(ac4_metal_dsv940alias1074_known(2)==0);
 assert(ac4_metal_dsv940alias1074_known(-1)==0);
 assert(ac4_metal_attalias1075_known(0)==1);
 assert(ac4_metal_attalias1075_known(1)==1);
 assert(ac4_metal_attalias1075_known(2)==0);
 assert(ac4_metal_attalias1075_known(-1)==0);
 assert(ac4_metal_census2p9split1076_known(0)==1);
 assert(ac4_metal_census2p9split1076_known(1)==1);
 assert(ac4_metal_census2p9split1076_known(2)==0);
 assert(ac4_metal_census2p9split1076_known(-1)==0);
 assert(ac4_metal_sbalias1077_known(0)==1);
 assert(ac4_metal_sbalias1077_known(1)==1);
 assert(ac4_metal_sbalias1077_known(2)==0);
 assert(ac4_metal_sbalias1077_known(-1)==0);
 assert(ac4_metal_dsvresalias1078_known(0)==1);
 assert(ac4_metal_dsvresalias1078_known(1)==1);
 assert(ac4_metal_dsvresalias1078_known(2)==0);
 assert(ac4_metal_dsvresalias1078_known(-1)==0);
 assert(ac4_metal_depthdcalias1079_known(0)==1);
 assert(ac4_metal_depthdcalias1079_known(1)==1);
 assert(ac4_metal_depthdcalias1079_known(2)==0);
 assert(ac4_metal_depthdcalias1079_known(-1)==0);
 assert(ac4_metal_da456alias1080_known(0)==1);
 assert(ac4_metal_da456alias1080_known(1)==1);
 assert(ac4_metal_da456alias1080_known(2)==0);
 assert(ac4_metal_da456alias1080_known(-1)==0);
 assert(ac4_metal_dt1003alias1081_known(0)==1);
 assert(ac4_metal_dt1003alias1081_known(1)==1);
 assert(ac4_metal_dt1003alias1081_known(2)==0);
 assert(ac4_metal_dt1003alias1081_known(-1)==0);
 assert(ac4_metal_dccountalias1082_known(0)==1);
 assert(ac4_metal_dccountalias1082_known(1)==1);
 assert(ac4_metal_dccountalias1082_known(2)==0);
 assert(ac4_metal_dccountalias1082_known(-1)==0);
 assert(ac4_metal_fmt450alias1083_known(0)==1);
 assert(ac4_metal_fmt450alias1083_known(1)==1);
 assert(ac4_metal_fmt450alias1083_known(2)==0);
 assert(ac4_metal_fmt450alias1083_known(-1)==0);
 assert(ac4_metal_dt1003fix1084_known(0)==1);
 assert(ac4_metal_dt1003fix1084_known(1)==1);
 assert(ac4_metal_dt1003fix1084_known(2)==0);
 assert(ac4_metal_dt1003fix1084_known(-1)==0);
 assert(ac4_metal_da456dead1085_known(0)==1);
 assert(ac4_metal_da456dead1085_known(1)==1);
 assert(ac4_metal_da456dead1085_known(2)==0);
 assert(ac4_metal_da456dead1085_known(-1)==0);
 assert(ac4_metal_dfmt450alias1086_known(0)==1);
 assert(ac4_metal_dfmt450alias1086_known(1)==1);
 assert(ac4_metal_dfmt450alias1086_known(2)==0);
 assert(ac4_metal_dfmt450alias1086_known(-1)==0);
 assert(ac4_metal_cbpp450alias1087_known(0)==1);
 assert(ac4_metal_cbpp450alias1087_known(1)==1);
 assert(ac4_metal_cbpp450alias1087_known(2)==0);
 assert(ac4_metal_cbpp450alias1087_known(-1)==0);
 assert(ac4_metal_fmt450fix1088_known(0)==1);
 assert(ac4_metal_fmt450fix1088_known(1)==1);
 assert(ac4_metal_fmt450fix1088_known(2)==0);
 assert(ac4_metal_fmt450fix1088_known(-1)==0);
 assert(ac4_metal_dbpp450alias1089_known(0)==1);
 assert(ac4_metal_dbpp450alias1089_known(1)==1);
 assert(ac4_metal_dbpp450alias1089_known(2)==0);
 assert(ac4_metal_dbpp450alias1089_known(-1)==0);
 assert(ac4_metal_crr448alias1090_known(0)==1);
 assert(ac4_metal_crr448alias1090_known(1)==1);
 assert(ac4_metal_crr448alias1090_known(2)==0);
 assert(ac4_metal_crr448alias1090_known(-1)==0);
 assert(ac4_metal_drr448alias1091_known(0)==1);
 assert(ac4_metal_drr448alias1091_known(1)==1);
 assert(ac4_metal_drr448alias1091_known(2)==0);
 assert(ac4_metal_drr448alias1091_known(-1)==0);
 assert(ac4_metal_abs925alias1092_known(0)==1);
 assert(ac4_metal_abs925alias1092_known(1)==1);
 assert(ac4_metal_abs925alias1092_known(2)==0);
 assert(ac4_metal_abs925alias1092_known(-1)==0);
 assert(ac4_metal_dbs926alias1093_known(0)==1);
 assert(ac4_metal_dbs926alias1093_known(1)==1);
 assert(ac4_metal_dbs926alias1093_known(2)==0);
 assert(ac4_metal_dbs926alias1093_known(-1)==0);
 assert(ac4_metal_ctwthalias1094_known(0)==1);
 assert(ac4_metal_ctwthalias1094_known(1)==1);
 assert(ac4_metal_ctwthalias1094_known(2)==0);
 assert(ac4_metal_ctwthalias1094_known(-1)==0);
 assert(ac4_metal_ctscalias1095_known(0)==1);
 assert(ac4_metal_ctscalias1095_known(1)==1);
 assert(ac4_metal_ctscalias1095_known(2)==0);
 assert(ac4_metal_ctscalias1095_known(-1)==0);
 assert(ac4_metal_cldendalias1099_known(0)==1);
 assert(ac4_metal_cldendalias1099_known(1)==1);
 assert(ac4_metal_cldendalias1099_known(2)==0);
 assert(ac4_metal_cldendalias1099_known(-1)==0);
 assert(ac4_metal_gen482alias1100_known(0)==1);
 assert(ac4_metal_gen482alias1100_known(1)==1);
 assert(ac4_metal_gen482alias1100_known(2)==0);
 assert(ac4_metal_gen482alias1100_known(-1)==0);
 assert(ac4_metal_tshape453alias1101_known(0)==1);
 assert(ac4_metal_tshape453alias1101_known(1)==1);
 assert(ac4_metal_tshape453alias1101_known(2)==0);
 assert(ac4_metal_tshape453alias1101_known(-1)==0);
 assert(ac4_metal_cbring492alias1102_known(0)==1);
 assert(ac4_metal_cbring492alias1102_known(1)==1);
 assert(ac4_metal_cbring492alias1102_known(2)==0);
 assert(ac4_metal_cbring492alias1102_known(-1)==0);
 assert(ac4_metal_rring492alias1103_known(0)==1);
 assert(ac4_metal_rring492alias1103_known(1)==1);
 assert(ac4_metal_rring492alias1103_known(2)==0);
 assert(ac4_metal_rring492alias1103_known(-1)==0);
 assert(ac4_metal_pendread482alias1104_known(0)==1);
 assert(ac4_metal_pendread482alias1104_known(1)==1);
 assert(ac4_metal_pendread482alias1104_known(2)==0);
 assert(ac4_metal_pendread482alias1104_known(-1)==0);
 assert(ac4_metal_etpt482alias1105_known(0)==1);
 assert(ac4_metal_etpt482alias1105_known(1)==1);
 assert(ac4_metal_etpt482alias1105_known(2)==0);
 assert(ac4_metal_etpt482alias1105_known(-1)==0);
 assert(ac4_metal_ovfgen486alias1106_known(0)==1);
 assert(ac4_metal_ovfgen486alias1106_known(1)==1);
 assert(ac4_metal_ovfgen486alias1106_known(2)==0);
 assert(ac4_metal_ovfgen486alias1106_known(-1)==0);
 assert(ac4_metal_cbrow487alias1107_known(0)==1);
 assert(ac4_metal_cbrow487alias1107_known(1)==1);
 assert(ac4_metal_cbrow487alias1107_known(2)==0);
 assert(ac4_metal_cbrow487alias1107_known(-1)==0);
 assert(ac4_metal_texmask487alias1108_known(0)==1);
 assert(ac4_metal_texmask487alias1108_known(1)==1);
 assert(ac4_metal_texmask487alias1108_known(2)==0);
 assert(ac4_metal_texmask487alias1108_known(-1)==0);
 assert(ac4_metal_bufmask487alias1109_known(0)==1);
 assert(ac4_metal_bufmask487alias1109_known(1)==1);
 assert(ac4_metal_bufmask487alias1109_known(2)==0);
 assert(ac4_metal_bufmask487alias1109_known(-1)==0);
 assert(ac4_metal_sampmask487alias1110_known(0)==1);
 assert(ac4_metal_sampmask487alias1110_known(1)==1);
 assert(ac4_metal_sampmask487alias1110_known(2)==0);
 assert(ac4_metal_sampmask487alias1110_known(-1)==0);
 assert(ac4_metal_shph487alias1111_known(0)==1);
 assert(ac4_metal_shph487alias1111_known(1)==1);
 assert(ac4_metal_shph487alias1111_known(2)==0);
 assert(ac4_metal_shph487alias1111_known(-1)==0);
 assert(ac4_metal_phtex487alias1112_known(0)==1);
 assert(ac4_metal_phtex487alias1112_known(1)==1);
 assert(ac4_metal_phtex487alias1112_known(2)==0);
 assert(ac4_metal_phtex487alias1112_known(-1)==0);
 assert(ac4_metal_phbuf487alias1113_known(0)==1);
 assert(ac4_metal_phbuf487alias1113_known(1)==1);
 assert(ac4_metal_phbuf487alias1113_known(2)==0);
 assert(ac4_metal_phbuf487alias1113_known(-1)==0);
 assert(ac4_metal_phcmp487alias1114_known(0)==1);
 assert(ac4_metal_phcmp487alias1114_known(1)==1);
 assert(ac4_metal_phcmp487alias1114_known(2)==0);
 assert(ac4_metal_phcmp487alias1114_known(-1)==0);
 assert(ac4_metal_defsamp487alias1115_known(0)==1);
 assert(ac4_metal_defsamp487alias1115_known(1)==1);
 assert(ac4_metal_defsamp487alias1115_known(2)==0);
 assert(ac4_metal_defsamp487alias1115_known(-1)==0);
 assert(ac4_metal_census2p11split1116_known(0)==1);
 assert(ac4_metal_census2p11split1116_known(1)==1);
 assert(ac4_metal_census2p11split1116_known(2)==0);
 assert(ac4_metal_census2p11split1116_known(-1)==0);
 assert(ac4_metal_tfmt453alias1117_known(0)==1);
 assert(ac4_metal_tfmt453alias1117_known(1)==1);
 assert(ac4_metal_tfmt453alias1117_known(2)==0);
 assert(ac4_metal_tfmt453alias1117_known(-1)==0);
 assert(ac4_metal_cmpownedalias1118_known(0)==1);
 assert(ac4_metal_cmpownedalias1118_known(1)==1);
 assert(ac4_metal_cmpownedalias1118_known(2)==0);
 assert(ac4_metal_cmpownedalias1118_known(-1)==0);
 assert(ac4_metal_ssalias1119_known(0)==1);
 assert(ac4_metal_ssalias1119_known(1)==1);
 assert(ac4_metal_ssalias1119_known(2)==0);
 assert(ac4_metal_ssalias1119_known(-1)==0);
 assert(ac4_metal_parsedalias1120_known(0)==1);
 assert(ac4_metal_parsedalias1120_known(1)==1);
 assert(ac4_metal_parsedalias1120_known(2)==0);
 assert(ac4_metal_parsedalias1120_known(-1)==0);
 assert(ac4_metal_wanttexalias1121_known(0)==1);
 assert(ac4_metal_wanttexalias1121_known(1)==1);
 assert(ac4_metal_wanttexalias1121_known(2)==0);
 assert(ac4_metal_wanttexalias1121_known(-1)==0);
 assert(ac4_metal_wantbufalias1122_known(0)==1);
 assert(ac4_metal_wantbufalias1122_known(1)==1);
 assert(ac4_metal_wantbufalias1122_known(2)==0);
 assert(ac4_metal_wantbufalias1122_known(-1)==0);
 assert(ac4_metal_tty453alias1123_known(0)==1);
 assert(ac4_metal_tty453alias1123_known(1)==1);
 assert(ac4_metal_tty453alias1123_known(2)==0);
 assert(ac4_metal_tty453alias1123_known(-1)==0);
 assert(ac4_metal_dtscalias1098_known(0)==1);
 assert(ac4_metal_dtscalias1098_known(1)==1);
 assert(ac4_metal_dtscalias1098_known(2)==0);
 assert(ac4_metal_dtscalias1098_known(-1)==0);
 assert(ac4_metal_dtwthalias1097_known(0)==1);
 assert(ac4_metal_dtwthalias1097_known(1)==1);
 assert(ac4_metal_dtwthalias1097_known(2)==0);
 assert(ac4_metal_dtwthalias1097_known(-1)==0);
 assert(ac4_metal_census2p10split1096_known(0)==1);
 assert(ac4_metal_census2p10split1096_known(1)==1);
 assert(ac4_metal_census2p10split1096_known(2)==0);
 assert(ac4_metal_census2p10split1096_known(-1)==0);
 assert(ac4_metal_cattalias1048_known(0)==1);
 assert(ac4_metal_cattalias1048_known(1)==1);
 assert(ac4_metal_cattalias1048_known(2)==0);
 assert(ac4_metal_cattalias1048_known(-1)==0);
 assert(ac4_metal_absalias1014_known(0)==1);
 assert(ac4_metal_absalias1014_known(1)==1);
 assert(ac4_metal_absalias1014_known(2)==0);
 assert(ac4_metal_absalias1014_known(-1)==0);
 assert(ac4_metal_dclralias1013_known(0)==1);
 assert(ac4_metal_dclralias1013_known(1)==1);
 assert(ac4_metal_dclralias1013_known(2)==0);
 assert(ac4_metal_dclralias1013_known(-1)==0);
 assert(ac4_metal_cflagsalias1012_known(0)==1);
 assert(ac4_metal_cflagsalias1012_known(1)==1);
 assert(ac4_metal_cflagsalias1012_known(2)==0);
 assert(ac4_metal_cflagsalias1012_known(-1)==0);
 /* phase1011 */
 assert(ac4_metal_census2p6split1011_known(0)==1);
 assert(ac4_metal_census2p6split1011_known(1)==1);
 assert(ac4_metal_census2p6split1011_known(2)==0);
 assert(ac4_metal_census2p6split1011_known(-1)==0);
 assert(ac4_metal_srvlensmask488alias1124_known(0)==1);
 assert(ac4_metal_srvlensmask488alias1124_known(1)==1);
 assert(ac4_metal_srvlensmask488alias1124_known(2)==0);
 assert(ac4_metal_srvlensmask488alias1124_known(-1)==0);
 assert(ac4_metal_uavlensmask488alias1125_known(0)==1);
 assert(ac4_metal_uavlensmask488alias1125_known(1)==1);
 assert(ac4_metal_uavlensmask488alias1125_known(2)==0);
 assert(ac4_metal_uavlensmask488alias1125_known(-1)==0);
 assert(ac4_metal_srvrow488alias1126_known(0)==1);
 assert(ac4_metal_srvrow488alias1126_known(1)==1);
 assert(ac4_metal_srvrow488alias1126_known(2)==0);
 assert(ac4_metal_srvrow488alias1126_known(-1)==0);
 assert(ac4_metal_guardrawalias1127_known(0)==1);
 assert(ac4_metal_guardrawalias1127_known(1)==1);
 assert(ac4_metal_guardrawalias1127_known(2)==0);
 assert(ac4_metal_guardrawalias1127_known(-1)==0);
 assert(ac4_metal_vdesc488alias1128_known(0)==1);
 assert(ac4_metal_vdesc488alias1128_known(1)==1);
 assert(ac4_metal_vdesc488alias1128_known(2)==0);
 assert(ac4_metal_vdesc488alias1128_known(-1)==0);
 assert(ac4_metal_stride488alias1129_known(0)==1);
 assert(ac4_metal_stride488alias1129_known(1)==1);
 assert(ac4_metal_stride488alias1129_known(2)==0);
 assert(ac4_metal_stride488alias1129_known(-1)==0);
 assert(ac4_metal_lenshalias1130_known(0)==1);
 assert(ac4_metal_lenshalias1130_known(1)==1);
 assert(ac4_metal_lenshalias1130_known(2)==0);
 assert(ac4_metal_lenshalias1130_known(-1)==0);
 assert(ac4_metal_guardslotalias1131_known(0)==1);
 assert(ac4_metal_guardslotalias1131_known(1)==1);
 assert(ac4_metal_guardslotalias1131_known(2)==0);
 assert(ac4_metal_guardslotalias1131_known(-1)==0);
 assert(ac4_metal_tyalias1132_known(0)==1);
 assert(ac4_metal_tyalias1132_known(1)==1);
 assert(ac4_metal_tyalias1132_known(2)==0);
 assert(ac4_metal_tyalias1132_known(-1)==0);
 assert(ac4_metal_guardbytesalias1133_known(0)==1);
 assert(ac4_metal_guardbytesalias1133_known(1)==1);
 assert(ac4_metal_guardbytesalias1133_known(2)==0);
 assert(ac4_metal_guardbytesalias1133_known(-1)==0);
 assert(ac4_metal_guardabytesalias1134_known(0)==1);
 assert(ac4_metal_guardabytesalias1134_known(1)==1);
 assert(ac4_metal_guardabytesalias1134_known(2)==0);
 assert(ac4_metal_guardabytesalias1134_known(-1)==0);
 assert(ac4_metal_viewlenalias1135_known(0)==1);
 assert(ac4_metal_viewlenalias1135_known(1)==1);
 assert(ac4_metal_viewlenalias1135_known(2)==0);
 assert(ac4_metal_viewlenalias1135_known(-1)==0);
 assert(ac4_metal_viewlenclampalias1136_known(0)==1);
 assert(ac4_metal_viewlenclampalias1136_known(1)==1);
 assert(ac4_metal_viewlenclampalias1136_known(2)==0);
 assert(ac4_metal_viewlenclampalias1136_known(-1)==0);
 assert(ac4_metal_fxattwalias1137_known(0)==1);
 assert(ac4_metal_fxattwalias1137_known(1)==1);
 assert(ac4_metal_fxattwalias1137_known(2)==0);
 assert(ac4_metal_fxattwalias1137_known(-1)==0);
 assert(ac4_metal_fxatthalias1138_known(0)==1);
 assert(ac4_metal_fxatthalias1138_known(1)==1);
 assert(ac4_metal_fxatthalias1138_known(2)==0);
 assert(ac4_metal_fxatthalias1138_known(-1)==0);
 assert(ac4_metal_smcalias1139_known(0)==1);
 assert(ac4_metal_smcalias1139_known(1)==1);
 assert(ac4_metal_smcalias1139_known(2)==0);
 assert(ac4_metal_smcalias1139_known(-1)==0);
 assert(ac4_metal_census2p12split1140_known(0)==1);
 assert(ac4_metal_census2p12split1140_known(1)==1);
 assert(ac4_metal_census2p12split1140_known(2)==0);
 assert(ac4_metal_census2p12split1140_known(-1)==0);
 assert(ac4_metal_ph400samealias1141_known(0)==1);
 assert(ac4_metal_ph400samealias1141_known(1)==1);
 assert(ac4_metal_ph400samealias1141_known(2)==0);
 assert(ac4_metal_ph400samealias1141_known(-1)==0);
 assert(ac4_metal_fxattsamealias1142_known(0)==1);
 assert(ac4_metal_fxattsamealias1142_known(1)==1);
 assert(ac4_metal_fxattsamealias1142_known(2)==0);
 assert(ac4_metal_fxattsamealias1142_known(-1)==0);
 assert(ac4_metal_fxgenhitalias1143_known(0)==1);
 assert(ac4_metal_fxgenhitalias1143_known(1)==1);
 assert(ac4_metal_fxgenhitalias1143_known(2)==0);
 assert(ac4_metal_fxgenhitalias1143_known(-1)==0);
 assert(ac4_metal_fxsamealias1144_known(0)==1);
 assert(ac4_metal_fxsamealias1144_known(1)==1);
 assert(ac4_metal_fxsamealias1144_known(2)==0);
 assert(ac4_metal_fxsamealias1144_known(-1)==0);
 assert(ac4_metal_dsalias1145_known(0)==1);
 assert(ac4_metal_dsalias1145_known(1)==1);
 assert(ac4_metal_dsalias1145_known(2)==0);
 assert(ac4_metal_dsalias1145_known(-1)==0);
 assert(ac4_metal_cullalias1146_known(0)==1);
 assert(ac4_metal_cullalias1146_known(1)==1);
 assert(ac4_metal_cullalias1146_known(2)==0);
 assert(ac4_metal_cullalias1146_known(-1)==0);
 assert(ac4_metal_windalias1147_known(0)==1);
 assert(ac4_metal_windalias1147_known(1)==1);
 assert(ac4_metal_windalias1147_known(2)==0);
 assert(ac4_metal_windalias1147_known(-1)==0);
 assert(ac4_metal_fillalias1148_known(0)==1);
 assert(ac4_metal_fillalias1148_known(1)==1);
 assert(ac4_metal_fillalias1148_known(2)==0);
 assert(ac4_metal_fillalias1148_known(-1)==0);
 assert(ac4_metal_dbiasalias1149_known(0)==1);
 assert(ac4_metal_dbiasalias1149_known(1)==1);
 assert(ac4_metal_dbiasalias1149_known(2)==0);
 assert(ac4_metal_dbiasalias1149_known(-1)==0);
 assert(ac4_metal_att0alias1150_known(0)==1);
 assert(ac4_metal_att0alias1150_known(1)==1);
 assert(ac4_metal_att0alias1150_known(2)==0);
 assert(ac4_metal_att0alias1150_known(-1)==0);
 assert(ac4_metal_rt0alias1151_known(0)==1);
 assert(ac4_metal_rt0alias1151_known(1)==1);
 assert(ac4_metal_rt0alias1151_known(2)==0);
 assert(ac4_metal_rt0alias1151_known(-1)==0);
 assert(ac4_metal_effalias1152_known(0)==1);
 assert(ac4_metal_effalias1152_known(1)==1);
 assert(ac4_metal_effalias1152_known(2)==0);
 assert(ac4_metal_effalias1152_known(-1)==0);
 assert(ac4_metal_depthalias1153_known(0)==1);
 assert(ac4_metal_depthalias1153_known(1)==1);
 assert(ac4_metal_depthalias1153_known(2)==0);
 assert(ac4_metal_depthalias1153_known(-1)==0);
 assert(ac4_metal_rasteralias1154_known(0)==1);
 assert(ac4_metal_rasteralias1154_known(1)==1);
 assert(ac4_metal_rasteralias1154_known(2)==0);
 assert(ac4_metal_rasteralias1154_known(-1)==0);
 assert(ac4_metal_rpalias1155_known(0)==1);
 assert(ac4_metal_rpalias1155_known(1)==1);
 assert(ac4_metal_rpalias1155_known(2)==0);
 assert(ac4_metal_rpalias1155_known(-1)==0);
 assert(ac4_metal_stagesalias1156_known(0)==1);
 assert(ac4_metal_stagesalias1156_known(1)==1);
 assert(ac4_metal_stagesalias1156_known(2)==0);
 assert(ac4_metal_stagesalias1156_known(-1)==0);
 assert(ac4_metal_cbstagesalias1157_known(0)==1);
 assert(ac4_metal_cbstagesalias1157_known(1)==1);
 assert(ac4_metal_cbstagesalias1157_known(2)==0);
 assert(ac4_metal_cbstagesalias1157_known(-1)==0);
 assert(ac4_metal_vshpshalias1158_known(0)==1);
 assert(ac4_metal_vshpshalias1158_known(1)==1);
 assert(ac4_metal_vshpshalias1158_known(2)==0);
 assert(ac4_metal_vshpshalias1158_known(-1)==0);
 assert(ac4_metal_vertexalias1159_known(0)==1);
 assert(ac4_metal_vertexalias1159_known(1)==1);
 assert(ac4_metal_vertexalias1159_known(2)==0);
 assert(ac4_metal_vertexalias1159_known(-1)==0);
 assert(ac4_metal_census2p13split1160_known(0)==1);
 assert(ac4_metal_census2p13split1160_known(1)==1);
 assert(ac4_metal_census2p13split1160_known(2)==0);
 assert(ac4_metal_census2p13split1160_known(-1)==0);
 assert(ac4_metal_stagealias1161_known(0)==1);
 assert(ac4_metal_stagealias1161_known(1)==1);
 assert(ac4_metal_stagealias1161_known(2)==0);
 assert(ac4_metal_stagealias1161_known(-1)==0);
 assert(ac4_metal_dtfmt453alias1162_known(0)==1);
 assert(ac4_metal_dtfmt453alias1162_known(1)==1);
 assert(ac4_metal_dtfmt453alias1162_known(2)==0);
 assert(ac4_metal_dtfmt453alias1162_known(-1)==0);
 assert(ac4_metal_tty453alias1163_known(0)==1);
 assert(ac4_metal_tty453alias1163_known(1)==1);
 assert(ac4_metal_tty453alias1163_known(2)==0);
 assert(ac4_metal_tty453alias1163_known(-1)==0);
 assert(ac4_metal_shalias1164_known(0)==1);
 assert(ac4_metal_shalias1164_known(1)==1);
 assert(ac4_metal_shalias1164_known(2)==0);
 assert(ac4_metal_shalias1164_known(-1)==0);
 assert(ac4_metal_lialias1165_known(0)==1);
 assert(ac4_metal_lialias1165_known(1)==1);
 assert(ac4_metal_lialias1165_known(2)==0);
 assert(ac4_metal_lialias1165_known(-1)==0);
 assert(ac4_metal_pshalias1166_known(0)==1);
 assert(ac4_metal_pshalias1166_known(1)==1);
 assert(ac4_metal_pshalias1166_known(2)==0);
 assert(ac4_metal_pshalias1166_known(-1)==0);
 assert(ac4_metal_parsedalias1167_known(0)==1);
 assert(ac4_metal_parsedalias1167_known(1)==1);
 assert(ac4_metal_parsedalias1167_known(2)==0);
 assert(ac4_metal_parsedalias1167_known(-1)==0);
 assert(ac4_metal_uavshalias1168_known(0)==1);
 assert(ac4_metal_uavshalias1168_known(1)==1);
 assert(ac4_metal_uavshalias1168_known(2)==0);
 assert(ac4_metal_uavshalias1168_known(-1)==0);
 assert(ac4_metal_used380alias1169_known(0)==1);
 assert(ac4_metal_used380alias1169_known(1)==1);
 assert(ac4_metal_used380alias1169_known(2)==0);
 assert(ac4_metal_used380alias1169_known(-1)==0);
 assert(ac4_metal_vbgenhitalias1170_known(0)==1);
 assert(ac4_metal_vbgenhitalias1170_known(1)==1);
 assert(ac4_metal_vbgenhitalias1170_known(2)==0);
 assert(ac4_metal_vbgenhitalias1170_known(-1)==0);
 assert(ac4_metal_vr380alias1171_known(0)==1);
 assert(ac4_metal_vr380alias1171_known(1)==1);
 assert(ac4_metal_vr380alias1171_known(2)==0);
 assert(ac4_metal_vr380alias1171_known(-1)==0);
 assert(ac4_metal_vbgenhitfix1172_known(0)==1);
 assert(ac4_metal_vbgenhitfix1172_known(1)==1);
 assert(ac4_metal_vbgenhitfix1172_known(2)==0);
 assert(ac4_metal_vbgenhitfix1172_known(-1)==0);
 assert(ac4_metal_vralias1173_known(0)==1);
 assert(ac4_metal_vralias1173_known(1)==1);
 assert(ac4_metal_vralias1173_known(2)==0);
 assert(ac4_metal_vralias1173_known(-1)==0);
 assert(ac4_metal_vsalias1174_known(0)==1);
 assert(ac4_metal_vsalias1174_known(1)==1);
 assert(ac4_metal_vsalias1174_known(2)==0);
 assert(ac4_metal_vsalias1174_known(-1)==0);
 assert(ac4_metal_psalias1175_known(0)==1);
 assert(ac4_metal_psalias1175_known(1)==1);
 assert(ac4_metal_psalias1175_known(2)==0);
 assert(ac4_metal_psalias1175_known(-1)==0);
 assert(ac4_metal_layoutalias1176_known(0)==1);
 assert(ac4_metal_layoutalias1176_known(1)==1);
 assert(ac4_metal_layoutalias1176_known(2)==0);
 assert(ac4_metal_layoutalias1176_known(-1)==0);
 assert(ac4_metal_layoutfix1177_known(0)==1);
 assert(ac4_metal_layoutfix1177_known(1)==1);
 assert(ac4_metal_layoutfix1177_known(2)==0);
 assert(ac4_metal_layoutfix1177_known(-1)==0);
 assert(ac4_metal_effalias1178_known(0)==1);
 assert(ac4_metal_effalias1178_known(1)==1);
 assert(ac4_metal_effalias1178_known(2)==0);
 assert(ac4_metal_effalias1178_known(-1)==0);
 assert(ac4_metal_blendalias1179_known(0)==1);
 assert(ac4_metal_blendalias1179_known(1)==1);
 assert(ac4_metal_blendalias1179_known(2)==0);
 assert(ac4_metal_blendalias1179_known(-1)==0);
 assert(ac4_metal_needalias1180_known(0)==1);
 assert(ac4_metal_needalias1180_known(1)==1);
 assert(ac4_metal_needalias1180_known(2)==0);
 assert(ac4_metal_needalias1180_known(-1)==0);
 assert(ac4_metal_pipetexalias1181_known(0)==1);
 assert(ac4_metal_pipetexalias1181_known(1)==1);
 assert(ac4_metal_pipetexalias1181_known(2)==0);
 assert(ac4_metal_pipetexalias1181_known(-1)==0);
 assert(ac4_metal_census2p14split1182_known(0)==1);
 assert(ac4_metal_census2p14split1182_known(1)==1);
 assert(ac4_metal_census2p14split1182_known(2)==0);
 assert(ac4_metal_census2p14split1182_known(-1)==0);
 assert(ac4_metal_pipedtscalias1183_known(0)==1);
 assert(ac4_metal_pipedtscalias1183_known(1)==1);
 assert(ac4_metal_pipedtscalias1183_known(2)==0);
 assert(ac4_metal_pipedtscalias1183_known(-1)==0);
 assert(ac4_metal_pipefmtalias1184_known(0)==1);
 assert(ac4_metal_pipefmtalias1184_known(1)==1);
 assert(ac4_metal_pipefmtalias1184_known(2)==0);
 assert(ac4_metal_pipefmtalias1184_known(-1)==0);
 assert(ac4_metal_pipedfmtalias1185_known(0)==1);
 assert(ac4_metal_pipedfmtalias1185_known(1)==1);
 assert(ac4_metal_pipedfmtalias1185_known(2)==0);
 assert(ac4_metal_pipedfmtalias1185_known(-1)==0);
 assert(ac4_metal_pipestalias1186_known(0)==1);
 assert(ac4_metal_pipestalias1186_known(1)==1);
 assert(ac4_metal_pipestalias1186_known(2)==0);
 assert(ac4_metal_pipestalias1186_known(-1)==0);
 assert(ac4_metal_pipeslotalias1187_known(0)==1);
 assert(ac4_metal_pipeslotalias1187_known(1)==1);
 assert(ac4_metal_pipeslotalias1187_known(2)==0);
 assert(ac4_metal_pipeslotalias1187_known(-1)==0);
 assert(ac4_metal_pipecolortexalias1188_known(0)==1);
 assert(ac4_metal_pipecolortexalias1188_known(1)==1);
 assert(ac4_metal_pipecolortexalias1188_known(2)==0);
 assert(ac4_metal_pipecolortexalias1188_known(-1)==0);
 assert(ac4_metal_pipedepthtexalias1189_known(0)==1);
 assert(ac4_metal_pipedepthtexalias1189_known(1)==1);
 assert(ac4_metal_pipedepthtexalias1189_known(2)==0);
 assert(ac4_metal_pipedepthtexalias1189_known(-1)==0);
 assert(ac4_metal_logalias1190_known(0)==1);
 assert(ac4_metal_logalias1190_known(1)==1);
 assert(ac4_metal_logalias1190_known(2)==0);
 assert(ac4_metal_logalias1190_known(-1)==0);
 assert(ac4_metal_idx482alias1191_known(0)==1);
 assert(ac4_metal_idx482alias1191_known(1)==1);
 assert(ac4_metal_idx482alias1191_known(2)==0);
 assert(ac4_metal_idx482alias1191_known(-1)==0);
 assert(ac4_metal_passwhalias1192_known(0)==1);
 assert(ac4_metal_passwhalias1192_known(1)==1);
 assert(ac4_metal_passwhalias1192_known(2)==0);
 assert(ac4_metal_passwhalias1192_known(-1)==0);
 assert(ac4_metal_scissoralias1193_known(0)==1);
 assert(ac4_metal_scissoralias1193_known(1)==1);
 assert(ac4_metal_scissoralias1193_known(2)==0);
 assert(ac4_metal_scissoralias1193_known(-1)==0);
 assert(ac4_metal_sceneidxalias1194_known(0)==1);
 assert(ac4_metal_sceneidxalias1194_known(1)==1);
 assert(ac4_metal_sceneidxalias1194_known(2)==0);
 assert(ac4_metal_sceneidxalias1194_known(-1)==0);
 assert(ac4_metal_outsalias1195_known(0)==1);
 assert(ac4_metal_outsalias1195_known(1)==1);
 assert(ac4_metal_outsalias1195_known(2)==0);
 assert(ac4_metal_outsalias1195_known(-1)==0);
 assert(ac4_metal_pfnvalias1196_known(0)==1);
 assert(ac4_metal_pfnvalias1196_known(1)==1);
 assert(ac4_metal_pfnvalias1196_known(2)==0);
 assert(ac4_metal_pfnvalias1196_known(-1)==0);
 assert(ac4_metal_pixalias1197_known(0)==1);
 assert(ac4_metal_pixalias1197_known(1)==1);
 assert(ac4_metal_pixalias1197_known(2)==0);
 assert(ac4_metal_pixalias1197_known(-1)==0);
 assert(ac4_metal_dendwralias1198_known(0)==1);
 assert(ac4_metal_dendwralias1198_known(1)==1);
 assert(ac4_metal_dendwralias1198_known(2)==0);
 assert(ac4_metal_dendwralias1198_known(-1)==0);
 assert(ac4_metal_qtalias1199_known(0)==1);
 assert(ac4_metal_qtalias1199_known(1)==1);
 assert(ac4_metal_qtalias1199_known(2)==0);
 assert(ac4_metal_qtalias1199_known(-1)==0);
 assert(ac4_metal_cap385alias1200_known(0)==1);
 assert(ac4_metal_cap385alias1200_known(1)==1);
 assert(ac4_metal_cap385alias1200_known(2)==0);
 assert(ac4_metal_cap385alias1200_known(-1)==0);
 assert(ac4_metal_sc385alias1201_known(0)==1);
 assert(ac4_metal_sc385alias1201_known(1)==1);
 assert(ac4_metal_sc385alias1201_known(2)==0);
 assert(ac4_metal_sc385alias1201_known(-1)==0);
 assert(ac4_metal_census2p15split1202_known(0)==1);
 assert(ac4_metal_census2p15split1202_known(1)==1);
 assert(ac4_metal_census2p15split1202_known(2)==0);
 assert(ac4_metal_census2p15split1202_known(-1)==0);
 assert(ac4_metal_nw1203_class(0,0,1)==1);
 assert(ac4_metal_nw1203_class(1,0,1)==2);
 assert(ac4_metal_nw1203_class(2,0,1)==3);
 assert(ac4_metal_nw1203_class(0,3,1)==0);
 assert(ac4_metal_cap1204_class(1,1,2)==1);
 assert(ac4_metal_cap1204_class(1,1,0)==2);
 assert(ac4_metal_cap1204_class(1,0,2)==3);
 assert(ac4_metal_cap1204_class(0,1,2)==0);
 assert(ac4_metal_fol1205_class(2,0,0)==1);
 assert(ac4_metal_fol1205_class(1,3,1)==2);
 assert(ac4_metal_fol1205_class(1,3,0)==3);
 assert(ac4_metal_fol1205_class(0,3,1)==0);
 assert(ac4_metal_census2p16split1206_known(0)==1);
 assert(ac4_metal_census2p16split1206_known(1)==1);
 assert(ac4_metal_census2p16split1206_known(2)==0);
 assert(ac4_metal_census2p16split1206_known(-1)==0);
 assert(ac4_metal_pre1207_class(1,0,0)==1);
 assert(ac4_metal_pre1207_class(1,3,1)==2);
 assert(ac4_metal_pre1207_class(1,3,0)==3);
 assert(ac4_metal_pre1207_class(0,3,1)==0);
 assert(ac4_metal_epi1208_class(1,1)==1);
 assert(ac4_metal_epi1208_class(1,2)==1);
 assert(ac4_metal_epi1208_class(1,5)==2);
 assert(ac4_metal_epi1208_class(0,5)==0);
 assert(ac4_metal_seq1209_class(1,1)==1);
 assert(ac4_metal_seq1209_class(1,0)==2);
 assert(ac4_metal_seq1209_class(0,1)==0);
 assert(ac4_metal_seq1209_class(0,0)==0);
 assert(ac4_metal_census2p17split1210_known(0)==1);
 assert(ac4_metal_census2p17split1210_known(1)==1);
 assert(ac4_metal_census2p17split1210_known(2)==0);
 assert(ac4_metal_census2p17split1210_known(-1)==0);
 assert(ac4_metal_gap1211_class(1,1)==1);
 assert(ac4_metal_gap1211_class(1,2)==1);
 assert(ac4_metal_gap1211_class(1,9)==2);
 assert(ac4_metal_gap1211_class(0,1)==0);
 assert(ac4_metal_hold1212_class('f')==1);
 assert(ac4_metal_hold1212_class('n')==2);
 assert(ac4_metal_hold1212_class('t')==3);
 assert(ac4_metal_hold1212_class('b')==0);
 assert(ac4_metal_blit1213_class(1,0,0)==1);
 assert(ac4_metal_blit1213_class(1,3,1)==2);
 assert(ac4_metal_blit1213_class(1,3,0)==3);
 assert(ac4_metal_blit1213_class(0,3,1)==0);
 assert(ac4_metal_nonblit1214_class(1,2,3)==0);
 assert(ac4_metal_nonblit1214_class(0,2,3)==1);
 assert(ac4_metal_nonblit1214_class(0,1,3)==2);
 assert(ac4_metal_nonblit1214_class(0,0,0)==3);
 assert(ac4_metal_census2p18split1215_known(0)==1);
 assert(ac4_metal_census2p18split1215_known(1)==1);
 assert(ac4_metal_census2p18split1215_known(2)==0);
 assert(ac4_metal_census2p18split1215_known(-1)==0);
 assert(ac4_metal_rec1216_class(0,1,1)==0);
 assert(ac4_metal_rec1216_class(1,1,1)==1);
 assert(ac4_metal_rec1216_class(1,1,0)==2);
 assert(ac4_metal_rec1216_class(1,0,1)==3);
 assert(ac4_metal_pdf1217_class(0,1,2)==0);
 assert(ac4_metal_pdf1217_class(1,0,2)==1);
 assert(ac4_metal_pdf1217_class(1,1,1)==2);
 assert(ac4_metal_pdf1217_class(1,0,0)==3);
 assert(ac4_metal_capload1218_class(0,1,1)==0);
 assert(ac4_metal_capload1218_class(1,2,2)==1);
 assert(ac4_metal_capload1218_class(1,1,3)==2);
 assert(ac4_metal_capload1218_class(1,0,3)==3);
 assert(ac4_metal_census2p19split1219_known(0)==1);
 assert(ac4_metal_census2p19split1219_known(1)==1);
 assert(ac4_metal_census2p19split1219_known(2)==0);
 assert(ac4_metal_census2p19split1219_known(-1)==0);
 assert(ac4_metal_nwload1220_class(0,1,1)==0);
 assert(ac4_metal_nwload1220_class(1,1,0)==1);
 assert(ac4_metal_nwload1220_class(1,0,2)==2);
 assert(ac4_metal_nwload1220_class(1,2,0)==3);
 assert(ac4_metal_recframe1221_class(0,1,1)==0);
 assert(ac4_metal_recframe1221_class(1,1,0)==1);
 assert(ac4_metal_recframe1221_class(1,0,2)==2);
 assert(ac4_metal_recframe1221_class(1,0,0)==3);
 assert(ac4_metal_nwskip1222_class(0,1,1)==0);
 assert(ac4_metal_nwskip1222_class(1,1,0)==1);
 assert(ac4_metal_nwskip1222_class(1,0,1)==2);
 assert(ac4_metal_nwskip1222_class(1,0,0)==3);
 assert(ac4_metal_census2p20split1223_known(0)==1);
 assert(ac4_metal_census2p20split1223_known(1)==1);
 assert(ac4_metal_census2p20split1223_known(2)==0);
 assert(ac4_metal_census2p20split1223_known(-1)==0);
 assert(ac4_metal_capskip1224_class(0,1,1)==0);
 assert(ac4_metal_capskip1224_class(1,1,0)==1);
 assert(ac4_metal_capskip1224_class(1,0,1)==2);
 assert(ac4_metal_capskip1224_class(1,0,0)==3);
 assert(ac4_metal_taintskip1225_class(0,1,1)==0);
 assert(ac4_metal_taintskip1225_class(1,1,0)==1);
 assert(ac4_metal_taintskip1225_class(1,0,1)==2);
 assert(ac4_metal_taintskip1225_class(1,0,0)==3);
 assert(ac4_metal_tornskip1226_class(0,1,1)==0);
 assert(ac4_metal_tornskip1226_class(1,1,0)==1);
 assert(ac4_metal_tornskip1226_class(1,0,1)==2);
 assert(ac4_metal_tornskip1226_class(1,0,0)==3);
 assert(ac4_metal_faultholdskip1227_class(0,1,1)==0);
 assert(ac4_metal_faultholdskip1227_class(1,1,0)==1);
 assert(ac4_metal_faultholdskip1227_class(1,0,1)==2);
 assert(ac4_metal_faultholdskip1227_class(1,0,0)==3);
 assert(ac4_metal_census2p21split1228_known(0)==1);
 assert(ac4_metal_census2p21split1228_known(1)==1);
 assert(ac4_metal_census2p21split1228_known(2)==0);
 assert(ac4_metal_census2p21split1228_known(-1)==0);
 assert(ac4_metal_nwholdskip1229_class(0,1,1)==0);
 assert(ac4_metal_nwholdskip1229_class(1,1,0)==1);
 assert(ac4_metal_nwholdskip1229_class(1,0,1)==2);
 assert(ac4_metal_nwholdskip1229_class(1,0,0)==3);
 assert(ac4_metal_blitskip1230_class(0,1,1)==0);
 assert(ac4_metal_blitskip1230_class(1,1,0)==1);
 assert(ac4_metal_blitskip1230_class(1,0,1)==2);
 assert(ac4_metal_blitskip1230_class(1,0,0)==3);
 assert(ac4_metal_retryskip1231_class(0,1,1)==0);
 assert(ac4_metal_retryskip1231_class(1,1,0)==1);
 assert(ac4_metal_retryskip1231_class(1,0,1)==2);
 assert(ac4_metal_retryskip1231_class(1,0,0)==3);
 assert(ac4_metal_census2p22split1232_known(0)==1);
 assert(ac4_metal_census2p22split1232_known(1)==1);
 assert(ac4_metal_census2p22split1232_known(2)==0);
 assert(ac4_metal_census2p22split1232_known(-1)==0);
 assert(ac4_metal_nodrawskip1233_class(0,1,1)==0);
 assert(ac4_metal_nodrawskip1233_class(1,1,0)==1);
 assert(ac4_metal_nodrawskip1233_class(1,0,1)==2);
 assert(ac4_metal_nodrawskip1233_class(1,0,0)==3);
 assert(ac4_metal_noencskip1234_class(0,1,1)==0);
 assert(ac4_metal_noencskip1234_class(1,1,0)==1);
 assert(ac4_metal_noencskip1234_class(1,0,1)==2);
 assert(ac4_metal_noencskip1234_class(1,0,0)==3);
 assert(ac4_metal_notexskip1235_class(0,1,1)==0);
 assert(ac4_metal_notexskip1235_class(1,1,0)==1);
 assert(ac4_metal_notexskip1235_class(1,0,1)==2);
 assert(ac4_metal_notexskip1235_class(1,0,0)==3);
 assert(ac4_metal_census2p23split1236_known(0)==1);
 assert(ac4_metal_census2p23split1236_known(1)==1);
 assert(ac4_metal_census2p23split1236_known(2)==0);
 assert(ac4_metal_census2p23split1236_known(-1)==0);
 assert(ac4_metal_fmtmissskip1237_class(0,1,1)==0);
 assert(ac4_metal_fmtmissskip1237_class(1,1,0)==1);
 assert(ac4_metal_fmtmissskip1237_class(1,0,1)==2);
 assert(ac4_metal_fmtmissskip1237_class(1,0,0)==3);
 assert(ac4_metal_nonblitskip1238_class(0,1,1)==0);
 assert(ac4_metal_nonblitskip1238_class(1,1,0)==1);
 assert(ac4_metal_nonblitskip1238_class(1,0,1)==2);
 assert(ac4_metal_nonblitskip1238_class(1,0,0)==3);
 assert(ac4_metal_retryframe1239_class(0,1,1)==0);
 assert(ac4_metal_retryframe1239_class(1,1,0)==1);
 assert(ac4_metal_retryframe1239_class(1,0,1)==2);
 assert(ac4_metal_retryframe1239_class(1,0,0)==3);
 assert(ac4_metal_notexframe1240_class(0,1,1)==0);
 assert(ac4_metal_notexframe1240_class(1,1,0)==1);
 assert(ac4_metal_notexframe1240_class(1,0,1)==2);
 assert(ac4_metal_notexframe1240_class(1,0,0)==3);
 assert(ac4_metal_census2p24split1241_known(0)==1);
 assert(ac4_metal_census2p24split1241_known(1)==1);
 assert(ac4_metal_census2p24split1241_known(2)==0);
 assert(ac4_metal_census2p24split1241_known(-1)==0);
 assert(ac4_metal_nodrawframe1242_class(0,1,1)==0);
 assert(ac4_metal_nodrawframe1242_class(1,1,0)==1);
 assert(ac4_metal_nodrawframe1242_class(1,0,1)==2);
 assert(ac4_metal_nodrawframe1242_class(1,0,0)==3);
 assert(ac4_metal_blitframe1243_class(0,1,1)==0);
 assert(ac4_metal_blitframe1243_class(1,1,0)==1);
 assert(ac4_metal_blitframe1243_class(1,0,1)==2);
 assert(ac4_metal_blitframe1243_class(1,0,0)==3);
 assert(ac4_metal_faultholdframe1244_class(0,1,1)==0);
 assert(ac4_metal_faultholdframe1244_class(1,1,0)==1);
 assert(ac4_metal_faultholdframe1244_class(1,0,1)==2);
 assert(ac4_metal_faultholdframe1244_class(1,0,0)==3);
 assert(ac4_metal_census2p25split1245_known(0)==1);
 assert(ac4_metal_census2p25split1245_known(1)==1);
 assert(ac4_metal_census2p25split1245_known(2)==0);
 assert(ac4_metal_census2p25split1245_known(-1)==0);
 assert(ac4_metal_fmtmissframe1246_class(0,1,1)==0);
 assert(ac4_metal_fmtmissframe1246_class(1,1,0)==1);
 assert(ac4_metal_fmtmissframe1246_class(1,0,1)==2);
 assert(ac4_metal_fmtmissframe1246_class(1,0,0)==3);
 assert(ac4_metal_tornframe1247_class(0,1,1)==0);
 assert(ac4_metal_tornframe1247_class(1,1,0)==1);
 assert(ac4_metal_tornframe1247_class(1,0,1)==2);
 assert(ac4_metal_tornframe1247_class(1,0,0)==3);
 assert(ac4_metal_nwholdframe1248_class(0,1,1)==0);
 assert(ac4_metal_nwholdframe1248_class(1,1,0)==1);
 assert(ac4_metal_nwholdframe1248_class(1,0,1)==2);
 assert(ac4_metal_nwholdframe1248_class(1,0,0)==3);
 assert(ac4_metal_census2p26split1249_known(0)==1);
 assert(ac4_metal_census2p26split1249_known(1)==1);
 assert(ac4_metal_census2p26split1249_known(2)==0);
 assert(ac4_metal_census2p26split1249_known(-1)==0);
 assert(ac4_metal_noencframe1250_class(0,1,1)==0);
 assert(ac4_metal_noencframe1250_class(1,1,0)==1);
 assert(ac4_metal_noencframe1250_class(1,0,1)==2);
 assert(ac4_metal_noencframe1250_class(1,0,0)==3);
 assert(ac4_metal_blitload1251_class(0,1,1)==0);
 assert(ac4_metal_blitload1251_class(1,1,0)==1);
 assert(ac4_metal_blitload1251_class(1,0,1)==2);
 assert(ac4_metal_blitload1251_class(1,0,0)==3);
 assert(ac4_metal_faultholdload1252_class(0,1,1)==0);
 assert(ac4_metal_faultholdload1252_class(1,1,0)==1);
 assert(ac4_metal_faultholdload1252_class(1,0,1)==2);
 assert(ac4_metal_faultholdload1252_class(1,0,0)==3);
 assert(ac4_metal_tornload1253_class(0,1,1)==0);
 assert(ac4_metal_tornload1253_class(1,1,0)==1);
 assert(ac4_metal_tornload1253_class(1,0,1)==2);
 assert(ac4_metal_tornload1253_class(1,0,0)==3);
 assert(ac4_metal_census2p27split1254_known(0)==1);
 assert(ac4_metal_census2p27split1254_known(1)==1);
 assert(ac4_metal_census2p27split1254_known(2)==0);
 assert(ac4_metal_census2p27split1254_known(-1)==0);
 assert(ac4_metal_nwholdload1255_class(0,1,1)==0);
 assert(ac4_metal_nwholdload1255_class(1,1,0)==1);
 assert(ac4_metal_nwholdload1255_class(1,0,1)==2);
 assert(ac4_metal_nwholdload1255_class(1,0,0)==3);
 assert(ac4_metal_noencload1256_class(0,1,1)==0);
 assert(ac4_metal_noencload1256_class(1,1,0)==1);
 assert(ac4_metal_noencload1256_class(1,0,1)==2);
 assert(ac4_metal_noencload1256_class(1,0,0)==3);
 assert(ac4_metal_retryload1257_class(0,1,1)==0);
 assert(ac4_metal_retryload1257_class(1,1,0)==1);
 assert(ac4_metal_retryload1257_class(1,0,1)==2);
 assert(ac4_metal_retryload1257_class(1,0,0)==3);
 assert(ac4_metal_census2p28split1258_known(0)==1);
 assert(ac4_metal_census2p28split1258_known(1)==1);
 assert(ac4_metal_census2p28split1258_known(2)==0);
 assert(ac4_metal_census2p28split1258_known(-1)==0);
 assert(ac4_metal_nodrawload1259_class(0,1,1)==0);
 assert(ac4_metal_nodrawload1259_class(1,1,0)==1);
 assert(ac4_metal_nodrawload1259_class(1,0,1)==2);
 assert(ac4_metal_nodrawload1259_class(1,0,0)==3);
 assert(ac4_metal_fmtload1260_class(0,1,1)==0);
 assert(ac4_metal_fmtload1260_class(1,1,0)==1);
 assert(ac4_metal_fmtload1260_class(1,0,1)==2);
 assert(ac4_metal_fmtload1260_class(1,0,0)==3);
 assert(ac4_metal_notexload1261_class(0,1,1)==0);
 assert(ac4_metal_notexload1261_class(1,1,0)==1);
 assert(ac4_metal_notexload1261_class(1,0,1)==2);
 assert(ac4_metal_notexload1261_class(1,0,0)==3);
 assert(ac4_metal_census2p29split1262_known(0)==1);
 assert(ac4_metal_census2p29split1262_known(1)==1);
 assert(ac4_metal_census2p29split1262_known(2)==0);
 assert(ac4_metal_census2p29split1262_known(-1)==0);
 assert(ac4_metal_blitpass1263_class(0,1,1)==0);
 assert(ac4_metal_blitpass1263_class(1,1,0)==1);
 assert(ac4_metal_blitpass1263_class(1,0,1)==2);
 assert(ac4_metal_blitpass1263_class(1,0,0)==3);
 assert(ac4_metal_faultholdpass1264_class(0,1,1)==0);
 assert(ac4_metal_faultholdpass1264_class(1,1,0)==1);
 assert(ac4_metal_faultholdpass1264_class(1,0,1)==2);
 assert(ac4_metal_faultholdpass1264_class(1,0,0)==3);
 assert(ac4_metal_tornpass1265_class(0,1,1)==0);
 assert(ac4_metal_tornpass1265_class(1,1,0)==1);
 assert(ac4_metal_tornpass1265_class(1,0,1)==2);
 assert(ac4_metal_tornpass1265_class(1,0,0)==3);
 assert(ac4_metal_census2p30split1266_known(0)==1);
 assert(ac4_metal_census2p30split1266_known(1)==1);
 assert(ac4_metal_census2p30split1266_known(2)==0);
 assert(ac4_metal_census2p30split1266_known(-1)==0);
 assert(ac4_metal_nwholdpass1267_class(0,1,1)==0);
 assert(ac4_metal_nwholdpass1267_class(1,1,0)==1);
 assert(ac4_metal_nwholdpass1267_class(1,0,1)==2);
 assert(ac4_metal_nwholdpass1267_class(1,0,0)==3);
 assert(ac4_metal_noencpass1268_class(0,1,1)==0);
 assert(ac4_metal_noencpass1268_class(1,1,0)==1);
 assert(ac4_metal_noencpass1268_class(1,0,1)==2);
 assert(ac4_metal_noencpass1268_class(1,0,0)==3);
 assert(ac4_metal_retrypass1269_class(0,1,1)==0);
 assert(ac4_metal_retrypass1269_class(1,1,0)==1);
 assert(ac4_metal_retrypass1269_class(1,0,1)==2);
 assert(ac4_metal_retrypass1269_class(1,0,0)==3);
 assert(ac4_metal_nodrawpass1270_class(0,1,1)==0);
 assert(ac4_metal_nodrawpass1270_class(1,1,0)==1);
 assert(ac4_metal_nodrawpass1270_class(1,0,1)==2);
 assert(ac4_metal_nodrawpass1270_class(1,0,0)==3);
 assert(ac4_metal_census2p31split1271_known(0)==1);
 assert(ac4_metal_census2p31split1271_known(1)==1);
 assert(ac4_metal_census2p31split1271_known(2)==0);
 assert(ac4_metal_census2p31split1271_known(-1)==0);
 assert(ac4_metal_fmtmisspass1272_class(0,1,1)==0);
 assert(ac4_metal_fmtmisspass1272_class(1,1,0)==1);
 assert(ac4_metal_fmtmisspass1272_class(1,0,1)==2);
 assert(ac4_metal_fmtmisspass1272_class(1,0,0)==3);
 assert(ac4_metal_notexpass1273_class(0,1,1)==0);
 assert(ac4_metal_notexpass1273_class(1,1,0)==1);
 assert(ac4_metal_notexpass1273_class(1,0,1)==2);
 assert(ac4_metal_notexpass1273_class(1,0,0)==3);
 assert(ac4_metal_nonblitpass1274_class(0,1,1)==0);
 assert(ac4_metal_nonblitpass1274_class(1,1,0)==1);
 assert(ac4_metal_nonblitpass1274_class(1,0,1)==2);
 assert(ac4_metal_nonblitpass1274_class(1,0,0)==3);
 assert(ac4_metal_census2p32split1275_known(0)==1);
 assert(ac4_metal_census2p32split1275_known(1)==1);
 assert(ac4_metal_census2p32split1275_known(2)==0);
 assert(ac4_metal_census2p32split1275_known(-1)==0);
 assert(ac4_metal_blitprev1276_class(0,1,1)==0);
 assert(ac4_metal_blitprev1276_class(1,1,0)==1);
 assert(ac4_metal_blitprev1276_class(1,0,1)==2);
 assert(ac4_metal_blitprev1276_class(1,0,0)==3);
 assert(ac4_metal_fholdprev1277_class(0,1,1)==0);
 assert(ac4_metal_fholdprev1277_class(1,1,0)==1);
 assert(ac4_metal_fholdprev1277_class(1,0,1)==2);
 assert(ac4_metal_fholdprev1277_class(1,0,0)==3);
 assert(ac4_metal_tornprev1278_class(0,1,1)==0);
 assert(ac4_metal_tornprev1278_class(1,1,0)==1);
 assert(ac4_metal_tornprev1278_class(1,0,1)==2);
 assert(ac4_metal_tornprev1278_class(1,0,0)==3);
 assert(ac4_metal_nwholdprev1279_class(0,1,1)==0);
 assert(ac4_metal_nwholdprev1279_class(1,1,0)==1);
 assert(ac4_metal_nwholdprev1279_class(1,0,1)==2);
 assert(ac4_metal_nwholdprev1279_class(1,0,0)==3);
 assert(ac4_metal_census2p33split1280_known(0)==1);
 assert(ac4_metal_census2p33split1280_known(1)==1);
 assert(ac4_metal_census2p33split1280_known(2)==0);
 assert(ac4_metal_census2p33split1280_known(-1)==0);
 assert(ac4_metal_noencprev1281_class(0,1,1)==0);
 assert(ac4_metal_noencprev1281_class(1,1,0)==1);
 assert(ac4_metal_noencprev1281_class(1,0,1)==2);
 assert(ac4_metal_noencprev1281_class(1,0,0)==3);
 assert(ac4_metal_retryprev1282_class(0,1,1)==0);
 assert(ac4_metal_retryprev1282_class(1,1,0)==1);
 assert(ac4_metal_retryprev1282_class(1,0,1)==2);
 assert(ac4_metal_retryprev1282_class(1,0,0)==3);
 assert(ac4_metal_nodrawprev1283_class(0,1,1)==0);
 assert(ac4_metal_nodrawprev1283_class(1,1,0)==1);
 assert(ac4_metal_nodrawprev1283_class(1,0,1)==2);
 assert(ac4_metal_nodrawprev1283_class(1,0,0)==3);
 assert(ac4_metal_census2p34split1284_known(0)==1);
 assert(ac4_metal_census2p34split1284_known(1)==1);
 assert(ac4_metal_census2p34split1284_known(2)==0);
 assert(ac4_metal_census2p34split1284_known(-1)==0);
 assert(ac4_metal_fmtprev1285_class(0,1,1)==0);
 assert(ac4_metal_fmtprev1285_class(1,1,0)==1);
 assert(ac4_metal_fmtprev1285_class(1,0,1)==2);
 assert(ac4_metal_fmtprev1285_class(1,0,0)==3);
 assert(ac4_metal_notexprev1286_class(0,1,1)==0);
 assert(ac4_metal_notexprev1286_class(1,1,0)==1);
 assert(ac4_metal_notexprev1286_class(1,0,1)==2);
 assert(ac4_metal_notexprev1286_class(1,0,0)==3);
 assert(ac4_metal_nonblitprev1287_class(0,1,1)==0);
 assert(ac4_metal_nonblitprev1287_class(1,1,0)==1);
 assert(ac4_metal_nonblitprev1287_class(1,0,1)==2);
 assert(ac4_metal_nonblitprev1287_class(1,0,0)==3);
 assert(ac4_metal_census2p35split1288_known(0)==1);
 assert(ac4_metal_census2p35split1288_known(1)==1);
 assert(ac4_metal_census2p35split1288_known(2)==0);
 assert(ac4_metal_census2p35split1288_known(-1)==0);
 assert(ac4_metal_blitfault1289_class(0,1,1)==0);
 assert(ac4_metal_blitfault1289_class(1,1,0)==1);
 assert(ac4_metal_blitfault1289_class(1,0,1)==2);
 assert(ac4_metal_blitfault1289_class(1,0,0)==3);
 assert(ac4_metal_fholdfault1290_class(0,1,1)==0);
 assert(ac4_metal_fholdfault1290_class(1,1,0)==1);
 assert(ac4_metal_fholdfault1290_class(1,0,1)==2);
 assert(ac4_metal_fholdfault1290_class(1,0,0)==3);
 assert(ac4_metal_tornfault1291_class(0,1,1)==0);
 assert(ac4_metal_tornfault1291_class(1,1,0)==1);
 assert(ac4_metal_tornfault1291_class(1,0,1)==2);
 assert(ac4_metal_tornfault1291_class(1,0,0)==3);
 assert(ac4_metal_nwholdfault1292_class(0,1,1)==0);
 assert(ac4_metal_nwholdfault1292_class(1,1,0)==1);
 assert(ac4_metal_nwholdfault1292_class(1,0,1)==2);
 assert(ac4_metal_nwholdfault1292_class(1,0,0)==3);
 assert(ac4_metal_census2p36split1293_known(0)==1);
 assert(ac4_metal_census2p36split1293_known(1)==1);
 assert(ac4_metal_census2p36split1293_known(2)==0);
 assert(ac4_metal_census2p36split1293_known(-1)==0);
 assert(ac4_metal_noencfault1294_class(0,1,1)==0);
 assert(ac4_metal_noencfault1294_class(1,1,0)==1);
 assert(ac4_metal_noencfault1294_class(1,0,1)==2);
 assert(ac4_metal_noencfault1294_class(1,0,0)==3);
 assert(ac4_metal_retryfault1295_class(0,1,1)==0);
 assert(ac4_metal_retryfault1295_class(1,1,0)==1);
 assert(ac4_metal_retryfault1295_class(1,0,1)==2);
 assert(ac4_metal_retryfault1295_class(1,0,0)==3);
 assert(ac4_metal_nodrawfault1296_class(0,1,1)==0);
 assert(ac4_metal_nodrawfault1296_class(1,1,0)==1);
 assert(ac4_metal_nodrawfault1296_class(1,0,1)==2);
 assert(ac4_metal_nodrawfault1296_class(1,0,0)==3);
 assert(ac4_metal_census2p37split1297_known(0)==1);
 assert(ac4_metal_census2p37split1297_known(1)==1);
 assert(ac4_metal_census2p37split1297_known(2)==0);
 assert(ac4_metal_census2p37split1297_known(-1)==0);
 assert(ac4_metal_fmtfault1298_class(0,1,1)==0);
 assert(ac4_metal_fmtfault1298_class(1,1,0)==1);
 assert(ac4_metal_fmtfault1298_class(1,0,1)==2);
 assert(ac4_metal_fmtfault1298_class(1,0,0)==3);
 assert(ac4_metal_notexfault1299_class(0,1,1)==0);
 assert(ac4_metal_notexfault1299_class(1,1,0)==1);
 assert(ac4_metal_notexfault1299_class(1,0,1)==2);
 assert(ac4_metal_notexfault1299_class(1,0,0)==3);
 assert(ac4_metal_nonblitfault1300_class(0,1,1)==0);
 assert(ac4_metal_nonblitfault1300_class(1,1,0)==1);
 assert(ac4_metal_nonblitfault1300_class(1,0,1)==2);
 assert(ac4_metal_nonblitfault1300_class(1,0,0)==3);
 assert(ac4_metal_census2p38split1301_known(0)==1);
 assert(ac4_metal_census2p38split1301_known(1)==1);
 assert(ac4_metal_census2p38split1301_known(2)==0);
 assert(ac4_metal_census2p38split1301_known(-1)==0);
 assert(ac4_metal_blitholds1302_class(0,1,1)==0);
 assert(ac4_metal_blitholds1302_class(1,1,0)==1);
 assert(ac4_metal_blitholds1302_class(1,0,1)==2);
 assert(ac4_metal_blitholds1302_class(1,0,0)==3);
 assert(ac4_metal_fholdholds1303_class(0,1,1)==0);
 assert(ac4_metal_fholdholds1303_class(1,1,0)==1);
 assert(ac4_metal_fholdholds1303_class(1,0,1)==2);
 assert(ac4_metal_fholdholds1303_class(1,0,0)==3);
 assert(ac4_metal_tornholds1304_class(0,1,1)==0);
 assert(ac4_metal_tornholds1304_class(1,1,0)==1);
 assert(ac4_metal_tornholds1304_class(1,0,1)==2);
 assert(ac4_metal_tornholds1304_class(1,0,0)==3);
 assert(ac4_metal_nwholdholds1305_class(0,1,1)==0);
 assert(ac4_metal_nwholdholds1305_class(1,1,0)==1);
 assert(ac4_metal_nwholdholds1305_class(1,0,1)==2);
 assert(ac4_metal_nwholdholds1305_class(1,0,0)==3);
 assert(ac4_metal_census2p39split1306_known(0)==1);
 assert(ac4_metal_census2p39split1306_known(1)==1);
 assert(ac4_metal_census2p39split1306_known(2)==0);
 assert(ac4_metal_census2p39split1306_known(-1)==0);
 assert(ac4_metal_noenholds1307_class(0,1,1)==0);
 assert(ac4_metal_noenholds1307_class(1,1,0)==1);
 assert(ac4_metal_noenholds1307_class(1,0,1)==2);
 assert(ac4_metal_noenholds1307_class(1,0,0)==3);
 assert(ac4_metal_retryholds1308_class(0,1,1)==0);
 assert(ac4_metal_retryholds1308_class(1,1,0)==1);
 assert(ac4_metal_retryholds1308_class(1,0,1)==2);
 assert(ac4_metal_retryholds1308_class(1,0,0)==3);
 assert(ac4_metal_nodrawholds1309_class(0,1,1)==0);
 assert(ac4_metal_nodrawholds1309_class(1,1,0)==1);
 assert(ac4_metal_nodrawholds1309_class(1,0,1)==2);
 assert(ac4_metal_nodrawholds1309_class(1,0,0)==3);
 assert(ac4_metal_census2p40split1310_known(0)==1);
 assert(ac4_metal_census2p40split1310_known(1)==1);
 assert(ac4_metal_census2p40split1310_known(2)==0);
 assert(ac4_metal_census2p40split1310_known(-1)==0);
 assert(ac4_metal_fmtholds1311_class(0,1,1)==0);
 assert(ac4_metal_fmtholds1311_class(1,1,0)==1);
 assert(ac4_metal_fmtholds1311_class(1,0,1)==2);
 assert(ac4_metal_fmtholds1311_class(1,0,0)==3);
 assert(ac4_metal_notexholds1312_class(0,1,1)==0);
 assert(ac4_metal_notexholds1312_class(1,1,0)==1);
 assert(ac4_metal_notexholds1312_class(1,0,1)==2);
 assert(ac4_metal_notexholds1312_class(1,0,0)==3);
 assert(ac4_metal_nonblitholds1313_class(0,1,1)==0);
 assert(ac4_metal_nonblitholds1313_class(1,1,0)==1);
 assert(ac4_metal_nonblitholds1313_class(1,0,1)==2);
 assert(ac4_metal_nonblitholds1313_class(1,0,0)==3);
 assert(ac4_metal_census2p41split1314_known(0)==1);
 assert(ac4_metal_census2p41split1314_known(1)==1);
 assert(ac4_metal_census2p41split1314_known(2)==0);
 assert(ac4_metal_census2p41split1314_known(-1)==0);
 assert(ac4_metal_blitstate1315_class(0,1,1)==0);
 assert(ac4_metal_blitstate1315_class(1,1,0)==1);
 assert(ac4_metal_blitstate1315_class(1,0,1)==2);
 assert(ac4_metal_blitstate1315_class(1,0,0)==3);
 assert(ac4_metal_fholdstate1316_class(0,1,1)==0);
 assert(ac4_metal_fholdstate1316_class(1,1,0)==1);
 assert(ac4_metal_fholdstate1316_class(1,0,1)==2);
 assert(ac4_metal_fholdstate1316_class(1,0,0)==3);
 assert(ac4_metal_tornstate1317_class(0,1,1)==0);
 assert(ac4_metal_tornstate1317_class(1,1,0)==1);
 assert(ac4_metal_tornstate1317_class(1,0,1)==2);
 assert(ac4_metal_tornstate1317_class(1,0,0)==3);
 assert(ac4_metal_nwholdstate1318_class(0,1,1)==0);
 assert(ac4_metal_nwholdstate1318_class(1,1,0)==1);
 assert(ac4_metal_nwholdstate1318_class(1,0,1)==2);
 assert(ac4_metal_nwholdstate1318_class(1,0,0)==3);
 assert(ac4_metal_census2p42split1319_known(0)==1);
 assert(ac4_metal_census2p42split1319_known(1)==1);
 assert(ac4_metal_census2p42split1319_known(2)==0);
 assert(ac4_metal_census2p42split1319_known(-1)==0);
 assert(ac4_metal_noencstate1320_class(0,1,1)==0);
 assert(ac4_metal_noencstate1320_class(1,1,0)==1);
 assert(ac4_metal_noencstate1320_class(1,0,1)==2);
 assert(ac4_metal_noencstate1320_class(1,0,0)==3);
 assert(ac4_metal_retrystate1321_class(0,1,1)==0);
 assert(ac4_metal_retrystate1321_class(1,1,0)==1);
 assert(ac4_metal_retrystate1321_class(1,0,1)==2);
 assert(ac4_metal_retrystate1321_class(1,0,0)==3);
 assert(ac4_metal_nodrawstate1322_class(0,1,1)==0);
 assert(ac4_metal_nodrawstate1322_class(1,1,0)==1);
 assert(ac4_metal_nodrawstate1322_class(1,0,1)==2);
 assert(ac4_metal_nodrawstate1322_class(1,0,0)==3);
 assert(ac4_metal_census2p43split1323_known(0)==1);
 assert(ac4_metal_census2p43split1323_known(1)==1);
 assert(ac4_metal_census2p43split1323_known(2)==0);
 assert(ac4_metal_census2p43split1323_known(-1)==0);
 assert(ac4_metal_fmtstate1324_class(0,1,1)==0);
 assert(ac4_metal_fmtstate1324_class(1,1,0)==1);
 assert(ac4_metal_fmtstate1324_class(1,0,1)==2);
 assert(ac4_metal_fmtstate1324_class(1,0,0)==3);
 assert(ac4_metal_notexstate1325_class(0,1,1)==0);
 assert(ac4_metal_notexstate1325_class(1,1,0)==1);
 assert(ac4_metal_notexstate1325_class(1,0,1)==2);
 assert(ac4_metal_notexstate1325_class(1,0,0)==3);
 assert(ac4_metal_nonblitstate1326_class(0,1,1)==0);
 assert(ac4_metal_nonblitstate1326_class(1,1,0)==1);
 assert(ac4_metal_nonblitstate1326_class(1,0,1)==2);
 assert(ac4_metal_nonblitstate1326_class(1,0,0)==3);
 assert(ac4_metal_census2p44split1327_known(0)==1);
 assert(ac4_metal_census2p44split1327_known(1)==1);
 assert(ac4_metal_census2p44split1327_known(2)==0);
 assert(ac4_metal_census2p44split1327_known(-1)==0);
 assert(ac4_metal_blitpd1328_class(0,1,1)==0);
 assert(ac4_metal_blitpd1328_class(1,1,0)==1);
 assert(ac4_metal_blitpd1328_class(1,0,1)==2);
 assert(ac4_metal_blitpd1328_class(1,0,0)==3);
 assert(ac4_metal_fholdpd1329_class(0,1,1)==0);
 assert(ac4_metal_fholdpd1329_class(1,1,0)==1);
 assert(ac4_metal_fholdpd1329_class(1,0,1)==2);
 assert(ac4_metal_fholdpd1329_class(1,0,0)==3);
 assert(ac4_metal_tornpd1330_class(0,1,1)==0);
 assert(ac4_metal_tornpd1330_class(1,1,0)==1);
 assert(ac4_metal_tornpd1330_class(1,0,1)==2);
 assert(ac4_metal_tornpd1330_class(1,0,0)==3);
 assert(ac4_metal_nwholdpd1331_class(0,1,1)==0);
 assert(ac4_metal_nwholdpd1331_class(1,1,0)==1);
 assert(ac4_metal_nwholdpd1331_class(1,0,1)==2);
 assert(ac4_metal_nwholdpd1331_class(1,0,0)==3);
 assert(ac4_metal_census2p45split1332_known(0)==1);
 assert(ac4_metal_census2p45split1332_known(1)==1);
 assert(ac4_metal_census2p45split1332_known(2)==0);
 assert(ac4_metal_census2p45split1332_known(-1)==0);
 assert(ac4_metal_noencpd1333_class(0,1,1)==0);
 assert(ac4_metal_noencpd1333_class(1,1,0)==1);
 assert(ac4_metal_noencpd1333_class(1,0,1)==2);
 assert(ac4_metal_noencpd1333_class(1,0,0)==3);
 assert(ac4_metal_retrypd1334_class(0,1,1)==0);
 assert(ac4_metal_retrypd1334_class(1,1,0)==1);
 assert(ac4_metal_retrypd1334_class(1,0,1)==2);
 assert(ac4_metal_retrypd1334_class(1,0,0)==3);
 assert(ac4_metal_nodrawpd1335_class(0,1,1)==0);
 assert(ac4_metal_nodrawpd1335_class(1,1,0)==1);
 assert(ac4_metal_nodrawpd1335_class(1,0,1)==2);
 assert(ac4_metal_nodrawpd1335_class(1,0,0)==3);
 assert(ac4_metal_census2p46split1336_known(0)==1);
 assert(ac4_metal_census2p46split1336_known(1)==1);
 assert(ac4_metal_census2p46split1336_known(2)==0);
 assert(ac4_metal_census2p46split1336_known(-1)==0);
 assert(ac4_metal_fmtpd1337_class(0,1,1)==0);
 assert(ac4_metal_fmtpd1337_class(1,1,0)==1);
 assert(ac4_metal_fmtpd1337_class(1,0,1)==2);
 assert(ac4_metal_fmtpd1337_class(1,0,0)==3);
 assert(ac4_metal_notexpd1338_class(0,1,1)==0);
 assert(ac4_metal_notexpd1338_class(1,1,0)==1);
 assert(ac4_metal_notexpd1338_class(1,0,1)==2);
 assert(ac4_metal_notexpd1338_class(1,0,0)==3);
 assert(ac4_metal_nonblitpd1339_class(0,1,1)==0);
 assert(ac4_metal_nonblitpd1339_class(1,1,0)==1);
 assert(ac4_metal_nonblitpd1339_class(1,0,1)==2);
 assert(ac4_metal_nonblitpd1339_class(1,0,0)==3);
 assert(ac4_metal_census2p47split1340_known(0)==1);
 assert(ac4_metal_census2p47split1340_known(1)==1);
 assert(ac4_metal_census2p47split1340_known(2)==0);
 assert(ac4_metal_census2p47split1340_known(-1)==0);
 assert(ac4_metal_bliterr1341_class(0,1,1)==0);
 assert(ac4_metal_bliterr1341_class(1,1,0)==1);
 assert(ac4_metal_bliterr1341_class(1,0,1)==2);
 assert(ac4_metal_bliterr1341_class(1,0,0)==3);
 assert(ac4_metal_fholderr1342_class(0,1,1)==0);
 assert(ac4_metal_fholderr1342_class(1,1,0)==1);
 assert(ac4_metal_fholderr1342_class(1,0,1)==2);
 assert(ac4_metal_fholderr1342_class(1,0,0)==3);
 assert(ac4_metal_tornerr1343_class(0,1,1)==0);
 assert(ac4_metal_tornerr1343_class(1,1,0)==1);
 assert(ac4_metal_tornerr1343_class(1,0,1)==2);
 assert(ac4_metal_tornerr1343_class(1,0,0)==3);
 assert(ac4_metal_nwholderr1344_class(0,1,1)==0);
 assert(ac4_metal_nwholderr1344_class(1,1,0)==1);
 assert(ac4_metal_nwholderr1344_class(1,0,1)==2);
 assert(ac4_metal_nwholderr1344_class(1,0,0)==3);
 assert(ac4_metal_census2p48split1345_class(0,1,1)==0);
 assert(ac4_metal_census2p48split1345_class(1,1,0)==1);
 assert(ac4_metal_census2p48split1345_class(1,0,1)==2);
 assert(ac4_metal_census2p48split1345_class(1,0,0)==3);
 assert(ac4_metal_noencerr1346_class(0,1,1)==0);
 assert(ac4_metal_noencerr1346_class(1,1,0)==1);
 assert(ac4_metal_noencerr1346_class(1,0,1)==2);
 assert(ac4_metal_noencerr1346_class(1,0,0)==3);
 assert(ac4_metal_retryerr1347_class(0,1,1)==0);
 assert(ac4_metal_retryerr1347_class(1,1,0)==1);
 assert(ac4_metal_retryerr1347_class(1,0,1)==2);
 assert(ac4_metal_retryerr1347_class(1,0,0)==3);
 assert(ac4_metal_nodrawerr1348_class(0,1,1)==0);
 assert(ac4_metal_nodrawerr1348_class(1,1,0)==1);
 assert(ac4_metal_nodrawerr1348_class(1,0,1)==2);
 assert(ac4_metal_nodrawerr1348_class(1,0,0)==3);
 assert(ac4_metal_census2p49split1349_class(0,1,1)==0);
 assert(ac4_metal_census2p49split1349_class(1,1,0)==1);
 assert(ac4_metal_census2p49split1349_class(1,0,1)==2);
 assert(ac4_metal_census2p49split1349_class(1,0,0)==3);
 assert(ac4_metal_fmterr1350_class(0,1,1)==0);
 assert(ac4_metal_fmterr1350_class(1,1,0)==1);
 assert(ac4_metal_fmterr1350_class(1,0,1)==2);
 assert(ac4_metal_fmterr1350_class(1,0,0)==3);
 assert(ac4_metal_notexerr1351_class(0,1,1)==0);
 assert(ac4_metal_notexerr1351_class(1,1,0)==1);
 assert(ac4_metal_notexerr1351_class(1,0,1)==2);
 assert(ac4_metal_notexerr1351_class(1,0,0)==3);
 assert(ac4_metal_nonbliterr1352_class(0,1,1)==0);
 assert(ac4_metal_nonbliterr1352_class(1,1,0)==1);
 assert(ac4_metal_nonbliterr1352_class(1,0,1)==2);
 assert(ac4_metal_nonbliterr1352_class(1,0,0)==3);
 assert(ac4_metal_census2p50split1353_class(0,1,1)==0);
 assert(ac4_metal_census2p50split1353_class(1,1,0)==1);
 assert(ac4_metal_census2p50split1353_class(1,0,1)==2);
 assert(ac4_metal_census2p50split1353_class(1,0,0)==3);
 assert(ac4_metal_blitq1354_class(0,1,1)==0);
 assert(ac4_metal_blitq1354_class(1,1,0)==1);
 assert(ac4_metal_blitq1354_class(1,0,1)==2);
 assert(ac4_metal_blitq1354_class(1,0,0)==3);
 assert(ac4_metal_fholdq1355_class(0,1,1)==0);
 assert(ac4_metal_fholdq1355_class(1,1,0)==1);
 assert(ac4_metal_fholdq1355_class(1,0,1)==2);
 assert(ac4_metal_fholdq1355_class(1,0,0)==3);
 assert(ac4_metal_tornq1356_class(0,1,1)==0);
 assert(ac4_metal_tornq1356_class(1,1,0)==1);
 assert(ac4_metal_tornq1356_class(1,0,1)==2);
 assert(ac4_metal_tornq1356_class(1,0,0)==3);
 assert(ac4_metal_nwholdq1357_class(0,1,1)==0);
 assert(ac4_metal_nwholdq1357_class(1,1,0)==1);
 assert(ac4_metal_nwholdq1357_class(1,0,1)==2);
 assert(ac4_metal_nwholdq1357_class(1,0,0)==3);
 assert(ac4_metal_census2p51split1358_class(0,1,1)==0);
 assert(ac4_metal_census2p51split1358_class(1,1,0)==1);
 assert(ac4_metal_census2p51split1358_class(1,0,1)==2);
 assert(ac4_metal_census2p51split1358_class(1,0,0)==3);
 assert(ac4_metal_noencq1359_class(0,1,1)==0);
 assert(ac4_metal_noencq1359_class(1,1,0)==1);
 assert(ac4_metal_noencq1359_class(1,0,1)==2);
 assert(ac4_metal_noencq1359_class(1,0,0)==3);
 assert(ac4_metal_retryq1360_class(0,1,1)==0);
 assert(ac4_metal_retryq1360_class(1,1,0)==1);
 assert(ac4_metal_retryq1360_class(1,0,1)==2);
 assert(ac4_metal_retryq1360_class(1,0,0)==3);
 assert(ac4_metal_nodrawq1361_class(0,1,1)==0);
 assert(ac4_metal_nodrawq1361_class(1,1,0)==1);
 assert(ac4_metal_nodrawq1361_class(1,0,1)==2);
 assert(ac4_metal_nodrawq1361_class(1,0,0)==3);
 assert(ac4_metal_census2p52split1362_class(0,1,1)==0);
 assert(ac4_metal_census2p52split1362_class(1,1,0)==1);
 assert(ac4_metal_census2p52split1362_class(1,0,1)==2);
 assert(ac4_metal_census2p52split1362_class(1,0,0)==3);
 assert(ac4_metal_fmtq1363_class(0,1,1)==0);
 assert(ac4_metal_fmtq1363_class(1,1,0)==1);
 assert(ac4_metal_fmtq1363_class(1,0,1)==2);
 assert(ac4_metal_fmtq1363_class(1,0,0)==3);
 assert(ac4_metal_notexq1364_class(0,1,1)==0);
 assert(ac4_metal_notexq1364_class(1,1,0)==1);
 assert(ac4_metal_notexq1364_class(1,0,1)==2);
 assert(ac4_metal_notexq1364_class(1,0,0)==3);
 assert(ac4_metal_nonblitq1365_class(0,1,1)==0);
 assert(ac4_metal_nonblitq1365_class(1,1,0)==1);
 assert(ac4_metal_nonblitq1365_class(1,0,1)==2);
 assert(ac4_metal_nonblitq1365_class(1,0,0)==3);
 assert(ac4_metal_census2p53split1366_class(0,1,1)==0);
 assert(ac4_metal_census2p53split1366_class(1,1,0)==1);
 assert(ac4_metal_census2p53split1366_class(1,0,1)==2);
 assert(ac4_metal_census2p53split1366_class(1,0,0)==3);
 assert(ac4_metal_blitmix1367_class(0,1,1)==0);
 assert(ac4_metal_blitmix1367_class(1,1,0)==1);
 assert(ac4_metal_blitmix1367_class(1,0,1)==2);
 assert(ac4_metal_blitmix1367_class(1,0,0)==3);
 assert(ac4_metal_fholdmix1368_class(0,1,1)==0);
 assert(ac4_metal_fholdmix1368_class(1,1,0)==1);
 assert(ac4_metal_fholdmix1368_class(1,0,1)==2);
 assert(ac4_metal_fholdmix1368_class(1,0,0)==3);
 assert(ac4_metal_tornmix1369_class(0,1,1)==0);
 assert(ac4_metal_tornmix1369_class(1,1,0)==1);
 assert(ac4_metal_tornmix1369_class(1,0,1)==2);
 assert(ac4_metal_tornmix1369_class(1,0,0)==3);
 assert(ac4_metal_nwholdmix1370_class(0,1,1)==0);
 assert(ac4_metal_nwholdmix1370_class(1,1,0)==1);
 assert(ac4_metal_nwholdmix1370_class(1,0,1)==2);
 assert(ac4_metal_nwholdmix1370_class(1,0,0)==3);
 assert(ac4_metal_census2p54split1371_class(0,1,1)==0);
 assert(ac4_metal_census2p54split1371_class(1,1,0)==1);
 assert(ac4_metal_census2p54split1371_class(1,0,1)==2);
 assert(ac4_metal_census2p54split1371_class(1,0,0)==3);
 assert(ac4_metal_noencmix1372_class(0,1,1)==0);
 assert(ac4_metal_noencmix1372_class(1,1,0)==1);
 assert(ac4_metal_noencmix1372_class(1,0,1)==2);
 assert(ac4_metal_noencmix1372_class(1,0,0)==3);
 assert(ac4_metal_retrymix1373_class(0,1,1)==0);
 assert(ac4_metal_retrymix1373_class(1,1,0)==1);
 assert(ac4_metal_retrymix1373_class(1,0,1)==2);
 assert(ac4_metal_retrymix1373_class(1,0,0)==3);
 assert(ac4_metal_nodrawmix1374_class(0,1,1)==0);
 assert(ac4_metal_nodrawmix1374_class(1,1,0)==1);
 assert(ac4_metal_nodrawmix1374_class(1,0,1)==2);
 assert(ac4_metal_nodrawmix1374_class(1,0,0)==3);
 assert(ac4_metal_census2p55split1375_class(0,1,1)==0);
 assert(ac4_metal_census2p55split1375_class(1,1,0)==1);
 assert(ac4_metal_census2p55split1375_class(1,0,1)==2);
 assert(ac4_metal_census2p55split1375_class(1,0,0)==3);
 assert(ac4_metal_fmtmix1376_class(0,1,1)==0);
 assert(ac4_metal_fmtmix1376_class(1,1,0)==1);
 assert(ac4_metal_fmtmix1376_class(1,0,1)==2);
 assert(ac4_metal_fmtmix1376_class(1,0,0)==3);
 assert(ac4_metal_notexmix1377_class(0,1,1)==0);
 assert(ac4_metal_notexmix1377_class(1,1,0)==1);
 assert(ac4_metal_notexmix1377_class(1,0,1)==2);
 assert(ac4_metal_notexmix1377_class(1,0,0)==3);
 assert(ac4_metal_nonblitmix1378_class(0,1,1)==0);
 assert(ac4_metal_nonblitmix1378_class(1,1,0)==1);
 assert(ac4_metal_nonblitmix1378_class(1,0,1)==2);
 assert(ac4_metal_nonblitmix1378_class(1,0,0)==3);
 assert(ac4_metal_census2p56split1379_class(0,1,1)==0);
 assert(ac4_metal_census2p56split1379_class(1,1,0)==1);
 assert(ac4_metal_census2p56split1379_class(1,0,1)==2);
 assert(ac4_metal_census2p56split1379_class(1,0,0)==3);
 assert(ac4_metal_blitprevf1380_class(0,1,1)==0);
 assert(ac4_metal_blitprevf1380_class(1,1,0)==1);
 assert(ac4_metal_blitprevf1380_class(1,0,1)==2);
 assert(ac4_metal_blitprevf1380_class(1,0,0)==3);
 assert(ac4_metal_fholdprevf1381_class(0,1,1)==0);
 assert(ac4_metal_fholdprevf1381_class(1,1,0)==1);
 assert(ac4_metal_fholdprevf1381_class(1,0,1)==2);
 assert(ac4_metal_fholdprevf1381_class(1,0,0)==3);
 assert(ac4_metal_tornprevf1382_class(0,1,1)==0);
 assert(ac4_metal_tornprevf1382_class(1,1,0)==1);
 assert(ac4_metal_tornprevf1382_class(1,0,1)==2);
 assert(ac4_metal_tornprevf1382_class(1,0,0)==3);
 assert(ac4_metal_nwholdprevf1383_class(0,1,1)==0);
 assert(ac4_metal_nwholdprevf1383_class(1,1,0)==1);
 assert(ac4_metal_nwholdprevf1383_class(1,0,1)==2);
 assert(ac4_metal_nwholdprevf1383_class(1,0,0)==3);
 assert(ac4_metal_census2p57split1384_class(0,1,1)==0);
 assert(ac4_metal_census2p57split1384_class(1,1,0)==1);
 assert(ac4_metal_census2p57split1384_class(1,0,1)==2);
 assert(ac4_metal_census2p57split1384_class(1,0,0)==3);
 assert(ac4_metal_noencprevf1385_class(0,1,1)==0);
 assert(ac4_metal_noencprevf1385_class(1,1,0)==1);
 assert(ac4_metal_noencprevf1385_class(1,0,1)==2);
 assert(ac4_metal_noencprevf1385_class(1,0,0)==3);
 assert(ac4_metal_retryprevf1386_class(0,1,1)==0);
 assert(ac4_metal_retryprevf1386_class(1,1,0)==1);
 assert(ac4_metal_retryprevf1386_class(1,0,1)==2);
 assert(ac4_metal_retryprevf1386_class(1,0,0)==3);
 assert(ac4_metal_nodrawprevf1387_class(0,1,1)==0);
 assert(ac4_metal_nodrawprevf1387_class(1,1,0)==1);
 assert(ac4_metal_nodrawprevf1387_class(1,0,1)==2);
 assert(ac4_metal_nodrawprevf1387_class(1,0,0)==3);
 assert(ac4_metal_census2p58split1388_class(0,1,1)==0);
 assert(ac4_metal_census2p58split1388_class(1,1,0)==1);
 assert(ac4_metal_census2p58split1388_class(1,0,1)==2);
 assert(ac4_metal_census2p58split1388_class(1,0,0)==3);
 assert(ac4_metal_fmtprevf1389_class(0,1,1)==0);
 assert(ac4_metal_fmtprevf1389_class(1,1,0)==1);
 assert(ac4_metal_fmtprevf1389_class(1,0,1)==2);
 assert(ac4_metal_fmtprevf1389_class(1,0,0)==3);
 assert(ac4_metal_notexprevf1390_class(0,1,1)==0);
 assert(ac4_metal_notexprevf1390_class(1,1,0)==1);
 assert(ac4_metal_notexprevf1390_class(1,0,1)==2);
 assert(ac4_metal_notexprevf1390_class(1,0,0)==3);
 assert(ac4_metal_nonblitprevf1391_class(0,1,1)==0);
 assert(ac4_metal_nonblitprevf1391_class(1,1,0)==1);
 assert(ac4_metal_nonblitprevf1391_class(1,0,1)==2);
 assert(ac4_metal_nonblitprevf1391_class(1,0,0)==3);
 assert(ac4_metal_census2p59split1392_class(0,1,1)==0);
 assert(ac4_metal_census2p59split1392_class(1,1,0)==1);
 assert(ac4_metal_census2p59split1392_class(1,0,1)==2);
 assert(ac4_metal_census2p59split1392_class(1,0,0)==3);
 assert(ac4_metal_blitseq1393_class(0,1,1)==0);
 assert(ac4_metal_blitseq1393_class(1,1,0)==1);
 assert(ac4_metal_blitseq1393_class(1,0,1)==2);
 assert(ac4_metal_blitseq1393_class(1,0,0)==3);
 assert(ac4_metal_fholdseq1394_class(0,1,1)==0);
 assert(ac4_metal_fholdseq1394_class(1,1,0)==1);
 assert(ac4_metal_fholdseq1394_class(1,0,1)==2);
 assert(ac4_metal_fholdseq1394_class(1,0,0)==3);
 assert(ac4_metal_tornseq1395_class(0,1,1)==0);
 assert(ac4_metal_tornseq1395_class(1,1,0)==1);
 assert(ac4_metal_tornseq1395_class(1,0,1)==2);
 assert(ac4_metal_tornseq1395_class(1,0,0)==3);
 assert(ac4_metal_nwholdseq1396_class(0,1,1)==0);
 assert(ac4_metal_nwholdseq1396_class(1,1,0)==1);
 assert(ac4_metal_nwholdseq1396_class(1,0,1)==2);
 assert(ac4_metal_nwholdseq1396_class(1,0,0)==3);
 assert(ac4_metal_census2p60split1397_class(0,1,1)==0);
 assert(ac4_metal_census2p60split1397_class(1,1,0)==1);
 assert(ac4_metal_census2p60split1397_class(1,0,1)==2);
 assert(ac4_metal_census2p60split1397_class(1,0,0)==3);
 assert(ac4_metal_noencseq1398_class(0,1,1)==0);
 assert(ac4_metal_noencseq1398_class(1,1,0)==1);
 assert(ac4_metal_noencseq1398_class(1,0,1)==2);
 assert(ac4_metal_noencseq1398_class(1,0,0)==3);
 assert(ac4_metal_retryseq1399_class(0,1,1)==0);
 assert(ac4_metal_retryseq1399_class(1,1,0)==1);
 assert(ac4_metal_retryseq1399_class(1,0,1)==2);
 assert(ac4_metal_retryseq1399_class(1,0,0)==3);
 assert(ac4_metal_nodrawseq1400_class(0,1,1)==0);
 assert(ac4_metal_nodrawseq1400_class(1,1,0)==1);
 assert(ac4_metal_nodrawseq1400_class(1,0,1)==2);
 assert(ac4_metal_nodrawseq1400_class(1,0,0)==3);
 assert(ac4_metal_census2p61split1401_class(0,1,1)==0);
 assert(ac4_metal_census2p61split1401_class(1,1,0)==1);
 assert(ac4_metal_census2p61split1401_class(1,0,1)==2);
 assert(ac4_metal_census2p61split1401_class(1,0,0)==3);
 assert(ac4_metal_fmtseq1402_class(0,1,1)==0);
 assert(ac4_metal_fmtseq1402_class(1,1,0)==1);
 assert(ac4_metal_fmtseq1402_class(1,0,1)==2);
 assert(ac4_metal_fmtseq1402_class(1,0,0)==3);
 assert(ac4_metal_notexseq1403_class(0,1,1)==0);
 assert(ac4_metal_notexseq1403_class(1,1,0)==1);
 assert(ac4_metal_notexseq1403_class(1,0,1)==2);
 assert(ac4_metal_notexseq1403_class(1,0,0)==3);
 assert(ac4_metal_nonblitseq1404_class(0,1,1)==0);
 assert(ac4_metal_nonblitseq1404_class(1,1,0)==1);
 assert(ac4_metal_nonblitseq1404_class(1,0,1)==2);
 assert(ac4_metal_nonblitseq1404_class(1,0,0)==3);
 assert(ac4_metal_census2p62split1405_class(0,1,1)==0);
 assert(ac4_metal_census2p62split1405_class(1,1,0)==1);
 assert(ac4_metal_census2p62split1405_class(1,0,1)==2);
 assert(ac4_metal_census2p62split1405_class(1,0,0)==3);
 assert(ac4_metal_blitage1406_class(0,1,1)==0);
 assert(ac4_metal_blitage1406_class(1,1,0)==1);
 assert(ac4_metal_blitage1406_class(1,0,1)==2);
 assert(ac4_metal_blitage1406_class(1,0,0)==3);
 assert(ac4_metal_fholdage1407_class(0,1,1)==0);
 assert(ac4_metal_fholdage1407_class(1,1,0)==1);
 assert(ac4_metal_fholdage1407_class(1,0,1)==2);
 assert(ac4_metal_fholdage1407_class(1,0,0)==3);
 assert(ac4_metal_tornage1408_class(0,1,1)==0);
 assert(ac4_metal_tornage1408_class(1,1,0)==1);
 assert(ac4_metal_tornage1408_class(1,0,1)==2);
 assert(ac4_metal_tornage1408_class(1,0,0)==3);
 assert(ac4_metal_nwholdage1409_class(0,1,1)==0);
 assert(ac4_metal_nwholdage1409_class(1,1,0)==1);
 assert(ac4_metal_nwholdage1409_class(1,0,1)==2);
 assert(ac4_metal_nwholdage1409_class(1,0,0)==3);
 assert(ac4_metal_census2p63split1410_class(0,1,1)==0);
 assert(ac4_metal_census2p63split1410_class(1,1,0)==1);
 assert(ac4_metal_census2p63split1410_class(1,0,1)==2);
 assert(ac4_metal_census2p63split1410_class(1,0,0)==3);
 assert(ac4_metal_noencage1411_class(0,1,1)==0);
 assert(ac4_metal_noencage1411_class(1,1,0)==1);
 assert(ac4_metal_noencage1411_class(1,0,1)==2);
 assert(ac4_metal_noencage1411_class(1,0,0)==3);
 assert(ac4_metal_retryage1412_class(0,1,1)==0);
 assert(ac4_metal_retryage1412_class(1,1,0)==1);
 assert(ac4_metal_retryage1412_class(1,0,1)==2);
 assert(ac4_metal_retryage1412_class(1,0,0)==3);
 assert(ac4_metal_nodrawage1413_class(0,1,1)==0);
 assert(ac4_metal_nodrawage1413_class(1,1,0)==1);
 assert(ac4_metal_nodrawage1413_class(1,0,1)==2);
 assert(ac4_metal_nodrawage1413_class(1,0,0)==3);
 assert(ac4_metal_census2p64split1414_class(0,1,1)==0);
 assert(ac4_metal_census2p64split1414_class(1,1,0)==1);
 assert(ac4_metal_census2p64split1414_class(1,0,1)==2);
 assert(ac4_metal_census2p64split1414_class(1,0,0)==3);
 assert(ac4_metal_fmtage1415_class(0,1,1)==0);
 assert(ac4_metal_fmtage1415_class(1,1,0)==1);
 assert(ac4_metal_fmtage1415_class(1,0,1)==2);
 assert(ac4_metal_fmtage1415_class(1,0,0)==3);
 assert(ac4_metal_notexage1416_class(0,1,1)==0);
 assert(ac4_metal_notexage1416_class(1,1,0)==1);
 assert(ac4_metal_notexage1416_class(1,0,1)==2);
 assert(ac4_metal_notexage1416_class(1,0,0)==3);
 assert(ac4_metal_nonblitage1417_class(0,1,1)==0);
 assert(ac4_metal_nonblitage1417_class(1,1,0)==1);
 assert(ac4_metal_nonblitage1417_class(1,0,1)==2);
 assert(ac4_metal_nonblitage1417_class(1,0,0)==3);
 assert(ac4_metal_census2p65split1418_known(0)==1);
 assert(ac4_metal_census2p65split1418_known(1)==1);
 assert(ac4_metal_census2p65split1418_known(2)==0);
 assert(ac4_metal_census2p65split1418_known(-1)==0);
 assert(ac4_metal_blitgap1419_class(0,1,1)==0);
 assert(ac4_metal_blitgap1419_class(1,1,0)==1);
 assert(ac4_metal_blitgap1419_class(1,0,1)==2);
 assert(ac4_metal_blitgap1419_class(1,0,0)==3);
 assert(ac4_metal_fholdgap1420_class(0,1,1)==0);
 assert(ac4_metal_fholdgap1420_class(1,1,0)==1);
 assert(ac4_metal_fholdgap1420_class(1,0,1)==2);
 assert(ac4_metal_fholdgap1420_class(1,0,0)==3);
 assert(ac4_metal_torngap1421_class(0,1,1)==0);
 assert(ac4_metal_torngap1421_class(1,1,0)==1);
 assert(ac4_metal_torngap1421_class(1,0,1)==2);
 assert(ac4_metal_torngap1421_class(1,0,0)==3);
 assert(ac4_metal_nwholdgap1422_class(0,1,1)==0);
 assert(ac4_metal_nwholdgap1422_class(1,1,0)==1);
 assert(ac4_metal_nwholdgap1422_class(1,0,1)==2);
 assert(ac4_metal_nwholdgap1422_class(1,0,0)==3);
 assert(ac4_metal_census2p66split1423_class(0,1,1)==0);
 assert(ac4_metal_census2p66split1423_class(1,1,0)==1);
 assert(ac4_metal_census2p66split1423_class(1,0,1)==2);
 assert(ac4_metal_census2p66split1423_class(1,0,0)==3);
 assert(ac4_metal_noencgap1424_class(0,1,1)==0);
 assert(ac4_metal_noencgap1424_class(1,1,0)==1);
 assert(ac4_metal_noencgap1424_class(1,0,1)==2);
 assert(ac4_metal_noencgap1424_class(1,0,0)==3);
 assert(ac4_metal_retrygap1425_class(0,1,1)==0);
 assert(ac4_metal_retrygap1425_class(1,1,0)==1);
 assert(ac4_metal_retrygap1425_class(1,0,1)==2);
 assert(ac4_metal_retrygap1425_class(1,0,0)==3);
 assert(ac4_metal_nodrawgap1426_class(0,1,1)==0);
 assert(ac4_metal_nodrawgap1426_class(1,1,0)==1);
 assert(ac4_metal_nodrawgap1426_class(1,0,1)==2);
 assert(ac4_metal_nodrawgap1426_class(1,0,0)==3);
 assert(ac4_metal_census2p67split1427_class(0,1,1)==0);
 assert(ac4_metal_census2p67split1427_class(1,1,0)==1);
 assert(ac4_metal_census2p67split1427_class(1,0,1)==2);
 assert(ac4_metal_census2p67split1427_class(1,0,0)==3);
 assert(ac4_metal_fmtgap1428_class(0,1,1)==0);
 assert(ac4_metal_fmtgap1428_class(1,1,0)==1);
 assert(ac4_metal_fmtgap1428_class(1,0,1)==2);
 assert(ac4_metal_fmtgap1428_class(1,0,0)==3);
 assert(ac4_metal_notexgap1429_class(0,1,1)==0);
 assert(ac4_metal_notexgap1429_class(1,1,0)==1);
 assert(ac4_metal_notexgap1429_class(1,0,1)==2);
 assert(ac4_metal_notexgap1429_class(1,0,0)==3);
 assert(ac4_metal_nonblitgap1430_class(0,1,1)==0);
 assert(ac4_metal_nonblitgap1430_class(1,1,0)==1);
 assert(ac4_metal_nonblitgap1430_class(1,0,1)==2);
 assert(ac4_metal_nonblitgap1430_class(1,0,0)==3);
 assert(ac4_metal_census2p68split1431_class(0,1,1)==0);
 assert(ac4_metal_census2p68split1431_class(1,1,0)==1);
 assert(ac4_metal_census2p68split1431_class(1,0,1)==2);
 assert(ac4_metal_census2p68split1431_class(1,0,0)==3);
 assert(ac4_metal_blitgapage1432_class(0,1,1)==0);
 assert(ac4_metal_blitgapage1432_class(1,1,0)==1);
 assert(ac4_metal_blitgapage1432_class(1,0,1)==2);
 assert(ac4_metal_blitgapage1432_class(1,0,0)==3);
 assert(ac4_metal_fholdgapage1433_class(0,1,1)==0);
 assert(ac4_metal_fholdgapage1433_class(1,1,0)==1);
 assert(ac4_metal_fholdgapage1433_class(1,0,1)==2);
 assert(ac4_metal_fholdgapage1433_class(1,0,0)==3);
 assert(ac4_metal_torngapage1434_class(0,1,1)==0);
 assert(ac4_metal_torngapage1434_class(1,1,0)==1);
 assert(ac4_metal_torngapage1434_class(1,0,1)==2);
 assert(ac4_metal_torngapage1434_class(1,0,0)==3);
 assert(ac4_metal_nwholdgapage1435_class(0,1,1)==0);
 assert(ac4_metal_nwholdgapage1435_class(1,1,0)==1);
 assert(ac4_metal_nwholdgapage1435_class(1,0,1)==2);
 assert(ac4_metal_nwholdgapage1435_class(1,0,0)==3);
 assert(ac4_metal_census2p69split1436_known(0)==1);
 assert(ac4_metal_census2p69split1436_known(1)==1);
 assert(ac4_metal_census2p69split1436_known(2)==0);
 assert(ac4_metal_census2p69split1436_known(-1)==0);
 assert(ac4_metal_noencgapage1437_class(0,1,1)==0);
 assert(ac4_metal_noencgapage1437_class(1,1,0)==1);
 assert(ac4_metal_noencgapage1437_class(1,0,1)==2);
 assert(ac4_metal_noencgapage1437_class(1,0,0)==3);
 assert(ac4_metal_retrygapage1438_class(0,1,1)==0);
 assert(ac4_metal_retrygapage1438_class(1,1,0)==1);
 assert(ac4_metal_retrygapage1438_class(1,0,1)==2);
 assert(ac4_metal_retrygapage1438_class(1,0,0)==3);
 assert(ac4_metal_nodrawgapage1439_class(0,1,1)==0);
 assert(ac4_metal_nodrawgapage1439_class(1,1,0)==1);
 assert(ac4_metal_nodrawgapage1439_class(1,0,1)==2);
 assert(ac4_metal_nodrawgapage1439_class(1,0,0)==3);
 assert(ac4_metal_census2p70split1440_known(0)==1);
 assert(ac4_metal_census2p70split1440_known(1)==1);
 assert(ac4_metal_census2p70split1440_known(2)==0);
 assert(ac4_metal_census2p70split1440_known(-1)==0);
 assert(ac4_metal_fmtgapage1441_class(0,1,1)==0);
 assert(ac4_metal_fmtgapage1441_class(1,1,0)==1);
 assert(ac4_metal_fmtgapage1441_class(1,0,1)==2);
 assert(ac4_metal_fmtgapage1441_class(1,0,0)==3);
 assert(ac4_metal_notexgapage1442_class(0,1,1)==0);
 assert(ac4_metal_notexgapage1442_class(1,1,0)==1);
 assert(ac4_metal_notexgapage1442_class(1,0,1)==2);
 assert(ac4_metal_notexgapage1442_class(1,0,0)==3);
 assert(ac4_metal_nonblitgapage1443_class(0,1,1)==0);
 assert(ac4_metal_nonblitgapage1443_class(1,1,0)==1);
 assert(ac4_metal_nonblitgapage1443_class(1,0,1)==2);
 assert(ac4_metal_nonblitgapage1443_class(1,0,0)==3);
 assert(ac4_metal_census2p71split1444_class(0,1,1)==0);
 assert(ac4_metal_census2p71split1444_class(1,1,0)==1);
 assert(ac4_metal_census2p71split1444_class(1,0,1)==2);
 assert(ac4_metal_census2p71split1444_class(1,0,0)==3);
 assert(ac4_metal_blitprevmix1445_class(0,1,1)==0);
 assert(ac4_metal_blitprevmix1445_class(1,1,0)==1);
 assert(ac4_metal_blitprevmix1445_class(1,0,1)==2);
 assert(ac4_metal_blitprevmix1445_class(1,0,0)==3);
 assert(ac4_metal_fholdprevmix1446_class(0,1,1)==0);
 assert(ac4_metal_fholdprevmix1446_class(1,1,0)==1);
 assert(ac4_metal_fholdprevmix1446_class(1,0,1)==2);
 assert(ac4_metal_fholdprevmix1446_class(1,0,0)==3);
 assert(ac4_metal_tornprevmix1447_class(0,1,1)==0);
 assert(ac4_metal_tornprevmix1447_class(1,1,0)==1);
 assert(ac4_metal_tornprevmix1447_class(1,0,1)==2);
 assert(ac4_metal_tornprevmix1447_class(1,0,0)==3);
 assert(ac4_metal_nwholdprevmix1448_class(0,1,1)==0);
 assert(ac4_metal_nwholdprevmix1448_class(1,1,0)==1);
 assert(ac4_metal_nwholdprevmix1448_class(1,0,1)==2);
 assert(ac4_metal_nwholdprevmix1448_class(1,0,0)==3);
 assert(ac4_metal_census2p72split1449_class(0,1,1)==0);
 assert(ac4_metal_census2p72split1449_class(1,1,0)==1);
 assert(ac4_metal_census2p72split1449_class(1,0,1)==2);
 assert(ac4_metal_census2p72split1449_class(1,0,0)==3);
 assert(ac4_metal_noencprevmix1450_class(0,1,1)==0);
 assert(ac4_metal_noencprevmix1450_class(1,1,0)==1);
 assert(ac4_metal_noencprevmix1450_class(1,0,1)==2);
 assert(ac4_metal_noencprevmix1450_class(1,0,0)==3);
 assert(ac4_metal_retryprevmix1451_class(0,1,1)==0);
 assert(ac4_metal_retryprevmix1451_class(1,1,0)==1);
 assert(ac4_metal_retryprevmix1451_class(1,0,1)==2);
 assert(ac4_metal_retryprevmix1451_class(1,0,0)==3);
 assert(ac4_metal_nodrawprevmix1452_class(0,1,1)==0);
 assert(ac4_metal_nodrawprevmix1452_class(1,1,0)==1);
 assert(ac4_metal_nodrawprevmix1452_class(1,0,1)==2);
 assert(ac4_metal_nodrawprevmix1452_class(1,0,0)==3);
 assert(ac4_metal_census2p73split1453_class(0,1,1)==0);
 assert(ac4_metal_census2p73split1453_class(1,1,0)==1);
 assert(ac4_metal_census2p73split1453_class(1,0,1)==2);
 assert(ac4_metal_census2p73split1453_class(1,0,0)==3);
 assert(ac4_metal_census2p74split1453_class(0,1,1)==0);
 assert(ac4_metal_census2p74split1453_class(1,1,0)==1);
 assert(ac4_metal_census2p74split1453_class(1,0,1)==2);
 assert(ac4_metal_census2p74split1453_class(1,0,0)==3);
 assert(ac4_metal_fmtprevmix1454_class(0,1,1)==0);
 assert(ac4_metal_fmtprevmix1454_class(1,1,0)==1);
 assert(ac4_metal_fmtprevmix1454_class(1,0,1)==2);
 assert(ac4_metal_fmtprevmix1454_class(1,0,0)==3);
 assert(ac4_metal_notexprevmix1455_class(0,1,1)==0);
 assert(ac4_metal_notexprevmix1455_class(1,1,0)==1);
 assert(ac4_metal_notexprevmix1455_class(1,0,1)==2);
 assert(ac4_metal_notexprevmix1455_class(1,0,0)==3);
 assert(ac4_metal_nonblitprevmix1456_class(0,1,1)==0);
 assert(ac4_metal_nonblitprevmix1456_class(1,1,0)==1);
 assert(ac4_metal_nonblitprevmix1456_class(1,0,1)==2);
 assert(ac4_metal_nonblitprevmix1456_class(1,0,0)==3);
 assert(ac4_metal_blitprevdepth1457_class(0,1,1)==0);
 assert(ac4_metal_blitprevdepth1457_class(1,1,0)==1);
 assert(ac4_metal_blitprevdepth1457_class(1,0,1)==2);
 assert(ac4_metal_blitprevdepth1457_class(1,0,0)==3);
 assert(ac4_metal_fholdprevdepth1458_class(0,1,1)==0);
 assert(ac4_metal_fholdprevdepth1458_class(1,1,0)==1);
 assert(ac4_metal_fholdprevdepth1458_class(1,0,1)==2);
 assert(ac4_metal_fholdprevdepth1458_class(1,0,0)==3);
 assert(ac4_metal_census2p75split1459_class(0,1,1)==0);
 assert(ac4_metal_census2p75split1459_class(1,1,0)==1);
 assert(ac4_metal_census2p75split1459_class(1,0,1)==2);
 assert(ac4_metal_census2p75split1459_class(1,0,0)==3);
 assert(ac4_metal_tornprevdepth1460_class(0,1,1)==0);
 assert(ac4_metal_tornprevdepth1460_class(1,1,0)==1);
 assert(ac4_metal_tornprevdepth1460_class(1,0,1)==2);
 assert(ac4_metal_tornprevdepth1460_class(1,0,0)==3);
 assert(ac4_metal_nwholdprevdepth1461_class(0,1,1)==0);
 assert(ac4_metal_nwholdprevdepth1461_class(1,1,0)==1);
 assert(ac4_metal_nwholdprevdepth1461_class(1,0,1)==2);
 assert(ac4_metal_nwholdprevdepth1461_class(1,0,0)==3);
 assert(ac4_metal_noencprevdepth1462_class(0,1,1)==0);
 assert(ac4_metal_noencprevdepth1462_class(1,1,0)==1);
 assert(ac4_metal_noencprevdepth1462_class(1,0,1)==2);
 assert(ac4_metal_noencprevdepth1462_class(1,0,0)==3);
 assert(ac4_metal_census2p76split1463_class(0,1,1)==0);
 assert(ac4_metal_census2p76split1463_class(1,1,0)==1);
 assert(ac4_metal_census2p76split1463_class(1,0,1)==2);
 assert(ac4_metal_census2p76split1463_class(1,0,0)==3);
 assert(ac4_metal_retryprevdepth1464_class(0,1,1)==0);
 assert(ac4_metal_retryprevdepth1464_class(1,1,0)==1);
 assert(ac4_metal_retryprevdepth1464_class(1,0,1)==2);
 assert(ac4_metal_retryprevdepth1464_class(1,0,0)==3);
 assert(ac4_metal_nodrawprevdepth1465_class(0,1,1)==0);
 assert(ac4_metal_nodrawprevdepth1465_class(1,1,0)==1);
 assert(ac4_metal_nodrawprevdepth1465_class(1,0,1)==2);
 assert(ac4_metal_nodrawprevdepth1465_class(1,0,0)==3);
 assert(ac4_metal_fmtprevdepth1466_class(0,1,1)==0);
 assert(ac4_metal_fmtprevdepth1466_class(1,1,0)==1);
 assert(ac4_metal_fmtprevdepth1466_class(1,0,1)==2);
 assert(ac4_metal_fmtprevdepth1466_class(1,0,0)==3);
 assert(ac4_metal_notexprevdepth1467_class(0,1,1)==0);
 assert(ac4_metal_notexprevdepth1467_class(1,1,0)==1);
 assert(ac4_metal_notexprevdepth1467_class(1,0,1)==2);
 assert(ac4_metal_notexprevdepth1467_class(1,0,0)==3);
 assert(ac4_metal_census2p77split1468_class(0,1,1)==0);
 assert(ac4_metal_census2p77split1468_class(1,1,0)==1);
 assert(ac4_metal_census2p77split1468_class(1,0,1)==2);
 assert(ac4_metal_census2p77split1468_class(1,0,0)==3);
 assert(ac4_metal_nonblitprevdepth1469_class(0,1,1)==0);
 assert(ac4_metal_nonblitprevdepth1469_class(1,1,0)==1);
 assert(ac4_metal_nonblitprevdepth1469_class(1,0,1)==2);
 assert(ac4_metal_nonblitprevdepth1469_class(1,0,0)==3);
 assert(ac4_metal_blitcurdepth1470_class(0,1,1)==0);
 assert(ac4_metal_blitcurdepth1470_class(1,1,0)==1);
 assert(ac4_metal_blitcurdepth1470_class(1,0,1)==2);
 assert(ac4_metal_blitcurdepth1470_class(1,0,0)==3);
 assert(ac4_metal_fholdcurdepth1471_class(0,1,1)==0);
 assert(ac4_metal_fholdcurdepth1471_class(1,1,0)==1);
 assert(ac4_metal_fholdcurdepth1471_class(1,0,1)==2);
 assert(ac4_metal_fholdcurdepth1471_class(1,0,0)==3);
 assert(ac4_metal_census2p78split1472_class(0,1,1)==0);
 assert(ac4_metal_census2p78split1472_class(1,1,0)==1);
 assert(ac4_metal_census2p78split1472_class(1,0,1)==2);
 assert(ac4_metal_census2p78split1472_class(1,0,0)==3);
 assert(ac4_metal_torncurdepth1473_class(0,1,1)==0);
 assert(ac4_metal_torncurdepth1473_class(1,1,0)==1);
 assert(ac4_metal_torncurdepth1473_class(1,0,1)==2);
 assert(ac4_metal_torncurdepth1473_class(1,0,0)==3);
 assert(ac4_metal_nwholdcurdepth1474_class(0,1,1)==0);
 assert(ac4_metal_nwholdcurdepth1474_class(1,1,0)==1);
 assert(ac4_metal_nwholdcurdepth1474_class(1,0,1)==2);
 assert(ac4_metal_nwholdcurdepth1474_class(1,0,0)==3);
 assert(ac4_metal_noenccurdepth1475_class(0,1,1)==0);
 assert(ac4_metal_noenccurdepth1475_class(1,1,0)==1);
 assert(ac4_metal_noenccurdepth1475_class(1,0,1)==2);
 assert(ac4_metal_noenccurdepth1475_class(1,0,0)==3);
 assert(ac4_metal_retrycurdepth1476_class(0,1,1)==0);
 assert(ac4_metal_retrycurdepth1476_class(1,1,0)==1);
 assert(ac4_metal_retrycurdepth1476_class(1,0,1)==2);
 assert(ac4_metal_retrycurdepth1476_class(1,0,0)==3);
 assert(ac4_metal_census2p79split1477_class(0,1,1)==0);
 assert(ac4_metal_census2p79split1477_class(1,1,0)==1);
 assert(ac4_metal_census2p79split1477_class(1,0,1)==2);
 assert(ac4_metal_census2p79split1477_class(1,0,0)==3);
 assert(ac4_metal_nodrawcurdepth1478_class(0,1,1)==0);
 assert(ac4_metal_nodrawcurdepth1478_class(1,1,0)==1);
 assert(ac4_metal_nodrawcurdepth1478_class(1,0,1)==2);
 assert(ac4_metal_nodrawcurdepth1478_class(1,0,0)==3);
 assert(ac4_metal_fmtcurdepth1479_class(0,1,1)==0);
 assert(ac4_metal_fmtcurdepth1479_class(1,1,0)==1);
 assert(ac4_metal_fmtcurdepth1479_class(1,0,1)==2);
 assert(ac4_metal_fmtcurdepth1479_class(1,0,0)==3);
 assert(ac4_metal_notexcurdepth1480_class(0,1,1)==0);
 assert(ac4_metal_notexcurdepth1480_class(1,1,0)==1);
 assert(ac4_metal_notexcurdepth1480_class(1,0,1)==2);
 assert(ac4_metal_notexcurdepth1480_class(1,0,0)==3);
 assert(ac4_metal_census2p80split1481_class(0,1,1)==0);
 assert(ac4_metal_census2p80split1481_class(1,1,0)==1);
 assert(ac4_metal_census2p80split1481_class(1,0,1)==2);
 assert(ac4_metal_census2p80split1481_class(1,0,0)==3);
 assert(ac4_metal_nonblitcurdepth1482_class(0,1,1)==0);
 assert(ac4_metal_nonblitcurdepth1482_class(1,1,0)==1);
 assert(ac4_metal_nonblitcurdepth1482_class(1,0,1)==2);
 assert(ac4_metal_nonblitcurdepth1482_class(1,0,0)==3);
 assert(ac4_metal_blitcurmix1483_class(0,1,1)==0);
 assert(ac4_metal_blitcurmix1483_class(1,1,0)==1);
 assert(ac4_metal_blitcurmix1483_class(1,0,1)==2);
 assert(ac4_metal_blitcurmix1483_class(1,0,0)==3);
 assert(ac4_metal_fholdcurmix1484_class(0,1,1)==0);
 assert(ac4_metal_fholdcurmix1484_class(1,1,0)==1);
 assert(ac4_metal_fholdcurmix1484_class(1,0,1)==2);
 assert(ac4_metal_fholdcurmix1484_class(1,0,0)==3);
 assert(ac4_metal_census2p81split1485_class(0,1,1)==0);
 assert(ac4_metal_census2p81split1485_class(1,1,0)==1);
 assert(ac4_metal_census2p81split1485_class(1,0,1)==2);
 assert(ac4_metal_census2p81split1485_class(1,0,0)==3);
 assert(ac4_metal_torncurmix1486_class(0,1,1)==0);
 assert(ac4_metal_torncurmix1486_class(1,1,0)==1);
 assert(ac4_metal_torncurmix1486_class(1,0,1)==2);
 assert(ac4_metal_torncurmix1486_class(1,0,0)==3);
 assert(ac4_metal_nwholdcurmix1487_class(0,1,1)==0);
 assert(ac4_metal_nwholdcurmix1487_class(1,1,0)==1);
 assert(ac4_metal_nwholdcurmix1487_class(1,0,1)==2);
 assert(ac4_metal_nwholdcurmix1487_class(1,0,0)==3);
 assert(ac4_metal_noenccurmix1488_class(0,1,1)==0);
 assert(ac4_metal_noenccurmix1488_class(1,1,0)==1);
 assert(ac4_metal_noenccurmix1488_class(1,0,1)==2);
 assert(ac4_metal_noenccurmix1488_class(1,0,0)==3);
 assert(ac4_metal_retrycurmix1489_class(0,1,1)==0);
 assert(ac4_metal_retrycurmix1489_class(1,1,0)==1);
 assert(ac4_metal_retrycurmix1489_class(1,0,1)==2);
 assert(ac4_metal_retrycurmix1489_class(1,0,0)==3);
 assert(ac4_metal_census2p82split1490_class(0,1,1)==0);
 assert(ac4_metal_census2p82split1490_class(1,1,0)==1);
 assert(ac4_metal_census2p82split1490_class(1,0,1)==2);
 assert(ac4_metal_census2p82split1490_class(1,0,0)==3);
 assert(ac4_metal_nodrawcurmix1491_class(0,1,1)==0);
 assert(ac4_metal_nodrawcurmix1491_class(1,1,0)==1);
 assert(ac4_metal_nodrawcurmix1491_class(1,0,1)==2);
 assert(ac4_metal_nodrawcurmix1491_class(1,0,0)==3);
 assert(ac4_metal_fmtcurmix1492_class(0,1,1)==0);
 assert(ac4_metal_fmtcurmix1492_class(1,1,0)==1);
 assert(ac4_metal_fmtcurmix1492_class(1,0,1)==2);
 assert(ac4_metal_fmtcurmix1492_class(1,0,0)==3);
 assert(ac4_metal_notexcurmix1493_class(0,1,1)==0);
 assert(ac4_metal_notexcurmix1493_class(1,1,0)==1);
 assert(ac4_metal_notexcurmix1493_class(1,0,1)==2);
 assert(ac4_metal_notexcurmix1493_class(1,0,0)==3);
 assert(ac4_metal_census2p83split1494_class(0,1,1)==0);
 assert(ac4_metal_census2p83split1494_class(1,1,0)==1);
 assert(ac4_metal_census2p83split1494_class(1,0,1)==2);
 assert(ac4_metal_census2p83split1494_class(1,0,0)==3);
 assert(ac4_metal_nonblitcurmix1495_class(0,1,1)==0);
 assert(ac4_metal_nonblitcurmix1495_class(1,1,0)==1);
 assert(ac4_metal_nonblitcurmix1495_class(1,0,1)==2);
 assert(ac4_metal_nonblitcurmix1495_class(1,0,0)==3);
 assert(ac4_metal_blitcurzero1496_class(0,1,1)==0);
 assert(ac4_metal_blitcurzero1496_class(1,1,0)==1);
 assert(ac4_metal_blitcurzero1496_class(1,0,1)==2);
 assert(ac4_metal_blitcurzero1496_class(1,0,0)==3);
 assert(ac4_metal_fholdcurzero1497_class(0,1,1)==0);
 assert(ac4_metal_fholdcurzero1497_class(1,1,0)==1);
 assert(ac4_metal_fholdcurzero1497_class(1,0,1)==2);
 assert(ac4_metal_fholdcurzero1497_class(1,0,0)==3);
 assert(ac4_metal_census2p84split1498_class(0,1,1)==0);
 assert(ac4_metal_census2p84split1498_class(1,1,0)==1);
 assert(ac4_metal_census2p84split1498_class(1,0,1)==2);
 assert(ac4_metal_census2p84split1498_class(1,0,0)==3);
 assert(ac4_metal_torncurzero1499_class(0,1,1)==0);
 assert(ac4_metal_torncurzero1499_class(1,1,0)==1);
 assert(ac4_metal_torncurzero1499_class(1,0,1)==2);
 assert(ac4_metal_torncurzero1499_class(1,0,0)==3);
 assert(ac4_metal_nwholdcurzero1500_class(0,1,1)==0);
 assert(ac4_metal_nwholdcurzero1500_class(1,1,0)==1);
 assert(ac4_metal_nwholdcurzero1500_class(1,0,1)==2);
 assert(ac4_metal_nwholdcurzero1500_class(1,0,0)==3);
 assert(ac4_metal_noenccurzero1501_class(0,1,1)==0);
 assert(ac4_metal_noenccurzero1501_class(1,1,0)==1);
 assert(ac4_metal_noenccurzero1501_class(1,0,1)==2);
 assert(ac4_metal_noenccurzero1501_class(1,0,0)==3);
 assert(ac4_metal_retrycurzero1502_class(0,1,1)==0);
 assert(ac4_metal_retrycurzero1502_class(1,1,0)==1);
 assert(ac4_metal_retrycurzero1502_class(1,0,1)==2);
 assert(ac4_metal_retrycurzero1502_class(1,0,0)==3);
 assert(ac4_metal_census2p85split1503_class(0,1,1)==0);
 assert(ac4_metal_census2p85split1503_class(1,1,0)==1);
 assert(ac4_metal_census2p85split1503_class(1,0,1)==2);
 assert(ac4_metal_census2p85split1503_class(1,0,0)==3);
 assert(ac4_metal_nodrawcurzero1504_class(0,1,1)==0);
 assert(ac4_metal_nodrawcurzero1504_class(1,1,0)==1);
 assert(ac4_metal_nodrawcurzero1504_class(1,0,1)==2);
 assert(ac4_metal_nodrawcurzero1504_class(1,0,0)==3);
 assert(ac4_metal_fmtcurzero1505_class(0,1,1)==0);
 assert(ac4_metal_fmtcurzero1505_class(1,1,0)==1);
 assert(ac4_metal_fmtcurzero1505_class(1,0,1)==2);
 assert(ac4_metal_fmtcurzero1505_class(1,0,0)==3);
 assert(ac4_metal_notexcurzero1506_class(0,1,1)==0);
 assert(ac4_metal_notexcurzero1506_class(1,1,0)==1);
 assert(ac4_metal_notexcurzero1506_class(1,0,1)==2);
 assert(ac4_metal_notexcurzero1506_class(1,0,0)==3);
 assert(ac4_metal_census2p86split1507_class(0,1,1)==0);
 assert(ac4_metal_census2p86split1507_class(1,1,0)==1);
 assert(ac4_metal_census2p86split1507_class(1,0,1)==2);
 assert(ac4_metal_census2p86split1507_class(1,0,0)==3);
 assert(ac4_metal_nonblitcurzero1508_class(0,1,1)==0);
 assert(ac4_metal_nonblitcurzero1508_class(1,1,0)==1);
 assert(ac4_metal_nonblitcurzero1508_class(1,0,1)==2);
 assert(ac4_metal_nonblitcurzero1508_class(1,0,0)==3);
 assert(ac4_metal_blitprevzero1509_class(0,1,1)==0);
 assert(ac4_metal_blitprevzero1509_class(1,1,0)==1);
 assert(ac4_metal_blitprevzero1509_class(1,0,1)==2);
 assert(ac4_metal_blitprevzero1509_class(1,0,0)==3);
 assert(ac4_metal_fholdprevzero1510_class(0,1,1)==0);
 assert(ac4_metal_fholdprevzero1510_class(1,1,0)==1);
 assert(ac4_metal_fholdprevzero1510_class(1,0,1)==2);
 assert(ac4_metal_fholdprevzero1510_class(1,0,0)==3);
 assert(ac4_metal_census2p87split1511_class(0,1,1)==0);
 assert(ac4_metal_census2p87split1511_class(1,1,0)==1);
 assert(ac4_metal_census2p87split1511_class(1,0,1)==2);
 assert(ac4_metal_census2p87split1511_class(1,0,0)==3);
 assert(ac4_metal_tornprevzero1512_class(0,1,1)==0);
 assert(ac4_metal_tornprevzero1512_class(1,1,0)==1);
 assert(ac4_metal_tornprevzero1512_class(1,0,1)==2);
 assert(ac4_metal_tornprevzero1512_class(1,0,0)==3);
 assert(ac4_metal_nwholdprevzero1513_class(0,1,1)==0);
 assert(ac4_metal_nwholdprevzero1513_class(1,1,0)==1);
 assert(ac4_metal_nwholdprevzero1513_class(1,0,1)==2);
 assert(ac4_metal_nwholdprevzero1513_class(1,0,0)==3);
 assert(ac4_metal_noencprevzero1514_class(0,1,1)==0);
 assert(ac4_metal_noencprevzero1514_class(1,1,0)==1);
 assert(ac4_metal_noencprevzero1514_class(1,0,1)==2);
 assert(ac4_metal_noencprevzero1514_class(1,0,0)==3);
 assert(ac4_metal_retryprevzero1515_class(0,1,1)==0);
 assert(ac4_metal_retryprevzero1515_class(1,1,0)==1);
 assert(ac4_metal_retryprevzero1515_class(1,0,1)==2);
 assert(ac4_metal_retryprevzero1515_class(1,0,0)==3);
 assert(ac4_metal_census2p88split1516_class(0,1,1)==0);
 assert(ac4_metal_census2p88split1516_class(1,1,0)==1);
 assert(ac4_metal_census2p88split1516_class(1,0,1)==2);
 assert(ac4_metal_census2p88split1516_class(1,0,0)==3);
 assert(ac4_metal_nodrawprevzero1517_class(0,1,1)==0);
 assert(ac4_metal_nodrawprevzero1517_class(1,1,0)==1);
 assert(ac4_metal_nodrawprevzero1517_class(1,0,1)==2);
 assert(ac4_metal_nodrawprevzero1517_class(1,0,0)==3);
 assert(ac4_metal_fmtprevzero1518_class(0,1,1)==0);
 assert(ac4_metal_fmtprevzero1518_class(1,1,0)==1);
 assert(ac4_metal_fmtprevzero1518_class(1,0,1)==2);
 assert(ac4_metal_fmtprevzero1518_class(1,0,0)==3);
 assert(ac4_metal_notexprevzero1519_class(0,1,1)==0);
 assert(ac4_metal_notexprevzero1519_class(1,1,0)==1);
 assert(ac4_metal_notexprevzero1519_class(1,0,1)==2);
 assert(ac4_metal_notexprevzero1519_class(1,0,0)==3);
 assert(ac4_metal_census2p89split1520_class(0,1,1)==0);
 assert(ac4_metal_census2p89split1520_class(1,1,0)==1);
 assert(ac4_metal_census2p89split1520_class(1,0,1)==2);
 assert(ac4_metal_census2p89split1520_class(1,0,0)==3);
 assert(ac4_metal_nonblitprevzero1521_class(0,1,1)==0);
 assert(ac4_metal_nonblitprevzero1521_class(1,1,0)==1);
 assert(ac4_metal_nonblitprevzero1521_class(1,0,1)==2);
 assert(ac4_metal_nonblitprevzero1521_class(1,0,0)==3);
 assert(ac4_metal_blitbothzero1522_class(0,1,1)==0);
 assert(ac4_metal_blitbothzero1522_class(1,1,0)==1);
 assert(ac4_metal_blitbothzero1522_class(1,0,1)==2);
 assert(ac4_metal_blitbothzero1522_class(1,0,0)==3);
 assert(ac4_metal_fholdbothzero1523_class(0,1,1)==0);
 assert(ac4_metal_fholdbothzero1523_class(1,1,0)==1);
 assert(ac4_metal_fholdbothzero1523_class(1,0,1)==2);
 assert(ac4_metal_fholdbothzero1523_class(1,0,0)==3);
 assert(ac4_metal_tornbothzero1524_class(0,1,1)==0);
 assert(ac4_metal_tornbothzero1524_class(1,1,0)==1);
 assert(ac4_metal_tornbothzero1524_class(1,0,1)==2);
 assert(ac4_metal_tornbothzero1524_class(1,0,0)==3);
 assert(ac4_metal_census2p90split1525_class(0,1,1)==0);
 assert(ac4_metal_census2p90split1525_class(1,1,0)==1);
 assert(ac4_metal_census2p90split1525_class(1,0,1)==2);
 assert(ac4_metal_census2p90split1525_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothzero1526_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothzero1526_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothzero1526_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothzero1526_class(1,0,0)==3);
 assert(ac4_metal_noencbothzero1527_class(0,1,1)==0);
 assert(ac4_metal_noencbothzero1527_class(1,1,0)==1);
 assert(ac4_metal_noencbothzero1527_class(1,0,1)==2);
 assert(ac4_metal_noencbothzero1527_class(1,0,0)==3);
 assert(ac4_metal_retrybothzero1528_class(0,1,1)==0);
 assert(ac4_metal_retrybothzero1528_class(1,1,0)==1);
 assert(ac4_metal_retrybothzero1528_class(1,0,1)==2);
 assert(ac4_metal_retrybothzero1528_class(1,0,0)==3);
 assert(ac4_metal_census2p91split1529_class(0,1,1)==0);
 assert(ac4_metal_census2p91split1529_class(1,1,0)==1);
 assert(ac4_metal_census2p91split1529_class(1,0,1)==2);
 assert(ac4_metal_census2p91split1529_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothzero1530_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothzero1530_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothzero1530_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothzero1530_class(1,0,0)==3);
 assert(ac4_metal_fmtbothzero1531_class(0,1,1)==0);
 assert(ac4_metal_fmtbothzero1531_class(1,1,0)==1);
 assert(ac4_metal_fmtbothzero1531_class(1,0,1)==2);
 assert(ac4_metal_fmtbothzero1531_class(1,0,0)==3);
 assert(ac4_metal_notexbothzero1532_class(0,1,1)==0);
 assert(ac4_metal_notexbothzero1532_class(1,1,0)==1);
 assert(ac4_metal_notexbothzero1532_class(1,0,1)==2);
 assert(ac4_metal_notexbothzero1532_class(1,0,0)==3);
 assert(ac4_metal_census2p92split1533_class(0,1,1)==0);
 assert(ac4_metal_census2p92split1533_class(1,1,0)==1);
 assert(ac4_metal_census2p92split1533_class(1,0,1)==2);
 assert(ac4_metal_census2p92split1533_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothzero1534_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothzero1534_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothzero1534_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothzero1534_class(1,0,0)==3);
 assert(ac4_metal_blitbothone1535_class(0,1,1)==0);
 assert(ac4_metal_blitbothone1535_class(1,1,0)==1);
 assert(ac4_metal_blitbothone1535_class(1,0,1)==2);
 assert(ac4_metal_blitbothone1535_class(1,0,0)==3);
 assert(ac4_metal_fholdbothone1536_class(0,1,1)==0);
 assert(ac4_metal_fholdbothone1536_class(1,1,0)==1);
 assert(ac4_metal_fholdbothone1536_class(1,0,1)==2);
 assert(ac4_metal_fholdbothone1536_class(1,0,0)==3);
 assert(ac4_metal_tornbothone1537_class(0,1,1)==0);
 assert(ac4_metal_tornbothone1537_class(1,1,0)==1);
 assert(ac4_metal_tornbothone1537_class(1,0,1)==2);
 assert(ac4_metal_tornbothone1537_class(1,0,0)==3);
 assert(ac4_metal_census2p93split1538_class(0,1,1)==0);
 assert(ac4_metal_census2p93split1538_class(1,1,0)==1);
 assert(ac4_metal_census2p93split1538_class(1,0,1)==2);
 assert(ac4_metal_census2p93split1538_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothone1539_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothone1539_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothone1539_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothone1539_class(1,0,0)==3);
 assert(ac4_metal_noencbothone1540_class(0,1,1)==0);
 assert(ac4_metal_noencbothone1540_class(1,1,0)==1);
 assert(ac4_metal_noencbothone1540_class(1,0,1)==2);
 assert(ac4_metal_noencbothone1540_class(1,0,0)==3);
 assert(ac4_metal_retrybothone1541_class(0,1,1)==0);
 assert(ac4_metal_retrybothone1541_class(1,1,0)==1);
 assert(ac4_metal_retrybothone1541_class(1,0,1)==2);
 assert(ac4_metal_retrybothone1541_class(1,0,0)==3);
 assert(ac4_metal_census2p94split1542_class(0,1,1)==0);
 assert(ac4_metal_census2p94split1542_class(1,1,0)==1);
 assert(ac4_metal_census2p94split1542_class(1,0,1)==2);
 assert(ac4_metal_census2p94split1542_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothone1543_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothone1543_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothone1543_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothone1543_class(1,0,0)==3);
 assert(ac4_metal_fmtbothone1544_class(0,1,1)==0);
 assert(ac4_metal_fmtbothone1544_class(1,1,0)==1);
 assert(ac4_metal_fmtbothone1544_class(1,0,1)==2);
 assert(ac4_metal_fmtbothone1544_class(1,0,0)==3);
 assert(ac4_metal_notexbothone1545_class(0,1,1)==0);
 assert(ac4_metal_notexbothone1545_class(1,1,0)==1);
 assert(ac4_metal_notexbothone1545_class(1,0,1)==2);
 assert(ac4_metal_notexbothone1545_class(1,0,0)==3);
 assert(ac4_metal_census2p95split1546_class(0,1,1)==0);
 assert(ac4_metal_census2p95split1546_class(1,1,0)==1);
 assert(ac4_metal_census2p95split1546_class(1,0,1)==2);
 assert(ac4_metal_census2p95split1546_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothone1547_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothone1547_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothone1547_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothone1547_class(1,0,0)==3);
 assert(ac4_metal_blitbothmany1548_class(0,1,1)==0);
 assert(ac4_metal_blitbothmany1548_class(1,1,0)==1);
 assert(ac4_metal_blitbothmany1548_class(1,0,1)==2);
 assert(ac4_metal_blitbothmany1548_class(1,0,0)==3);
 assert(ac4_metal_fholdbothmany1549_class(0,1,1)==0);
 assert(ac4_metal_fholdbothmany1549_class(1,1,0)==1);
 assert(ac4_metal_fholdbothmany1549_class(1,0,1)==2);
 assert(ac4_metal_fholdbothmany1549_class(1,0,0)==3);
 assert(ac4_metal_tornbothmany1550_class(0,1,1)==0);
 assert(ac4_metal_tornbothmany1550_class(1,1,0)==1);
 assert(ac4_metal_tornbothmany1550_class(1,0,1)==2);
 assert(ac4_metal_tornbothmany1550_class(1,0,0)==3);
 assert(ac4_metal_census2p96split1551_class(0,1,1)==0);
 assert(ac4_metal_census2p96split1551_class(1,1,0)==1);
 assert(ac4_metal_census2p96split1551_class(1,0,1)==2);
 assert(ac4_metal_census2p96split1551_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothmany1552_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothmany1552_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothmany1552_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothmany1552_class(1,0,0)==3);
 assert(ac4_metal_noencbothmany1553_class(0,1,1)==0);
 assert(ac4_metal_noencbothmany1553_class(1,1,0)==1);
 assert(ac4_metal_noencbothmany1553_class(1,0,1)==2);
 assert(ac4_metal_noencbothmany1553_class(1,0,0)==3);
 assert(ac4_metal_retrybothmany1554_class(0,1,1)==0);
 assert(ac4_metal_retrybothmany1554_class(1,1,0)==1);
 assert(ac4_metal_retrybothmany1554_class(1,0,1)==2);
 assert(ac4_metal_retrybothmany1554_class(1,0,0)==3);
 assert(ac4_metal_census2p97split1555_class(0,1,1)==0);
 assert(ac4_metal_census2p97split1555_class(1,1,0)==1);
 assert(ac4_metal_census2p97split1555_class(1,0,1)==2);
 assert(ac4_metal_census2p97split1555_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothmany1556_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothmany1556_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothmany1556_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothmany1556_class(1,0,0)==3);
 assert(ac4_metal_fmtbothmany1557_class(0,1,1)==0);
 assert(ac4_metal_fmtbothmany1557_class(1,1,0)==1);
 assert(ac4_metal_fmtbothmany1557_class(1,0,1)==2);
 assert(ac4_metal_fmtbothmany1557_class(1,0,0)==3);
 assert(ac4_metal_notexbothmany1558_class(0,1,1)==0);
 assert(ac4_metal_notexbothmany1558_class(1,1,0)==1);
 assert(ac4_metal_notexbothmany1558_class(1,0,1)==2);
 assert(ac4_metal_notexbothmany1558_class(1,0,0)==3);
 assert(ac4_metal_census2p98split1559_class(0,1,1)==0);
 assert(ac4_metal_census2p98split1559_class(1,1,0)==1);
 assert(ac4_metal_census2p98split1559_class(1,0,1)==2);
 assert(ac4_metal_census2p98split1559_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothmany1560_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothmany1560_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothmany1560_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothmany1560_class(1,0,0)==3);
 assert(ac4_metal_blitbothdelta1561_class(0,1,1)==0);
 assert(ac4_metal_blitbothdelta1561_class(1,1,0)==1);
 assert(ac4_metal_blitbothdelta1561_class(1,0,1)==2);
 assert(ac4_metal_blitbothdelta1561_class(1,0,0)==3);
 assert(ac4_metal_fholdbothdelta1562_class(0,1,1)==0);
 assert(ac4_metal_fholdbothdelta1562_class(1,1,0)==1);
 assert(ac4_metal_fholdbothdelta1562_class(1,0,1)==2);
 assert(ac4_metal_fholdbothdelta1562_class(1,0,0)==3);
 assert(ac4_metal_tornbothdelta1563_class(0,1,1)==0);
 assert(ac4_metal_tornbothdelta1563_class(1,1,0)==1);
 assert(ac4_metal_tornbothdelta1563_class(1,0,1)==2);
 assert(ac4_metal_tornbothdelta1563_class(1,0,0)==3);
 assert(ac4_metal_census2p99split1564_class(0,1,1)==0);
 assert(ac4_metal_census2p99split1564_class(1,1,0)==1);
 assert(ac4_metal_census2p99split1564_class(1,0,1)==2);
 assert(ac4_metal_census2p99split1564_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothdelta1565_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothdelta1565_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothdelta1565_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothdelta1565_class(1,0,0)==3);
 assert(ac4_metal_noencbothdelta1566_class(0,1,1)==0);
 assert(ac4_metal_noencbothdelta1566_class(1,1,0)==1);
 assert(ac4_metal_noencbothdelta1566_class(1,0,1)==2);
 assert(ac4_metal_noencbothdelta1566_class(1,0,0)==3);
 assert(ac4_metal_retrybothdelta1567_class(0,1,1)==0);
 assert(ac4_metal_retrybothdelta1567_class(1,1,0)==1);
 assert(ac4_metal_retrybothdelta1567_class(1,0,1)==2);
 assert(ac4_metal_retrybothdelta1567_class(1,0,0)==3);
 assert(ac4_metal_census2p100split1568_class(0,1,1)==0);
 assert(ac4_metal_census2p100split1568_class(1,1,0)==1);
 assert(ac4_metal_census2p100split1568_class(1,0,1)==2);
 assert(ac4_metal_census2p100split1568_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothdelta1569_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothdelta1569_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothdelta1569_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothdelta1569_class(1,0,0)==3);
 assert(ac4_metal_fmtbothdelta1570_class(0,1,1)==0);
 assert(ac4_metal_fmtbothdelta1570_class(1,1,0)==1);
 assert(ac4_metal_fmtbothdelta1570_class(1,0,1)==2);
 assert(ac4_metal_fmtbothdelta1570_class(1,0,0)==3);
 assert(ac4_metal_notexbothdelta1571_class(0,1,1)==0);
 assert(ac4_metal_notexbothdelta1571_class(1,1,0)==1);
 assert(ac4_metal_notexbothdelta1571_class(1,0,1)==2);
 assert(ac4_metal_notexbothdelta1571_class(1,0,0)==3);
 assert(ac4_metal_census2p101split1572_class(0,1,1)==0);
 assert(ac4_metal_census2p101split1572_class(1,1,0)==1);
 assert(ac4_metal_census2p101split1572_class(1,0,1)==2);
 assert(ac4_metal_census2p101split1572_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothdelta1573_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothdelta1573_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothdelta1573_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothdelta1573_class(1,0,0)==3);
 assert(ac4_metal_blitbothlt1574_class(0,1,1)==0);
 assert(ac4_metal_blitbothlt1574_class(1,1,0)==1);
 assert(ac4_metal_blitbothlt1574_class(1,0,1)==2);
 assert(ac4_metal_blitbothlt1574_class(1,0,0)==3);
 assert(ac4_metal_fholdbothlt1575_class(0,1,1)==0);
 assert(ac4_metal_fholdbothlt1575_class(1,1,0)==1);
 assert(ac4_metal_fholdbothlt1575_class(1,0,1)==2);
 assert(ac4_metal_fholdbothlt1575_class(1,0,0)==3);
 assert(ac4_metal_tornbothlt1576_class(0,1,1)==0);
 assert(ac4_metal_tornbothlt1576_class(1,1,0)==1);
 assert(ac4_metal_tornbothlt1576_class(1,0,1)==2);
 assert(ac4_metal_tornbothlt1576_class(1,0,0)==3);
 assert(ac4_metal_census2p102split1577_class(0,1,1)==0);
 assert(ac4_metal_census2p102split1577_class(1,1,0)==1);
 assert(ac4_metal_census2p102split1577_class(1,0,1)==2);
 assert(ac4_metal_census2p102split1577_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothlt1578_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothlt1578_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothlt1578_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothlt1578_class(1,0,0)==3);
 assert(ac4_metal_noencbothlt1579_class(0,1,1)==0);
 assert(ac4_metal_noencbothlt1579_class(1,1,0)==1);
 assert(ac4_metal_noencbothlt1579_class(1,0,1)==2);
 assert(ac4_metal_noencbothlt1579_class(1,0,0)==3);
 assert(ac4_metal_retrybothlt1580_class(0,1,1)==0);
 assert(ac4_metal_retrybothlt1580_class(1,1,0)==1);
 assert(ac4_metal_retrybothlt1580_class(1,0,1)==2);
 assert(ac4_metal_retrybothlt1580_class(1,0,0)==3);
 assert(ac4_metal_census2p103split1581_class(0,1,1)==0);
 assert(ac4_metal_census2p103split1581_class(1,1,0)==1);
 assert(ac4_metal_census2p103split1581_class(1,0,1)==2);
 assert(ac4_metal_census2p103split1581_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothlt1582_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothlt1582_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothlt1582_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothlt1582_class(1,0,0)==3);
 assert(ac4_metal_fmtbothlt1583_class(0,1,1)==0);
 assert(ac4_metal_fmtbothlt1583_class(1,1,0)==1);
 assert(ac4_metal_fmtbothlt1583_class(1,0,1)==2);
 assert(ac4_metal_fmtbothlt1583_class(1,0,0)==3);
 assert(ac4_metal_notexbothlt1584_class(0,1,1)==0);
 assert(ac4_metal_notexbothlt1584_class(1,1,0)==1);
 assert(ac4_metal_notexbothlt1584_class(1,0,1)==2);
 assert(ac4_metal_notexbothlt1584_class(1,0,0)==3);
 assert(ac4_metal_census2p104split1585_class(0,1,1)==0);
 assert(ac4_metal_census2p104split1585_class(1,1,0)==1);
 assert(ac4_metal_census2p104split1585_class(1,0,1)==2);
 assert(ac4_metal_census2p104split1585_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothlt1586_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothlt1586_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothlt1586_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothlt1586_class(1,0,0)==3);
 assert(ac4_metal_blitbotheq1587_class(0,1,1)==0);
 assert(ac4_metal_blitbotheq1587_class(1,1,0)==1);
 assert(ac4_metal_blitbotheq1587_class(1,0,1)==2);
 assert(ac4_metal_blitbotheq1587_class(1,0,0)==3);
 assert(ac4_metal_fholdbotheq1588_class(0,1,1)==0);
 assert(ac4_metal_fholdbotheq1588_class(1,1,0)==1);
 assert(ac4_metal_fholdbotheq1588_class(1,0,1)==2);
 assert(ac4_metal_fholdbotheq1588_class(1,0,0)==3);
 assert(ac4_metal_tornbotheq1589_class(0,1,1)==0);
 assert(ac4_metal_tornbotheq1589_class(1,1,0)==1);
 assert(ac4_metal_tornbotheq1589_class(1,0,1)==2);
 assert(ac4_metal_tornbotheq1589_class(1,0,0)==3);
 assert(ac4_metal_census2p105split1590_class(0,1,1)==0);
 assert(ac4_metal_census2p105split1590_class(1,1,0)==1);
 assert(ac4_metal_census2p105split1590_class(1,0,1)==2);
 assert(ac4_metal_census2p105split1590_class(1,0,0)==3);
 assert(ac4_metal_nwholdbotheq1591_class(0,1,1)==0);
 assert(ac4_metal_nwholdbotheq1591_class(1,1,0)==1);
 assert(ac4_metal_nwholdbotheq1591_class(1,0,1)==2);
 assert(ac4_metal_nwholdbotheq1591_class(1,0,0)==3);
 assert(ac4_metal_noencbotheq1592_class(0,1,1)==0);
 assert(ac4_metal_noencbotheq1592_class(1,1,0)==1);
 assert(ac4_metal_noencbotheq1592_class(1,0,1)==2);
 assert(ac4_metal_noencbotheq1592_class(1,0,0)==3);
 assert(ac4_metal_retrybotheq1593_class(0,1,1)==0);
 assert(ac4_metal_retrybotheq1593_class(1,1,0)==1);
 assert(ac4_metal_retrybotheq1593_class(1,0,1)==2);
 assert(ac4_metal_retrybotheq1593_class(1,0,0)==3);
 assert(ac4_metal_census2p106split1594_class(0,1,1)==0);
 assert(ac4_metal_census2p106split1594_class(1,1,0)==1);
 assert(ac4_metal_census2p106split1594_class(1,0,1)==2);
 assert(ac4_metal_census2p106split1594_class(1,0,0)==3);
 assert(ac4_metal_nodrawbotheq1595_class(0,1,1)==0);
 assert(ac4_metal_nodrawbotheq1595_class(1,1,0)==1);
 assert(ac4_metal_nodrawbotheq1595_class(1,0,1)==2);
 assert(ac4_metal_nodrawbotheq1595_class(1,0,0)==3);
 assert(ac4_metal_fmtbotheq1596_class(0,1,1)==0);
 assert(ac4_metal_fmtbotheq1596_class(1,1,0)==1);
 assert(ac4_metal_fmtbotheq1596_class(1,0,1)==2);
 assert(ac4_metal_fmtbotheq1596_class(1,0,0)==3);
 assert(ac4_metal_notexbotheq1597_class(0,1,1)==0);
 assert(ac4_metal_notexbotheq1597_class(1,1,0)==1);
 assert(ac4_metal_notexbotheq1597_class(1,0,1)==2);
 assert(ac4_metal_notexbotheq1597_class(1,0,0)==3);
 assert(ac4_metal_census2p107split1598_class(0,1,1)==0);
 assert(ac4_metal_census2p107split1598_class(1,1,0)==1);
 assert(ac4_metal_census2p107split1598_class(1,0,1)==2);
 assert(ac4_metal_census2p107split1598_class(1,0,0)==3);
 assert(ac4_metal_nonblitbotheq1599_class(0,1,1)==0);
 assert(ac4_metal_nonblitbotheq1599_class(1,1,0)==1);
 assert(ac4_metal_nonblitbotheq1599_class(1,0,1)==2);
 assert(ac4_metal_nonblitbotheq1599_class(1,0,0)==3);
 assert(ac4_metal_blitbothne1600_class(0,1,1)==0);
 assert(ac4_metal_blitbothne1600_class(1,1,0)==1);
 assert(ac4_metal_blitbothne1600_class(1,0,1)==2);
 assert(ac4_metal_blitbothne1600_class(1,0,0)==3);
 assert(ac4_metal_fholdbothne1601_class(0,1,1)==0);
 assert(ac4_metal_fholdbothne1601_class(1,1,0)==1);
 assert(ac4_metal_fholdbothne1601_class(1,0,1)==2);
 assert(ac4_metal_fholdbothne1601_class(1,0,0)==3);
 assert(ac4_metal_tornbothne1602_class(0,1,1)==0);
 assert(ac4_metal_tornbothne1602_class(1,1,0)==1);
 assert(ac4_metal_tornbothne1602_class(1,0,1)==2);
 assert(ac4_metal_tornbothne1602_class(1,0,0)==3);
 assert(ac4_metal_census2p108split1603_class(0,1,1)==0);
 assert(ac4_metal_census2p108split1603_class(1,1,0)==1);
 assert(ac4_metal_census2p108split1603_class(1,0,1)==2);
 assert(ac4_metal_census2p108split1603_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothne1604_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothne1604_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothne1604_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothne1604_class(1,0,0)==3);
 assert(ac4_metal_noencbothne1605_class(0,1,1)==0);
 assert(ac4_metal_noencbothne1605_class(1,1,0)==1);
 assert(ac4_metal_noencbothne1605_class(1,0,1)==2);
 assert(ac4_metal_noencbothne1605_class(1,0,0)==3);
 assert(ac4_metal_retrybothne1606_class(0,1,1)==0);
 assert(ac4_metal_retrybothne1606_class(1,1,0)==1);
 assert(ac4_metal_retrybothne1606_class(1,0,1)==2);
 assert(ac4_metal_retrybothne1606_class(1,0,0)==3);
 assert(ac4_metal_census2p109split1607_class(0,1,1)==0);
 assert(ac4_metal_census2p109split1607_class(1,1,0)==1);
 assert(ac4_metal_census2p109split1607_class(1,0,1)==2);
 assert(ac4_metal_census2p109split1607_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothne1608_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothne1608_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothne1608_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothne1608_class(1,0,0)==3);
 assert(ac4_metal_fmtbothne1609_class(0,1,1)==0);
 assert(ac4_metal_fmtbothne1609_class(1,1,0)==1);
 assert(ac4_metal_fmtbothne1609_class(1,0,1)==2);
 assert(ac4_metal_fmtbothne1609_class(1,0,0)==3);
 assert(ac4_metal_notexbothne1610_class(0,1,1)==0);
 assert(ac4_metal_notexbothne1610_class(1,1,0)==1);
 assert(ac4_metal_notexbothne1610_class(1,0,1)==2);
 assert(ac4_metal_notexbothne1610_class(1,0,0)==3);
 assert(ac4_metal_census2p110split1611_class(0,1,1)==0);
 assert(ac4_metal_census2p110split1611_class(1,1,0)==1);
 assert(ac4_metal_census2p110split1611_class(1,0,1)==2);
 assert(ac4_metal_census2p110split1611_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothne1612_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothne1612_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothne1612_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothne1612_class(1,0,0)==3);
 assert(ac4_metal_blitbothge1613_class(0,1,1)==0);
 assert(ac4_metal_blitbothge1613_class(1,1,0)==1);
 assert(ac4_metal_blitbothge1613_class(1,0,1)==2);
 assert(ac4_metal_blitbothge1613_class(1,0,0)==3);
 assert(ac4_metal_fholdbothge1614_class(0,1,1)==0);
 assert(ac4_metal_fholdbothge1614_class(1,1,0)==1);
 assert(ac4_metal_fholdbothge1614_class(1,0,1)==2);
 assert(ac4_metal_fholdbothge1614_class(1,0,0)==3);
 assert(ac4_metal_tornbothge1615_class(0,1,1)==0);
 assert(ac4_metal_tornbothge1615_class(1,1,0)==1);
 assert(ac4_metal_tornbothge1615_class(1,0,1)==2);
 assert(ac4_metal_tornbothge1615_class(1,0,0)==3);
 assert(ac4_metal_census2p111split1616_class(0,1,1)==0);
 assert(ac4_metal_census2p111split1616_class(1,1,0)==1);
 assert(ac4_metal_census2p111split1616_class(1,0,1)==2);
 assert(ac4_metal_census2p111split1616_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothge1617_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothge1617_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothge1617_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothge1617_class(1,0,0)==3);
 assert(ac4_metal_noencbothge1618_class(0,1,1)==0);
 assert(ac4_metal_noencbothge1618_class(1,1,0)==1);
 assert(ac4_metal_noencbothge1618_class(1,0,1)==2);
 assert(ac4_metal_noencbothge1618_class(1,0,0)==3);
 assert(ac4_metal_retrybothge1619_class(0,1,1)==0);
 assert(ac4_metal_retrybothge1619_class(1,1,0)==1);
 assert(ac4_metal_retrybothge1619_class(1,0,1)==2);
 assert(ac4_metal_retrybothge1619_class(1,0,0)==3);
 assert(ac4_metal_census2p112split1620_class(0,1,1)==0);
 assert(ac4_metal_census2p112split1620_class(1,1,0)==1);
 assert(ac4_metal_census2p112split1620_class(1,0,1)==2);
 assert(ac4_metal_census2p112split1620_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothge1621_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothge1621_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothge1621_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothge1621_class(1,0,0)==3);
 assert(ac4_metal_fmtbothge1622_class(0,1,1)==0);
 assert(ac4_metal_fmtbothge1622_class(1,1,0)==1);
 assert(ac4_metal_fmtbothge1622_class(1,0,1)==2);
 assert(ac4_metal_fmtbothge1622_class(1,0,0)==3);
 assert(ac4_metal_notexbothge1623_class(0,1,1)==0);
 assert(ac4_metal_notexbothge1623_class(1,1,0)==1);
 assert(ac4_metal_notexbothge1623_class(1,0,1)==2);
 assert(ac4_metal_notexbothge1623_class(1,0,0)==3);
 assert(ac4_metal_census2p113split1624_class(0,1,1)==0);
 assert(ac4_metal_census2p113split1624_class(1,1,0)==1);
 assert(ac4_metal_census2p113split1624_class(1,0,1)==2);
 assert(ac4_metal_census2p113split1624_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothge1625_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothge1625_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothge1625_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothge1625_class(1,0,0)==3);
 assert(ac4_metal_blitbothle1626_class(0,1,1)==0);
 assert(ac4_metal_blitbothle1626_class(1,1,0)==1);
 assert(ac4_metal_blitbothle1626_class(1,0,1)==2);
 assert(ac4_metal_blitbothle1626_class(1,0,0)==3);
 assert(ac4_metal_fholdbothle1627_class(0,1,1)==0);
 assert(ac4_metal_fholdbothle1627_class(1,1,0)==1);
 assert(ac4_metal_fholdbothle1627_class(1,0,1)==2);
 assert(ac4_metal_fholdbothle1627_class(1,0,0)==3);
 assert(ac4_metal_tornbothle1628_class(0,1,1)==0);
 assert(ac4_metal_tornbothle1628_class(1,1,0)==1);
 assert(ac4_metal_tornbothle1628_class(1,0,1)==2);
 assert(ac4_metal_tornbothle1628_class(1,0,0)==3);
 assert(ac4_metal_census2p114split1629_class(0,1,1)==0);
 assert(ac4_metal_census2p114split1629_class(1,1,0)==1);
 assert(ac4_metal_census2p114split1629_class(1,0,1)==2);
 assert(ac4_metal_census2p114split1629_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothle1630_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothle1630_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothle1630_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothle1630_class(1,0,0)==3);
 assert(ac4_metal_noencbothle1631_class(0,1,1)==0);
 assert(ac4_metal_noencbothle1631_class(1,1,0)==1);
 assert(ac4_metal_noencbothle1631_class(1,0,1)==2);
 assert(ac4_metal_noencbothle1631_class(1,0,0)==3);
 assert(ac4_metal_retrybothle1632_class(0,1,1)==0);
 assert(ac4_metal_retrybothle1632_class(1,1,0)==1);
 assert(ac4_metal_retrybothle1632_class(1,0,1)==2);
 assert(ac4_metal_retrybothle1632_class(1,0,0)==3);
 assert(ac4_metal_census2p115split1633_class(0,1,1)==0);
 assert(ac4_metal_census2p115split1633_class(1,1,0)==1);
 assert(ac4_metal_census2p115split1633_class(1,0,1)==2);
 assert(ac4_metal_census2p115split1633_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothle1634_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothle1634_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothle1634_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothle1634_class(1,0,0)==3);
 assert(ac4_metal_fmtbothle1635_class(0,1,1)==0);
 assert(ac4_metal_fmtbothle1635_class(1,1,0)==1);
 assert(ac4_metal_fmtbothle1635_class(1,0,1)==2);
 assert(ac4_metal_fmtbothle1635_class(1,0,0)==3);
 assert(ac4_metal_notexbothle1636_class(0,1,1)==0);
 assert(ac4_metal_notexbothle1636_class(1,1,0)==1);
 assert(ac4_metal_notexbothle1636_class(1,0,1)==2);
 assert(ac4_metal_notexbothle1636_class(1,0,0)==3);
 assert(ac4_metal_census2p116split1637_class(0,1,1)==0);
 assert(ac4_metal_census2p116split1637_class(1,1,0)==1);
 assert(ac4_metal_census2p116split1637_class(1,0,1)==2);
 assert(ac4_metal_census2p116split1637_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothle1638_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothle1638_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothle1638_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothle1638_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum11639_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum11639_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum11639_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum11639_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum11640_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum11640_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum11640_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum11640_class(1,0,0)==3);
 assert(ac4_metal_census2p117split1641_class(0,1,1)==0);
 assert(ac4_metal_census2p117split1641_class(1,1,0)==1);
 assert(ac4_metal_census2p117split1641_class(1,0,1)==2);
 assert(ac4_metal_census2p117split1641_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum11642_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum11642_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum11642_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum11642_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum11643_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum11643_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum11643_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum11643_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum11644_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum11644_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum11644_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum11644_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum11645_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum11645_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum11645_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum11645_class(1,0,0)==3);
 assert(ac4_metal_census2p118split1646_class(0,1,1)==0);
 assert(ac4_metal_census2p118split1646_class(1,1,0)==1);
 assert(ac4_metal_census2p118split1646_class(1,0,1)==2);
 assert(ac4_metal_census2p118split1646_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum11647_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum11647_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum11647_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum11647_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum11648_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum11648_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum11648_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum11648_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum11649_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum11649_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum11649_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum11649_class(1,0,0)==3);
 assert(ac4_metal_census2p119split1650_class(0,1,1)==0);
 assert(ac4_metal_census2p119split1650_class(1,1,0)==1);
 assert(ac4_metal_census2p119split1650_class(1,0,1)==2);
 assert(ac4_metal_census2p119split1650_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum11651_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum11651_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum11651_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum11651_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum21652_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum21652_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum21652_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum21652_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum21653_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum21653_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum21653_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum21653_class(1,0,0)==3);
 assert(ac4_metal_census2p120split1654_class(0,1,1)==0);
 assert(ac4_metal_census2p120split1654_class(1,1,0)==1);
 assert(ac4_metal_census2p120split1654_class(1,0,1)==2);
 assert(ac4_metal_census2p120split1654_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum21655_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum21655_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum21655_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum21655_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum21656_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum21656_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum21656_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum21656_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum21657_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum21657_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum21657_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum21657_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum21658_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum21658_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum21658_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum21658_class(1,0,0)==3);
 assert(ac4_metal_census2p121split1659_class(0,1,1)==0);
 assert(ac4_metal_census2p121split1659_class(1,1,0)==1);
 assert(ac4_metal_census2p121split1659_class(1,0,1)==2);
 assert(ac4_metal_census2p121split1659_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum21660_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum21660_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum21660_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum21660_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum21661_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum21661_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum21661_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum21661_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum21662_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum21662_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum21662_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum21662_class(1,0,0)==3);
 assert(ac4_metal_census2p122split1663_class(0,1,1)==0);
 assert(ac4_metal_census2p122split1663_class(1,1,0)==1);
 assert(ac4_metal_census2p122split1663_class(1,0,1)==2);
 assert(ac4_metal_census2p122split1663_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum21664_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum21664_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum21664_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum21664_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum31665_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum31665_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum31665_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum31665_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum31666_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum31666_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum31666_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum31666_class(1,0,0)==3);
 assert(ac4_metal_census2p123split1667_class(0,1,1)==0);
 assert(ac4_metal_census2p123split1667_class(1,1,0)==1);
 assert(ac4_metal_census2p123split1667_class(1,0,1)==2);
 assert(ac4_metal_census2p123split1667_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum31668_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum31668_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum31668_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum31668_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum31669_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum31669_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum31669_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum31669_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum31670_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum31670_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum31670_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum31670_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum31671_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum31671_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum31671_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum31671_class(1,0,0)==3);
 assert(ac4_metal_census2p124split1672_class(0,1,1)==0);
 assert(ac4_metal_census2p124split1672_class(1,1,0)==1);
 assert(ac4_metal_census2p124split1672_class(1,0,1)==2);
 assert(ac4_metal_census2p124split1672_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum31673_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum31673_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum31673_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum31673_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum31674_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum31674_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum31674_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum31674_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum31675_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum31675_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum31675_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum31675_class(1,0,0)==3);
 assert(ac4_metal_census2p125split1676_class(0,1,1)==0);
 assert(ac4_metal_census2p125split1676_class(1,1,0)==1);
 assert(ac4_metal_census2p125split1676_class(1,0,1)==2);
 assert(ac4_metal_census2p125split1676_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum31677_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum31677_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum31677_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum31677_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum41678_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum41678_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum41678_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum41678_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum41679_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum41679_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum41679_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum41679_class(1,0,0)==3);
 assert(ac4_metal_census2p126split1680_class(0,1,1)==0);
 assert(ac4_metal_census2p126split1680_class(1,1,0)==1);
 assert(ac4_metal_census2p126split1680_class(1,0,1)==2);
 assert(ac4_metal_census2p126split1680_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum41681_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum41681_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum41681_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum41681_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum41682_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum41682_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum41682_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum41682_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum41683_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum41683_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum41683_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum41683_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum41684_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum41684_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum41684_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum41684_class(1,0,0)==3);
 assert(ac4_metal_census2p127split1685_class(0,1,1)==0);
 assert(ac4_metal_census2p127split1685_class(1,1,0)==1);
 assert(ac4_metal_census2p127split1685_class(1,0,1)==2);
 assert(ac4_metal_census2p127split1685_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum41686_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum41686_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum41686_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum41686_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum41687_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum41687_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum41687_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum41687_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum41688_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum41688_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum41688_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum41688_class(1,0,0)==3);
 assert(ac4_metal_census2p128split1689_class(0,1,1)==0);
 assert(ac4_metal_census2p128split1689_class(1,1,0)==1);
 assert(ac4_metal_census2p128split1689_class(1,0,1)==2);
 assert(ac4_metal_census2p128split1689_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum41690_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum41690_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum41690_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum41690_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum51691_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum51691_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum51691_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum51691_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum51692_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum51692_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum51692_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum51692_class(1,0,0)==3);
 assert(ac4_metal_census2p129split1693_class(0,1,1)==0);
 assert(ac4_metal_census2p129split1693_class(1,1,0)==1);
 assert(ac4_metal_census2p129split1693_class(1,0,1)==2);
 assert(ac4_metal_census2p129split1693_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum51694_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum51694_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum51694_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum51694_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum51695_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum51695_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum51695_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum51695_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum51696_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum51696_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum51696_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum51696_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum51697_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum51697_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum51697_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum51697_class(1,0,0)==3);
 assert(ac4_metal_census2p130split1698_class(0,1,1)==0);
 assert(ac4_metal_census2p130split1698_class(1,1,0)==1);
 assert(ac4_metal_census2p130split1698_class(1,0,1)==2);
 assert(ac4_metal_census2p130split1698_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum51699_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum51699_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum51699_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum51699_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum51700_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum51700_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum51700_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum51700_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum51701_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum51701_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum51701_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum51701_class(1,0,0)==3);
 assert(ac4_metal_census2p131split1702_class(0,1,1)==0);
 assert(ac4_metal_census2p131split1702_class(1,1,0)==1);
 assert(ac4_metal_census2p131split1702_class(1,0,1)==2);
 assert(ac4_metal_census2p131split1702_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum51703_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum51703_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum51703_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum51703_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum61704_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum61704_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum61704_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum61704_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum61705_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum61705_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum61705_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum61705_class(1,0,0)==3);
 assert(ac4_metal_census2p132split1706_class(0,1,1)==0);
 assert(ac4_metal_census2p132split1706_class(1,1,0)==1);
 assert(ac4_metal_census2p132split1706_class(1,0,1)==2);
 assert(ac4_metal_census2p132split1706_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum61707_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum61707_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum61707_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum61707_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum61708_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum61708_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum61708_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum61708_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum61709_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum61709_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum61709_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum61709_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum61710_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum61710_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum61710_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum61710_class(1,0,0)==3);
 assert(ac4_metal_census2p133split1711_class(0,1,1)==0);
 assert(ac4_metal_census2p133split1711_class(1,1,0)==1);
 assert(ac4_metal_census2p133split1711_class(1,0,1)==2);
 assert(ac4_metal_census2p133split1711_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum61712_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum61712_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum61712_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum61712_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum61713_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum61713_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum61713_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum61713_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum61714_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum61714_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum61714_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum61714_class(1,0,0)==3);
 assert(ac4_metal_census2p134split1715_class(0,1,1)==0);
 assert(ac4_metal_census2p134split1715_class(1,1,0)==1);
 assert(ac4_metal_census2p134split1715_class(1,0,1)==2);
 assert(ac4_metal_census2p134split1715_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum61716_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum61716_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum61716_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum61716_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum71717_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum71717_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum71717_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum71717_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum71718_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum71718_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum71718_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum71718_class(1,0,0)==3);
 assert(ac4_metal_census2p135split1719_class(0,1,1)==0);
 assert(ac4_metal_census2p135split1719_class(1,1,0)==1);
 assert(ac4_metal_census2p135split1719_class(1,0,1)==2);
 assert(ac4_metal_census2p135split1719_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum71720_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum71720_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum71720_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum71720_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum71721_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum71721_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum71721_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum71721_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum71722_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum71722_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum71722_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum71722_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum71723_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum71723_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum71723_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum71723_class(1,0,0)==3);
 assert(ac4_metal_census2p136split1724_class(0,1,1)==0);
 assert(ac4_metal_census2p136split1724_class(1,1,0)==1);
 assert(ac4_metal_census2p136split1724_class(1,0,1)==2);
 assert(ac4_metal_census2p136split1724_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum71725_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum71725_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum71725_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum71725_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum71726_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum71726_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum71726_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum71726_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum71727_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum71727_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum71727_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum71727_class(1,0,0)==3);
 assert(ac4_metal_census2p137split1728_class(0,1,1)==0);
 assert(ac4_metal_census2p137split1728_class(1,1,0)==1);
 assert(ac4_metal_census2p137split1728_class(1,0,1)==2);
 assert(ac4_metal_census2p137split1728_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum71729_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum71729_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum71729_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum71729_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum81730_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum81730_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum81730_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum81730_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum81731_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum81731_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum81731_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum81731_class(1,0,0)==3);
 assert(ac4_metal_census2p138split1732_class(0,1,1)==0);
 assert(ac4_metal_census2p138split1732_class(1,1,0)==1);
 assert(ac4_metal_census2p138split1732_class(1,0,1)==2);
 assert(ac4_metal_census2p138split1732_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum81733_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum81733_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum81733_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum81733_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum81735_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum81735_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum81735_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum81735_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum81736_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum81736_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum81736_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum81736_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum81737_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum81737_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum81737_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum81737_class(1,0,0)==3);
 assert(ac4_metal_census2p139split1738_class(0,1,1)==0);
 assert(ac4_metal_census2p139split1738_class(1,1,0)==1);
 assert(ac4_metal_census2p139split1738_class(1,0,1)==2);
 assert(ac4_metal_census2p139split1738_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum81739_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum81739_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum81739_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum81739_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum81740_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum81740_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum81740_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum81740_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum81741_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum81741_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum81741_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum81741_class(1,0,0)==3);
 assert(ac4_metal_census2p140split1742_class(0,1,1)==0);
 assert(ac4_metal_census2p140split1742_class(1,1,0)==1);
 assert(ac4_metal_census2p140split1742_class(1,0,1)==2);
 assert(ac4_metal_census2p140split1742_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum81743_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum81743_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum81743_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum81743_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum91744_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum91744_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum91744_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum91744_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum91745_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum91745_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum91745_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum91745_class(1,0,0)==3);
 assert(ac4_metal_census2p141split1746_class(0,1,1)==0);
 assert(ac4_metal_census2p141split1746_class(1,1,0)==1);
 assert(ac4_metal_census2p141split1746_class(1,0,1)==2);
 assert(ac4_metal_census2p141split1746_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum91747_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum91747_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum91747_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum91747_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum91748_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum91748_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum91748_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum91748_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum91749_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum91749_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum91749_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum91749_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum91750_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum91750_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum91750_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum91750_class(1,0,0)==3);
 assert(ac4_metal_census2p142split1751_class(0,1,1)==0);
 assert(ac4_metal_census2p142split1751_class(1,1,0)==1);
 assert(ac4_metal_census2p142split1751_class(1,0,1)==2);
 assert(ac4_metal_census2p142split1751_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum91752_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum91752_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum91752_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum91752_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum91753_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum91753_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum91753_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum91753_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum91754_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum91754_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum91754_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum91754_class(1,0,0)==3);
 assert(ac4_metal_census2p143split1755_class(0,1,1)==0);
 assert(ac4_metal_census2p143split1755_class(1,1,0)==1);
 assert(ac4_metal_census2p143split1755_class(1,0,1)==2);
 assert(ac4_metal_census2p143split1755_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum91756_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum91756_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum91756_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum91756_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum101757_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum101757_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum101757_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum101757_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum101758_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum101758_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum101758_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum101758_class(1,0,0)==3);
 assert(ac4_metal_census2p144split1759_class(0,1,1)==0);
 assert(ac4_metal_census2p144split1759_class(1,1,0)==1);
 assert(ac4_metal_census2p144split1759_class(1,0,1)==2);
 assert(ac4_metal_census2p144split1759_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum101760_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum101760_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum101760_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum101760_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum101761_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum101761_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum101761_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum101761_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum101762_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum101762_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum101762_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum101762_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum101763_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum101763_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum101763_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum101763_class(1,0,0)==3);
 assert(ac4_metal_census2p145split1764_class(0,1,1)==0);
 assert(ac4_metal_census2p145split1764_class(1,1,0)==1);
 assert(ac4_metal_census2p145split1764_class(1,0,1)==2);
 assert(ac4_metal_census2p145split1764_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum101765_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum101765_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum101765_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum101765_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum101766_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum101766_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum101766_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum101766_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum101767_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum101767_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum101767_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum101767_class(1,0,0)==3);
 assert(ac4_metal_census2p146split1768_class(0,1,1)==0);
 assert(ac4_metal_census2p146split1768_class(1,1,0)==1);
 assert(ac4_metal_census2p146split1768_class(1,0,1)==2);
 assert(ac4_metal_census2p146split1768_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum101769_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum101769_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum101769_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum101769_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum111770_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum111770_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum111770_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum111770_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum111771_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum111771_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum111771_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum111771_class(1,0,0)==3);
 assert(ac4_metal_census2p147split1772_class(0,1,1)==0);
 assert(ac4_metal_census2p147split1772_class(1,1,0)==1);
 assert(ac4_metal_census2p147split1772_class(1,0,1)==2);
 assert(ac4_metal_census2p147split1772_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum111773_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum111773_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum111773_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum111773_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum111774_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum111774_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum111774_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum111774_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum111775_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum111775_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum111775_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum111775_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum111776_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum111776_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum111776_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum111776_class(1,0,0)==3);
 assert(ac4_metal_census2p148split1777_class(0,1,1)==0);
 assert(ac4_metal_census2p148split1777_class(1,1,0)==1);
 assert(ac4_metal_census2p148split1777_class(1,0,1)==2);
 assert(ac4_metal_census2p148split1777_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum111778_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum111778_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum111778_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum111778_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum111779_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum111779_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum111779_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum111779_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum111780_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum111780_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum111780_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum111780_class(1,0,0)==3);
 assert(ac4_metal_census2p149split1781_class(0,1,1)==0);
 assert(ac4_metal_census2p149split1781_class(1,1,0)==1);
 assert(ac4_metal_census2p149split1781_class(1,0,1)==2);
 assert(ac4_metal_census2p149split1781_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum111782_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum111782_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum111782_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum111782_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum121783_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum121783_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum121783_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum121783_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum121784_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum121784_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum121784_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum121784_class(1,0,0)==3);
 assert(ac4_metal_census2p150split1785_class(0,1,1)==0);
 assert(ac4_metal_census2p150split1785_class(1,1,0)==1);
 assert(ac4_metal_census2p150split1785_class(1,0,1)==2);
 assert(ac4_metal_census2p150split1785_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum121786_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum121786_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum121786_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum121786_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum121787_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum121787_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum121787_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum121787_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum121788_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum121788_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum121788_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum121788_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum121789_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum121789_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum121789_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum121789_class(1,0,0)==3);
 assert(ac4_metal_census2p151split1790_class(0,1,1)==0);
 assert(ac4_metal_census2p151split1790_class(1,1,0)==1);
 assert(ac4_metal_census2p151split1790_class(1,0,1)==2);
 assert(ac4_metal_census2p151split1790_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum121791_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum121791_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum121791_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum121791_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum121792_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum121792_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum121792_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum121792_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum121793_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum121793_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum121793_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum121793_class(1,0,0)==3);
 assert(ac4_metal_census2p152split1794_class(0,1,1)==0);
 assert(ac4_metal_census2p152split1794_class(1,1,0)==1);
 assert(ac4_metal_census2p152split1794_class(1,0,1)==2);
 assert(ac4_metal_census2p152split1794_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum121795_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum121795_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum121795_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum121795_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum131796_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum131796_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum131796_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum131796_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum131797_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum131797_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum131797_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum131797_class(1,0,0)==3);
 assert(ac4_metal_census2p153split1798_class(0,1,1)==0);
 assert(ac4_metal_census2p153split1798_class(1,1,0)==1);
 assert(ac4_metal_census2p153split1798_class(1,0,1)==2);
 assert(ac4_metal_census2p153split1798_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum131799_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum131799_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum131799_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum131799_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum131800_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum131800_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum131800_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum131800_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum131801_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum131801_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum131801_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum131801_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum131802_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum131802_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum131802_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum131802_class(1,0,0)==3);
 assert(ac4_metal_census2p154split1803_class(0,1,1)==0);
 assert(ac4_metal_census2p154split1803_class(1,1,0)==1);
 assert(ac4_metal_census2p154split1803_class(1,0,1)==2);
 assert(ac4_metal_census2p154split1803_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum131804_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum131804_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum131804_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum131804_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum131805_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum131805_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum131805_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum131805_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum131806_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum131806_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum131806_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum131806_class(1,0,0)==3);
 assert(ac4_metal_census2p155split1807_class(0,1,1)==0);
 assert(ac4_metal_census2p155split1807_class(1,1,0)==1);
 assert(ac4_metal_census2p155split1807_class(1,0,1)==2);
 assert(ac4_metal_census2p155split1807_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum131808_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum131808_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum131808_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum131808_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum141809_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum141809_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum141809_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum141809_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum141810_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum141810_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum141810_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum141810_class(1,0,0)==3);
 assert(ac4_metal_census2p156split1811_class(0,1,1)==0);
 assert(ac4_metal_census2p156split1811_class(1,1,0)==1);
 assert(ac4_metal_census2p156split1811_class(1,0,1)==2);
 assert(ac4_metal_census2p156split1811_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum141812_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum141812_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum141812_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum141812_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum141813_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum141813_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum141813_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum141813_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum141814_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum141814_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum141814_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum141814_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum141815_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum141815_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum141815_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum141815_class(1,0,0)==3);
 assert(ac4_metal_census2p157split1816_class(0,1,1)==0);
 assert(ac4_metal_census2p157split1816_class(1,1,0)==1);
 assert(ac4_metal_census2p157split1816_class(1,0,1)==2);
 assert(ac4_metal_census2p157split1816_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum141817_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum141817_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum141817_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum141817_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum141818_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum141818_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum141818_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum141818_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum141819_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum141819_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum141819_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum141819_class(1,0,0)==3);
 assert(ac4_metal_census2p158split1820_class(0,1,1)==0);
 assert(ac4_metal_census2p158split1820_class(1,1,0)==1);
 assert(ac4_metal_census2p158split1820_class(1,0,1)==2);
 assert(ac4_metal_census2p158split1820_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum141821_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum141821_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum141821_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum141821_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum151822_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum151822_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum151822_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum151822_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum151823_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum151823_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum151823_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum151823_class(1,0,0)==3);
 assert(ac4_metal_census2p159split1824_class(0,1,1)==0);
 assert(ac4_metal_census2p159split1824_class(1,1,0)==1);
 assert(ac4_metal_census2p159split1824_class(1,0,1)==2);
 assert(ac4_metal_census2p159split1824_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum151825_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum151825_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum151825_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum151825_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum151826_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum151826_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum151826_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum151826_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum151827_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum151827_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum151827_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum151827_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum151828_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum151828_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum151828_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum151828_class(1,0,0)==3);
 assert(ac4_metal_census2p160split1829_class(0,1,1)==0);
 assert(ac4_metal_census2p160split1829_class(1,1,0)==1);
 assert(ac4_metal_census2p160split1829_class(1,0,1)==2);
 assert(ac4_metal_census2p160split1829_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum151830_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum151830_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum151830_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum151830_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum151831_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum151831_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum151831_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum151831_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum151832_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum151832_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum151832_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum151832_class(1,0,0)==3);
 assert(ac4_metal_census2p161split1833_class(0,1,1)==0);
 assert(ac4_metal_census2p161split1833_class(1,1,0)==1);
 assert(ac4_metal_census2p161split1833_class(1,0,1)==2);
 assert(ac4_metal_census2p161split1833_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum151834_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum151834_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum151834_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum151834_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum161835_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum161835_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum161835_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum161835_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum161836_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum161836_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum161836_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum161836_class(1,0,0)==3);
 assert(ac4_metal_census2p162split1837_class(0,1,1)==0);
 assert(ac4_metal_census2p162split1837_class(1,1,0)==1);
 assert(ac4_metal_census2p162split1837_class(1,0,1)==2);
 assert(ac4_metal_census2p162split1837_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum161838_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum161838_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum161838_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum161838_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum161839_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum161839_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum161839_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum161839_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum161840_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum161840_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum161840_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum161840_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum161841_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum161841_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum161841_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum161841_class(1,0,0)==3);
 assert(ac4_metal_census2p163split1842_class(0,1,1)==0);
 assert(ac4_metal_census2p163split1842_class(1,1,0)==1);
 assert(ac4_metal_census2p163split1842_class(1,0,1)==2);
 assert(ac4_metal_census2p163split1842_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum161843_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum161843_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum161843_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum161843_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum161844_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum161844_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum161844_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum161844_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum161845_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum161845_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum161845_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum161845_class(1,0,0)==3);
 assert(ac4_metal_census2p164split1846_class(0,1,1)==0);
 assert(ac4_metal_census2p164split1846_class(1,1,0)==1);
 assert(ac4_metal_census2p164split1846_class(1,0,1)==2);
 assert(ac4_metal_census2p164split1846_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum161847_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum161847_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum161847_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum161847_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum171848_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum171848_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum171848_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum171848_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum171849_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum171849_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum171849_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum171849_class(1,0,0)==3);
 assert(ac4_metal_census2p165split1850_class(0,1,1)==0);
 assert(ac4_metal_census2p165split1850_class(1,1,0)==1);
 assert(ac4_metal_census2p165split1850_class(1,0,1)==2);
 assert(ac4_metal_census2p165split1850_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum171851_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum171851_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum171851_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum171851_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum171852_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum171852_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum171852_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum171852_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum171853_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum171853_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum171853_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum171853_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum171854_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum171854_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum171854_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum171854_class(1,0,0)==3);
 assert(ac4_metal_census2p166split1855_class(0,1,1)==0);
 assert(ac4_metal_census2p166split1855_class(1,1,0)==1);
 assert(ac4_metal_census2p166split1855_class(1,0,1)==2);
 assert(ac4_metal_census2p166split1855_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum171856_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum171856_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum171856_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum171856_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum171857_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum171857_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum171857_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum171857_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum171858_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum171858_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum171858_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum171858_class(1,0,0)==3);
 assert(ac4_metal_census2p167split1859_class(0,1,1)==0);
 assert(ac4_metal_census2p167split1859_class(1,1,0)==1);
 assert(ac4_metal_census2p167split1859_class(1,0,1)==2);
 assert(ac4_metal_census2p167split1859_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum171860_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum171860_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum171860_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum171860_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum181861_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum181861_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum181861_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum181861_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum181862_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum181862_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum181862_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum181862_class(1,0,0)==3);
 assert(ac4_metal_census2p168split1863_class(0,1,1)==0);
 assert(ac4_metal_census2p168split1863_class(1,1,0)==1);
 assert(ac4_metal_census2p168split1863_class(1,0,1)==2);
 assert(ac4_metal_census2p168split1863_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum181864_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum181864_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum181864_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum181864_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum181865_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum181865_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum181865_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum181865_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum181866_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum181866_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum181866_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum181866_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum181867_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum181867_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum181867_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum181867_class(1,0,0)==3);
 assert(ac4_metal_census2p169split1868_class(0,1,1)==0);
 assert(ac4_metal_census2p169split1868_class(1,1,0)==1);
 assert(ac4_metal_census2p169split1868_class(1,0,1)==2);
 assert(ac4_metal_census2p169split1868_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum181869_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum181869_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum181869_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum181869_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum181870_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum181870_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum181870_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum181870_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum181871_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum181871_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum181871_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum181871_class(1,0,0)==3);
 assert(ac4_metal_census2p170split1872_class(0,1,1)==0);
 assert(ac4_metal_census2p170split1872_class(1,1,0)==1);
 assert(ac4_metal_census2p170split1872_class(1,0,1)==2);
 assert(ac4_metal_census2p170split1872_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum181873_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum181873_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum181873_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum181873_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum191874_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum191874_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum191874_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum191874_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum191875_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum191875_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum191875_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum191875_class(1,0,0)==3);
 assert(ac4_metal_census2p171split1876_class(0,1,1)==0);
 assert(ac4_metal_census2p171split1876_class(1,1,0)==1);
 assert(ac4_metal_census2p171split1876_class(1,0,1)==2);
 assert(ac4_metal_census2p171split1876_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum191877_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum191877_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum191877_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum191877_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum191878_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum191878_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum191878_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum191878_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum191879_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum191879_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum191879_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum191879_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum191880_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum191880_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum191880_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum191880_class(1,0,0)==3);
 assert(ac4_metal_census2p172split1881_class(0,1,1)==0);
 assert(ac4_metal_census2p172split1881_class(1,1,0)==1);
 assert(ac4_metal_census2p172split1881_class(1,0,1)==2);
 assert(ac4_metal_census2p172split1881_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum191882_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum191882_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum191882_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum191882_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum191883_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum191883_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum191883_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum191883_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum191884_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum191884_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum191884_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum191884_class(1,0,0)==3);
 assert(ac4_metal_census2p173split1885_class(0,1,1)==0);
 assert(ac4_metal_census2p173split1885_class(1,1,0)==1);
 assert(ac4_metal_census2p173split1885_class(1,0,1)==2);
 assert(ac4_metal_census2p173split1885_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum191886_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum191886_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum191886_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum191886_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum201887_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum201887_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum201887_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum201887_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum201888_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum201888_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum201888_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum201888_class(1,0,0)==3);
 assert(ac4_metal_census2p174split1889_class(0,1,1)==0);
 assert(ac4_metal_census2p174split1889_class(1,1,0)==1);
 assert(ac4_metal_census2p174split1889_class(1,0,1)==2);
 assert(ac4_metal_census2p174split1889_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum201890_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum201890_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum201890_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum201890_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum201891_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum201891_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum201891_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum201891_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum201892_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum201892_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum201892_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum201892_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum201893_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum201893_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum201893_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum201893_class(1,0,0)==3);
 assert(ac4_metal_census2p175split1894_class(0,1,1)==0);
 assert(ac4_metal_census2p175split1894_class(1,1,0)==1);
 assert(ac4_metal_census2p175split1894_class(1,0,1)==2);
 assert(ac4_metal_census2p175split1894_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum201895_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum201895_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum201895_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum201895_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum201896_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum201896_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum201896_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum201896_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum201897_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum201897_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum201897_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum201897_class(1,0,0)==3);
 assert(ac4_metal_census2p176split1898_class(0,1,1)==0);
 assert(ac4_metal_census2p176split1898_class(1,1,0)==1);
 assert(ac4_metal_census2p176split1898_class(1,0,1)==2);
 assert(ac4_metal_census2p176split1898_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum201899_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum201899_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum201899_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum201899_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum211900_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum211900_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum211900_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum211900_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum211901_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum211901_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum211901_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum211901_class(1,0,0)==3);
 assert(ac4_metal_census2p177split1902_class(0,1,1)==0);
 assert(ac4_metal_census2p177split1902_class(1,1,0)==1);
 assert(ac4_metal_census2p177split1902_class(1,0,1)==2);
 assert(ac4_metal_census2p177split1902_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum211903_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum211903_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum211903_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum211903_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum211904_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum211904_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum211904_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum211904_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum211905_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum211905_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum211905_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum211905_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum211906_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum211906_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum211906_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum211906_class(1,0,0)==3);
 assert(ac4_metal_census2p178split1907_class(0,1,1)==0);
 assert(ac4_metal_census2p178split1907_class(1,1,0)==1);
 assert(ac4_metal_census2p178split1907_class(1,0,1)==2);
 assert(ac4_metal_census2p178split1907_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum211908_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum211908_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum211908_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum211908_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum211909_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum211909_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum211909_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum211909_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum211910_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum211910_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum211910_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum211910_class(1,0,0)==3);
 assert(ac4_metal_census2p179split1911_class(0,1,1)==0);
 assert(ac4_metal_census2p179split1911_class(1,1,0)==1);
 assert(ac4_metal_census2p179split1911_class(1,0,1)==2);
 assert(ac4_metal_census2p179split1911_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum211912_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum211912_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum211912_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum211912_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum221913_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum221913_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum221913_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum221913_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum221914_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum221914_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum221914_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum221914_class(1,0,0)==3);
 assert(ac4_metal_census2p180split1915_class(0,1,1)==0);
 assert(ac4_metal_census2p180split1915_class(1,1,0)==1);
 assert(ac4_metal_census2p180split1915_class(1,0,1)==2);
 assert(ac4_metal_census2p180split1915_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum221916_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum221916_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum221916_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum221916_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum221917_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum221917_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum221917_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum221917_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum221918_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum221918_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum221918_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum221918_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum221919_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum221919_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum221919_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum221919_class(1,0,0)==3);
 assert(ac4_metal_census2p181split1920_class(0,1,1)==0);
 assert(ac4_metal_census2p181split1920_class(1,1,0)==1);
 assert(ac4_metal_census2p181split1920_class(1,0,1)==2);
 assert(ac4_metal_census2p181split1920_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum221921_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum221921_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum221921_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum221921_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum221922_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum221922_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum221922_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum221922_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum221923_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum221923_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum221923_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum221923_class(1,0,0)==3);
 assert(ac4_metal_census2p182split1924_class(0,1,1)==0);
 assert(ac4_metal_census2p182split1924_class(1,1,0)==1);
 assert(ac4_metal_census2p182split1924_class(1,0,1)==2);
 assert(ac4_metal_census2p182split1924_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum221925_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum221925_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum221925_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum221925_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum231926_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum231926_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum231926_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum231926_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum231927_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum231927_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum231927_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum231927_class(1,0,0)==3);
 assert(ac4_metal_census2p183split1928_class(0,1,1)==0);
 assert(ac4_metal_census2p183split1928_class(1,1,0)==1);
 assert(ac4_metal_census2p183split1928_class(1,0,1)==2);
 assert(ac4_metal_census2p183split1928_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum231929_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum231929_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum231929_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum231929_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum231930_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum231930_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum231930_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum231930_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum231931_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum231931_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum231931_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum231931_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum231932_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum231932_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum231932_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum231932_class(1,0,0)==3);
 assert(ac4_metal_census2p184split1933_class(0,1,1)==0);
 assert(ac4_metal_census2p184split1933_class(1,1,0)==1);
 assert(ac4_metal_census2p184split1933_class(1,0,1)==2);
 assert(ac4_metal_census2p184split1933_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum231934_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum231934_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum231934_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum231934_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum231935_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum231935_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum231935_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum231935_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum231936_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum231936_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum231936_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum231936_class(1,0,0)==3);
 assert(ac4_metal_census2p185split1937_class(0,1,1)==0);
 assert(ac4_metal_census2p185split1937_class(1,1,0)==1);
 assert(ac4_metal_census2p185split1937_class(1,0,1)==2);
 assert(ac4_metal_census2p185split1937_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum231938_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum231938_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum231938_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum231938_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum241939_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum241939_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum241939_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum241939_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum241940_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum241940_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum241940_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum241940_class(1,0,0)==3);
 assert(ac4_metal_census2p186split1941_class(0,1,1)==0);
 assert(ac4_metal_census2p186split1941_class(1,1,0)==1);
 assert(ac4_metal_census2p186split1941_class(1,0,1)==2);
 assert(ac4_metal_census2p186split1941_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum241942_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum241942_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum241942_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum241942_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum241943_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum241943_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum241943_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum241943_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum241944_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum241944_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum241944_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum241944_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum241945_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum241945_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum241945_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum241945_class(1,0,0)==3);
 assert(ac4_metal_census2p187split1946_class(0,1,1)==0);
 assert(ac4_metal_census2p187split1946_class(1,1,0)==1);
 assert(ac4_metal_census2p187split1946_class(1,0,1)==2);
 assert(ac4_metal_census2p187split1946_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum241947_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum241947_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum241947_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum241947_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum241948_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum241948_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum241948_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum241948_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum241949_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum241949_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum241949_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum241949_class(1,0,0)==3);
 assert(ac4_metal_census2p188split1950_class(0,1,1)==0);
 assert(ac4_metal_census2p188split1950_class(1,1,0)==1);
 assert(ac4_metal_census2p188split1950_class(1,0,1)==2);
 assert(ac4_metal_census2p188split1950_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum241951_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum241951_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum241951_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum241951_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum251952_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum251952_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum251952_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum251952_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum251953_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum251953_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum251953_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum251953_class(1,0,0)==3);
 assert(ac4_metal_census2p189split1954_class(0,1,1)==0);
 assert(ac4_metal_census2p189split1954_class(1,1,0)==1);
 assert(ac4_metal_census2p189split1954_class(1,0,1)==2);
 assert(ac4_metal_census2p189split1954_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum251955_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum251955_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum251955_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum251955_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum251956_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum251956_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum251956_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum251956_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum251957_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum251957_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum251957_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum251957_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum251958_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum251958_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum251958_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum251958_class(1,0,0)==3);
 assert(ac4_metal_census2p190split1959_class(0,1,1)==0);
 assert(ac4_metal_census2p190split1959_class(1,1,0)==1);
 assert(ac4_metal_census2p190split1959_class(1,0,1)==2);
 assert(ac4_metal_census2p190split1959_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum251960_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum251960_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum251960_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum251960_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum251961_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum251961_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum251961_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum251961_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum251962_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum251962_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum251962_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum251962_class(1,0,0)==3);
 assert(ac4_metal_census2p191split1963_class(0,1,1)==0);
 assert(ac4_metal_census2p191split1963_class(1,1,0)==1);
 assert(ac4_metal_census2p191split1963_class(1,0,1)==2);
 assert(ac4_metal_census2p191split1963_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum251964_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum251964_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum251964_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum251964_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum261965_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum261965_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum261965_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum261965_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum261966_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum261966_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum261966_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum261966_class(1,0,0)==3);
 assert(ac4_metal_census2p192split1967_class(0,1,1)==0);
 assert(ac4_metal_census2p192split1967_class(1,1,0)==1);
 assert(ac4_metal_census2p192split1967_class(1,0,1)==2);
 assert(ac4_metal_census2p192split1967_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum261968_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum261968_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum261968_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum261968_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum261969_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum261969_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum261969_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum261969_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum261970_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum261970_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum261970_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum261970_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum261971_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum261971_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum261971_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum261971_class(1,0,0)==3);
 assert(ac4_metal_census2p193split1972_class(0,1,1)==0);
 assert(ac4_metal_census2p193split1972_class(1,1,0)==1);
 assert(ac4_metal_census2p193split1972_class(1,0,1)==2);
 assert(ac4_metal_census2p193split1972_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum261973_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum261973_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum261973_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum261973_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum261974_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum261974_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum261974_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum261974_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum261975_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum261975_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum261975_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum261975_class(1,0,0)==3);
 assert(ac4_metal_census2p194split1976_class(0,1,1)==0);
 assert(ac4_metal_census2p194split1976_class(1,1,0)==1);
 assert(ac4_metal_census2p194split1976_class(1,0,1)==2);
 assert(ac4_metal_census2p194split1976_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum261977_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum261977_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum261977_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum261977_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum271978_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum271978_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum271978_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum271978_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum271979_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum271979_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum271979_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum271979_class(1,0,0)==3);
 assert(ac4_metal_census2p195split1980_class(0,1,1)==0);
 assert(ac4_metal_census2p195split1980_class(1,1,0)==1);
 assert(ac4_metal_census2p195split1980_class(1,0,1)==2);
 assert(ac4_metal_census2p195split1980_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum271981_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum271981_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum271981_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum271981_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum271982_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum271982_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum271982_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum271982_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum271983_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum271983_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum271983_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum271983_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum271984_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum271984_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum271984_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum271984_class(1,0,0)==3);
 assert(ac4_metal_census2p196split1985_class(0,1,1)==0);
 assert(ac4_metal_census2p196split1985_class(1,1,0)==1);
 assert(ac4_metal_census2p196split1985_class(1,0,1)==2);
 assert(ac4_metal_census2p196split1985_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum271986_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum271986_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum271986_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum271986_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum271987_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum271987_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum271987_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum271987_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum271988_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum271988_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum271988_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum271988_class(1,0,0)==3);
 assert(ac4_metal_census2p197split1989_class(0,1,1)==0);
 assert(ac4_metal_census2p197split1989_class(1,1,0)==1);
 assert(ac4_metal_census2p197split1989_class(1,0,1)==2);
 assert(ac4_metal_census2p197split1989_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum271990_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum271990_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum271990_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum271990_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum281991_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum281991_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum281991_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum281991_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum281992_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum281992_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum281992_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum281992_class(1,0,0)==3);
 assert(ac4_metal_census2p198split1993_class(0,1,1)==0);
 assert(ac4_metal_census2p198split1993_class(1,1,0)==1);
 assert(ac4_metal_census2p198split1993_class(1,0,1)==2);
 assert(ac4_metal_census2p198split1993_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum281994_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum281994_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum281994_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum281994_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum281995_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum281995_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum281995_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum281995_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum281996_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum281996_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum281996_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum281996_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum281997_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum281997_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum281997_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum281997_class(1,0,0)==3);
 assert(ac4_metal_census2p199split1998_class(0,1,1)==0);
 assert(ac4_metal_census2p199split1998_class(1,1,0)==1);
 assert(ac4_metal_census2p199split1998_class(1,0,1)==2);
 assert(ac4_metal_census2p199split1998_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum281999_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum281999_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum281999_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum281999_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum282000_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum282000_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum282000_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum282000_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum282001_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum282001_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum282001_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum282001_class(1,0,0)==3);
 assert(ac4_metal_census2p200split2002_class(0,1,1)==0);
 assert(ac4_metal_census2p200split2002_class(1,1,0)==1);
 assert(ac4_metal_census2p200split2002_class(1,0,1)==2);
 assert(ac4_metal_census2p200split2002_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum282003_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum282003_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum282003_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum282003_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum292004_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum292004_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum292004_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum292004_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum292005_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum292005_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum292005_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum292005_class(1,0,0)==3);
 assert(ac4_metal_census2p201split2006_class(0,1,1)==0);
 assert(ac4_metal_census2p201split2006_class(1,1,0)==1);
 assert(ac4_metal_census2p201split2006_class(1,0,1)==2);
 assert(ac4_metal_census2p201split2006_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum292007_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum292007_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum292007_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum292007_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum292008_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum292008_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum292008_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum292008_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum292009_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum292009_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum292009_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum292009_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum292010_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum292010_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum292010_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum292010_class(1,0,0)==3);
 assert(ac4_metal_census2p202split2011_class(0,1,1)==0);
 assert(ac4_metal_census2p202split2011_class(1,1,0)==1);
 assert(ac4_metal_census2p202split2011_class(1,0,1)==2);
 assert(ac4_metal_census2p202split2011_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum292012_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum292012_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum292012_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum292012_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum292013_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum292013_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum292013_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum292013_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum292014_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum292014_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum292014_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum292014_class(1,0,0)==3);
 assert(ac4_metal_census2p203split2015_class(0,1,1)==0);
 assert(ac4_metal_census2p203split2015_class(1,1,0)==1);
 assert(ac4_metal_census2p203split2015_class(1,0,1)==2);
 assert(ac4_metal_census2p203split2015_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum292016_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum292016_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum292016_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum292016_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum302017_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum302017_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum302017_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum302017_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum302018_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum302018_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum302018_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum302018_class(1,0,0)==3);
 assert(ac4_metal_census2p204split2019_class(0,1,1)==0);
 assert(ac4_metal_census2p204split2019_class(1,1,0)==1);
 assert(ac4_metal_census2p204split2019_class(1,0,1)==2);
 assert(ac4_metal_census2p204split2019_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum302020_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum302020_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum302020_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum302020_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum302021_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum302021_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum302021_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum302021_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum302022_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum302022_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum302022_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum302022_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum302023_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum302023_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum302023_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum302023_class(1,0,0)==3);
 assert(ac4_metal_census2p205split2024_class(0,1,1)==0);
 assert(ac4_metal_census2p205split2024_class(1,1,0)==1);
 assert(ac4_metal_census2p205split2024_class(1,0,1)==2);
 assert(ac4_metal_census2p205split2024_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum302025_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum302025_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum302025_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum302025_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum302026_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum302026_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum302026_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum302026_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum302027_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum302027_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum302027_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum302027_class(1,0,0)==3);
 assert(ac4_metal_census2p206split2028_class(0,1,1)==0);
 assert(ac4_metal_census2p206split2028_class(1,1,0)==1);
 assert(ac4_metal_census2p206split2028_class(1,0,1)==2);
 assert(ac4_metal_census2p206split2028_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum302029_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum302029_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum302029_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum302029_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum312030_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum312030_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum312030_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum312030_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum312031_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum312031_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum312031_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum312031_class(1,0,0)==3);
 assert(ac4_metal_census2p207split2032_class(0,1,1)==0);
 assert(ac4_metal_census2p207split2032_class(1,1,0)==1);
 assert(ac4_metal_census2p207split2032_class(1,0,1)==2);
 assert(ac4_metal_census2p207split2032_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum312033_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum312033_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum312033_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum312033_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum312034_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum312034_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum312034_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum312034_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum312035_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum312035_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum312035_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum312035_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum312036_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum312036_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum312036_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum312036_class(1,0,0)==3);
 assert(ac4_metal_census2p208split2037_class(0,1,1)==0);
 assert(ac4_metal_census2p208split2037_class(1,1,0)==1);
 assert(ac4_metal_census2p208split2037_class(1,0,1)==2);
 assert(ac4_metal_census2p208split2037_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum312038_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum312038_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum312038_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum312038_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum312039_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum312039_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum312039_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum312039_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum312040_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum312040_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum312040_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum312040_class(1,0,0)==3);
 assert(ac4_metal_census2p209split2041_class(0,1,1)==0);
 assert(ac4_metal_census2p209split2041_class(1,1,0)==1);
 assert(ac4_metal_census2p209split2041_class(1,0,1)==2);
 assert(ac4_metal_census2p209split2041_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum312042_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum312042_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum312042_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum312042_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum322043_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum322043_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum322043_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum322043_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum322044_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum322044_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum322044_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum322044_class(1,0,0)==3);
 assert(ac4_metal_census2p210split2045_class(0,1,1)==0);
 assert(ac4_metal_census2p210split2045_class(1,1,0)==1);
 assert(ac4_metal_census2p210split2045_class(1,0,1)==2);
 assert(ac4_metal_census2p210split2045_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum322046_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum322046_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum322046_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum322046_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum322047_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum322047_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum322047_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum322047_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum322048_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum322048_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum322048_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum322048_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum322049_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum322049_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum322049_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum322049_class(1,0,0)==3);
 assert(ac4_metal_census2p211split2050_class(0,1,1)==0);
 assert(ac4_metal_census2p211split2050_class(1,1,0)==1);
 assert(ac4_metal_census2p211split2050_class(1,0,1)==2);
 assert(ac4_metal_census2p211split2050_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum322051_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum322051_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum322051_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum322051_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum322052_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum322052_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum322052_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum322052_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum322053_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum322053_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum322053_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum322053_class(1,0,0)==3);
 assert(ac4_metal_census2p212split2054_class(0,1,1)==0);
 assert(ac4_metal_census2p212split2054_class(1,1,0)==1);
 assert(ac4_metal_census2p212split2054_class(1,0,1)==2);
 assert(ac4_metal_census2p212split2054_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum322055_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum322055_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum322055_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum322055_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum332056_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum332056_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum332056_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum332056_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum332057_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum332057_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum332057_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum332057_class(1,0,0)==3);
 assert(ac4_metal_census2p213split2058_class(0,1,1)==0);
 assert(ac4_metal_census2p213split2058_class(1,1,0)==1);
 assert(ac4_metal_census2p213split2058_class(1,0,1)==2);
 assert(ac4_metal_census2p213split2058_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum332059_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum332059_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum332059_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum332059_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum332060_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum332060_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum332060_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum332060_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum332061_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum332061_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum332061_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum332061_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum332062_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum332062_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum332062_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum332062_class(1,0,0)==3);
 assert(ac4_metal_census2p214split2063_class(0,1,1)==0);
 assert(ac4_metal_census2p214split2063_class(1,1,0)==1);
 assert(ac4_metal_census2p214split2063_class(1,0,1)==2);
 assert(ac4_metal_census2p214split2063_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum332064_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum332064_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum332064_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum332064_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum332065_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum332065_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum332065_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum332065_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum332066_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum332066_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum332066_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum332066_class(1,0,0)==3);
 assert(ac4_metal_census2p215split2067_class(0,1,1)==0);
 assert(ac4_metal_census2p215split2067_class(1,1,0)==1);
 assert(ac4_metal_census2p215split2067_class(1,0,1)==2);
 assert(ac4_metal_census2p215split2067_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum332068_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum332068_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum332068_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum332068_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum342069_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum342069_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum342069_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum342069_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum342070_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum342070_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum342070_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum342070_class(1,0,0)==3);
 assert(ac4_metal_census2p216split2071_class(0,1,1)==0);
 assert(ac4_metal_census2p216split2071_class(1,1,0)==1);
 assert(ac4_metal_census2p216split2071_class(1,0,1)==2);
 assert(ac4_metal_census2p216split2071_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum342072_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum342072_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum342072_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum342072_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum342073_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum342073_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum342073_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum342073_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum342074_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum342074_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum342074_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum342074_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum342075_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum342075_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum342075_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum342075_class(1,0,0)==3);
 assert(ac4_metal_census2p217split2076_class(0,1,1)==0);
 assert(ac4_metal_census2p217split2076_class(1,1,0)==1);
 assert(ac4_metal_census2p217split2076_class(1,0,1)==2);
 assert(ac4_metal_census2p217split2076_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum342077_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum342077_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum342077_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum342077_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum342078_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum342078_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum342078_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum342078_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum342079_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum342079_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum342079_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum342079_class(1,0,0)==3);
 assert(ac4_metal_census2p218split2080_class(0,1,1)==0);
 assert(ac4_metal_census2p218split2080_class(1,1,0)==1);
 assert(ac4_metal_census2p218split2080_class(1,0,1)==2);
 assert(ac4_metal_census2p218split2080_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum342081_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum342081_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum342081_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum342081_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum352082_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum352082_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum352082_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum352082_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum352083_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum352083_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum352083_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum352083_class(1,0,0)==3);
 assert(ac4_metal_census2p219split2084_class(0,1,1)==0);
 assert(ac4_metal_census2p219split2084_class(1,1,0)==1);
 assert(ac4_metal_census2p219split2084_class(1,0,1)==2);
 assert(ac4_metal_census2p219split2084_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum352085_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum352085_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum352085_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum352085_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum352086_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum352086_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum352086_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum352086_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum352087_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum352087_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum352087_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum352087_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum352088_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum352088_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum352088_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum352088_class(1,0,0)==3);
 assert(ac4_metal_census2p220split2089_class(0,1,1)==0);
 assert(ac4_metal_census2p220split2089_class(1,1,0)==1);
 assert(ac4_metal_census2p220split2089_class(1,0,1)==2);
 assert(ac4_metal_census2p220split2089_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum352090_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum352090_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum352090_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum352090_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum352091_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum352091_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum352091_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum352091_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum352092_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum352092_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum352092_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum352092_class(1,0,0)==3);
 assert(ac4_metal_census2p221split2093_class(0,1,1)==0);
 assert(ac4_metal_census2p221split2093_class(1,1,0)==1);
 assert(ac4_metal_census2p221split2093_class(1,0,1)==2);
 assert(ac4_metal_census2p221split2093_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum352094_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum352094_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum352094_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum352094_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum362095_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum362095_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum362095_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum362095_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum362096_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum362096_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum362096_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum362096_class(1,0,0)==3);
 assert(ac4_metal_census2p222split2097_class(0,1,1)==0);
 assert(ac4_metal_census2p222split2097_class(1,1,0)==1);
 assert(ac4_metal_census2p222split2097_class(1,0,1)==2);
 assert(ac4_metal_census2p222split2097_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum362098_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum362098_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum362098_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum362098_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum362099_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum362099_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum362099_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum362099_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum362100_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum362100_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum362100_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum362100_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum362101_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum362101_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum362101_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum362101_class(1,0,0)==3);
 assert(ac4_metal_census2p223split2102_class(0,1,1)==0);
 assert(ac4_metal_census2p223split2102_class(1,1,0)==1);
 assert(ac4_metal_census2p223split2102_class(1,0,1)==2);
 assert(ac4_metal_census2p223split2102_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum362103_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum362103_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum362103_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum362103_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum362104_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum362104_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum362104_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum362104_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum362105_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum362105_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum362105_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum362105_class(1,0,0)==3);
 assert(ac4_metal_census2p224split2106_class(0,1,1)==0);
 assert(ac4_metal_census2p224split2106_class(1,1,0)==1);
 assert(ac4_metal_census2p224split2106_class(1,0,1)==2);
 assert(ac4_metal_census2p224split2106_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum362107_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum362107_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum362107_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum362107_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum372108_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum372108_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum372108_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum372108_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum372109_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum372109_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum372109_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum372109_class(1,0,0)==3);
 assert(ac4_metal_census2p225split2110_class(0,1,1)==0);
 assert(ac4_metal_census2p225split2110_class(1,1,0)==1);
 assert(ac4_metal_census2p225split2110_class(1,0,1)==2);
 assert(ac4_metal_census2p225split2110_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum372111_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum372111_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum372111_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum372111_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum372112_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum372112_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum372112_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum372112_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum372113_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum372113_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum372113_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum372113_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum372114_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum372114_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum372114_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum372114_class(1,0,0)==3);
 assert(ac4_metal_census2p226split2115_class(0,1,1)==0);
 assert(ac4_metal_census2p226split2115_class(1,1,0)==1);
 assert(ac4_metal_census2p226split2115_class(1,0,1)==2);
 assert(ac4_metal_census2p226split2115_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum372116_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum372116_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum372116_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum372116_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum372117_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum372117_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum372117_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum372117_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum372118_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum372118_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum372118_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum372118_class(1,0,0)==3);
 assert(ac4_metal_census2p227split2119_class(0,1,1)==0);
 assert(ac4_metal_census2p227split2119_class(1,1,0)==1);
 assert(ac4_metal_census2p227split2119_class(1,0,1)==2);
 assert(ac4_metal_census2p227split2119_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum372120_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum372120_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum372120_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum372120_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum382121_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum382121_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum382121_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum382121_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum382122_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum382122_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum382122_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum382122_class(1,0,0)==3);
 assert(ac4_metal_census2p228split2123_class(0,1,1)==0);
 assert(ac4_metal_census2p228split2123_class(1,1,0)==1);
 assert(ac4_metal_census2p228split2123_class(1,0,1)==2);
 assert(ac4_metal_census2p228split2123_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum382124_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum382124_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum382124_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum382124_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum382125_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum382125_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum382125_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum382125_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum382126_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum382126_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum382126_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum382126_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum382127_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum382127_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum382127_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum382127_class(1,0,0)==3);
 assert(ac4_metal_census2p229split2128_class(0,1,1)==0);
 assert(ac4_metal_census2p229split2128_class(1,1,0)==1);
 assert(ac4_metal_census2p229split2128_class(1,0,1)==2);
 assert(ac4_metal_census2p229split2128_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum382129_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum382129_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum382129_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum382129_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum382130_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum382130_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum382130_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum382130_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum382131_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum382131_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum382131_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum382131_class(1,0,0)==3);
 assert(ac4_metal_census2p230split2132_class(0,1,1)==0);
 assert(ac4_metal_census2p230split2132_class(1,1,0)==1);
 assert(ac4_metal_census2p230split2132_class(1,0,1)==2);
 assert(ac4_metal_census2p230split2132_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum382133_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum382133_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum382133_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum382133_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum392134_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum392134_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum392134_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum392134_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum392135_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum392135_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum392135_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum392135_class(1,0,0)==3);
 assert(ac4_metal_census2p231split2136_class(0,1,1)==0);
 assert(ac4_metal_census2p231split2136_class(1,1,0)==1);
 assert(ac4_metal_census2p231split2136_class(1,0,1)==2);
 assert(ac4_metal_census2p231split2136_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum392137_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum392137_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum392137_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum392137_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum392138_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum392138_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum392138_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum392138_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum392139_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum392139_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum392139_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum392139_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum392140_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum392140_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum392140_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum392140_class(1,0,0)==3);
 assert(ac4_metal_census2p232split2141_class(0,1,1)==0);
 assert(ac4_metal_census2p232split2141_class(1,1,0)==1);
 assert(ac4_metal_census2p232split2141_class(1,0,1)==2);
 assert(ac4_metal_census2p232split2141_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum392142_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum392142_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum392142_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum392142_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum392143_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum392143_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum392143_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum392143_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum392144_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum392144_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum392144_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum392144_class(1,0,0)==3);
 assert(ac4_metal_census2p233split2145_class(0,1,1)==0);
 assert(ac4_metal_census2p233split2145_class(1,1,0)==1);
 assert(ac4_metal_census2p233split2145_class(1,0,1)==2);
 assert(ac4_metal_census2p233split2145_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum392146_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum392146_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum392146_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum392146_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum402147_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum402147_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum402147_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum402147_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum402148_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum402148_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum402148_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum402148_class(1,0,0)==3);
 assert(ac4_metal_census2p234split2149_class(0,1,1)==0);
 assert(ac4_metal_census2p234split2149_class(1,1,0)==1);
 assert(ac4_metal_census2p234split2149_class(1,0,1)==2);
 assert(ac4_metal_census2p234split2149_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum402150_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum402150_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum402150_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum402150_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum402151_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum402151_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum402151_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum402151_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum402152_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum402152_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum402152_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum402152_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum402153_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum402153_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum402153_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum402153_class(1,0,0)==3);
 assert(ac4_metal_census2p235split2154_class(0,1,1)==0);
 assert(ac4_metal_census2p235split2154_class(1,1,0)==1);
 assert(ac4_metal_census2p235split2154_class(1,0,1)==2);
 assert(ac4_metal_census2p235split2154_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum402155_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum402155_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum402155_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum402155_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum402156_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum402156_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum402156_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum402156_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum402157_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum402157_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum402157_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum402157_class(1,0,0)==3);
 assert(ac4_metal_census2p236split2158_class(0,1,1)==0);
 assert(ac4_metal_census2p236split2158_class(1,1,0)==1);
 assert(ac4_metal_census2p236split2158_class(1,0,1)==2);
 assert(ac4_metal_census2p236split2158_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum402159_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum402159_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum402159_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum402159_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum412160_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum412160_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum412160_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum412160_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum412161_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum412161_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum412161_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum412161_class(1,0,0)==3);
 assert(ac4_metal_census2p237split2162_class(0,1,1)==0);
 assert(ac4_metal_census2p237split2162_class(1,1,0)==1);
 assert(ac4_metal_census2p237split2162_class(1,0,1)==2);
 assert(ac4_metal_census2p237split2162_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum412163_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum412163_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum412163_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum412163_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum412164_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum412164_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum412164_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum412164_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum412165_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum412165_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum412165_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum412165_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum412166_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum412166_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum412166_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum412166_class(1,0,0)==3);
 assert(ac4_metal_census2p238split2167_class(0,1,1)==0);
 assert(ac4_metal_census2p238split2167_class(1,1,0)==1);
 assert(ac4_metal_census2p238split2167_class(1,0,1)==2);
 assert(ac4_metal_census2p238split2167_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum412168_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum412168_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum412168_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum412168_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum412169_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum412169_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum412169_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum412169_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum412170_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum412170_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum412170_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum412170_class(1,0,0)==3);
 assert(ac4_metal_census2p239split2171_class(0,1,1)==0);
 assert(ac4_metal_census2p239split2171_class(1,1,0)==1);
 assert(ac4_metal_census2p239split2171_class(1,0,1)==2);
 assert(ac4_metal_census2p239split2171_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum412172_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum412172_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum412172_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum412172_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum422173_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum422173_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum422173_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum422173_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum422174_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum422174_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum422174_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum422174_class(1,0,0)==3);
 assert(ac4_metal_census2p240split2175_class(0,1,1)==0);
 assert(ac4_metal_census2p240split2175_class(1,1,0)==1);
 assert(ac4_metal_census2p240split2175_class(1,0,1)==2);
 assert(ac4_metal_census2p240split2175_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum422176_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum422176_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum422176_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum422176_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum422177_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum422177_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum422177_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum422177_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum422178_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum422178_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum422178_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum422178_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum422179_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum422179_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum422179_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum422179_class(1,0,0)==3);
 assert(ac4_metal_census2p241split2180_class(0,1,1)==0);
 assert(ac4_metal_census2p241split2180_class(1,1,0)==1);
 assert(ac4_metal_census2p241split2180_class(1,0,1)==2);
 assert(ac4_metal_census2p241split2180_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum422181_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum422181_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum422181_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum422181_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum422182_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum422182_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum422182_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum422182_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum422183_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum422183_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum422183_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum422183_class(1,0,0)==3);
 assert(ac4_metal_census2p242split2184_class(0,1,1)==0);
 assert(ac4_metal_census2p242split2184_class(1,1,0)==1);
 assert(ac4_metal_census2p242split2184_class(1,0,1)==2);
 assert(ac4_metal_census2p242split2184_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum422185_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum422185_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum422185_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum422185_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum432186_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum432186_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum432186_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum432186_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum432187_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum432187_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum432187_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum432187_class(1,0,0)==3);
 assert(ac4_metal_census2p243split2188_class(0,1,1)==0);
 assert(ac4_metal_census2p243split2188_class(1,1,0)==1);
 assert(ac4_metal_census2p243split2188_class(1,0,1)==2);
 assert(ac4_metal_census2p243split2188_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum432189_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum432189_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum432189_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum432189_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum432190_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum432190_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum432190_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum432190_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum432191_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum432191_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum432191_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum432191_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum432192_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum432192_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum432192_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum432192_class(1,0,0)==3);
 assert(ac4_metal_census2p244split2193_class(0,1,1)==0);
 assert(ac4_metal_census2p244split2193_class(1,1,0)==1);
 assert(ac4_metal_census2p244split2193_class(1,0,1)==2);
 assert(ac4_metal_census2p244split2193_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum432194_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum432194_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum432194_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum432194_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum432195_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum432195_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum432195_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum432195_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum432196_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum432196_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum432196_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum432196_class(1,0,0)==3);
 assert(ac4_metal_census2p245split2197_class(0,1,1)==0);
 assert(ac4_metal_census2p245split2197_class(1,1,0)==1);
 assert(ac4_metal_census2p245split2197_class(1,0,1)==2);
 assert(ac4_metal_census2p245split2197_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum432198_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum432198_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum432198_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum432198_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum442199_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum442199_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum442199_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum442199_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum442200_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum442200_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum442200_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum442200_class(1,0,0)==3);
 assert(ac4_metal_census2p246split2201_class(0,1,1)==0);
 assert(ac4_metal_census2p246split2201_class(1,1,0)==1);
 assert(ac4_metal_census2p246split2201_class(1,0,1)==2);
 assert(ac4_metal_census2p246split2201_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum442202_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum442202_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum442202_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum442202_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum442203_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum442203_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum442203_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum442203_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum442204_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum442204_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum442204_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum442204_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum442205_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum442205_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum442205_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum442205_class(1,0,0)==3);
 assert(ac4_metal_census2p247split2206_class(0,1,1)==0);
 assert(ac4_metal_census2p247split2206_class(1,1,0)==1);
 assert(ac4_metal_census2p247split2206_class(1,0,1)==2);
 assert(ac4_metal_census2p247split2206_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum442207_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum442207_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum442207_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum442207_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum442208_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum442208_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum442208_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum442208_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum442209_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum442209_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum442209_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum442209_class(1,0,0)==3);
 assert(ac4_metal_census2p248split2210_class(0,1,1)==0);
 assert(ac4_metal_census2p248split2210_class(1,1,0)==1);
 assert(ac4_metal_census2p248split2210_class(1,0,1)==2);
 assert(ac4_metal_census2p248split2210_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum442211_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum442211_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum442211_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum442211_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum452212_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum452212_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum452212_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum452212_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum452213_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum452213_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum452213_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum452213_class(1,0,0)==3);
 assert(ac4_metal_census2p249split2214_class(0,1,1)==0);
 assert(ac4_metal_census2p249split2214_class(1,1,0)==1);
 assert(ac4_metal_census2p249split2214_class(1,0,1)==2);
 assert(ac4_metal_census2p249split2214_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum452215_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum452215_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum452215_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum452215_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum452216_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum452216_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum452216_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum452216_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum452217_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum452217_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum452217_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum452217_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum452218_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum452218_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum452218_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum452218_class(1,0,0)==3);
 assert(ac4_metal_census2p250split2219_class(0,1,1)==0);
 assert(ac4_metal_census2p250split2219_class(1,1,0)==1);
 assert(ac4_metal_census2p250split2219_class(1,0,1)==2);
 assert(ac4_metal_census2p250split2219_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum452220_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum452220_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum452220_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum452220_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum452221_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum452221_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum452221_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum452221_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum452222_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum452222_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum452222_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum452222_class(1,0,0)==3);
 assert(ac4_metal_census2p251split2223_class(0,1,1)==0);
 assert(ac4_metal_census2p251split2223_class(1,1,0)==1);
 assert(ac4_metal_census2p251split2223_class(1,0,1)==2);
 assert(ac4_metal_census2p251split2223_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum452224_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum452224_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum452224_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum452224_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum462225_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum462225_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum462225_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum462225_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum462226_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum462226_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum462226_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum462226_class(1,0,0)==3);
 assert(ac4_metal_census2p252split2227_class(0,1,1)==0);
 assert(ac4_metal_census2p252split2227_class(1,1,0)==1);
 assert(ac4_metal_census2p252split2227_class(1,0,1)==2);
 assert(ac4_metal_census2p252split2227_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum462228_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum462228_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum462228_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum462228_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum462229_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum462229_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum462229_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum462229_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum462230_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum462230_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum462230_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum462230_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum462231_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum462231_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum462231_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum462231_class(1,0,0)==3);
 assert(ac4_metal_census2p253split2232_class(0,1,1)==0);
 assert(ac4_metal_census2p253split2232_class(1,1,0)==1);
 assert(ac4_metal_census2p253split2232_class(1,0,1)==2);
 assert(ac4_metal_census2p253split2232_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum462233_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum462233_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum462233_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum462233_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum462234_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum462234_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum462234_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum462234_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum462235_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum462235_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum462235_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum462235_class(1,0,0)==3);
 assert(ac4_metal_census2p254split2236_class(0,1,1)==0);
 assert(ac4_metal_census2p254split2236_class(1,1,0)==1);
 assert(ac4_metal_census2p254split2236_class(1,0,1)==2);
 assert(ac4_metal_census2p254split2236_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum462237_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum462237_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum462237_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum462237_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum472238_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum472238_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum472238_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum472238_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum472239_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum472239_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum472239_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum472239_class(1,0,0)==3);
 assert(ac4_metal_census2p255split2240_class(0,1,1)==0);
 assert(ac4_metal_census2p255split2240_class(1,1,0)==1);
 assert(ac4_metal_census2p255split2240_class(1,0,1)==2);
 assert(ac4_metal_census2p255split2240_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum472241_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum472241_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum472241_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum472241_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum472242_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum472242_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum472242_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum472242_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum472243_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum472243_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum472243_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum472243_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum472244_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum472244_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum472244_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum472244_class(1,0,0)==3);
 assert(ac4_metal_census2p256split2245_class(0,1,1)==0);
 assert(ac4_metal_census2p256split2245_class(1,1,0)==1);
 assert(ac4_metal_census2p256split2245_class(1,0,1)==2);
 assert(ac4_metal_census2p256split2245_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum472246_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum472246_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum472246_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum472246_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum472247_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum472247_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum472247_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum472247_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum472248_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum472248_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum472248_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum472248_class(1,0,0)==3);
 assert(ac4_metal_census2p257split2249_class(0,1,1)==0);
 assert(ac4_metal_census2p257split2249_class(1,1,0)==1);
 assert(ac4_metal_census2p257split2249_class(1,0,1)==2);
 assert(ac4_metal_census2p257split2249_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum472250_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum472250_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum472250_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum472250_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum482251_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum482251_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum482251_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum482251_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum482252_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum482252_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum482252_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum482252_class(1,0,0)==3);
 assert(ac4_metal_census2p258split2253_class(0,1,1)==0);
 assert(ac4_metal_census2p258split2253_class(1,1,0)==1);
 assert(ac4_metal_census2p258split2253_class(1,0,1)==2);
 assert(ac4_metal_census2p258split2253_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum482254_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum482254_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum482254_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum482254_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum482255_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum482255_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum482255_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum482255_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum482256_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum482256_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum482256_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum482256_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum482257_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum482257_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum482257_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum482257_class(1,0,0)==3);
 assert(ac4_metal_census2p259split2258_class(0,1,1)==0);
 assert(ac4_metal_census2p259split2258_class(1,1,0)==1);
 assert(ac4_metal_census2p259split2258_class(1,0,1)==2);
 assert(ac4_metal_census2p259split2258_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum482259_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum482259_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum482259_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum482259_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum482260_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum482260_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum482260_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum482260_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum482261_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum482261_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum482261_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum482261_class(1,0,0)==3);
 assert(ac4_metal_census2p260split2262_class(0,1,1)==0);
 assert(ac4_metal_census2p260split2262_class(1,1,0)==1);
 assert(ac4_metal_census2p260split2262_class(1,0,1)==2);
 assert(ac4_metal_census2p260split2262_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum482263_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum482263_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum482263_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum482263_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum492264_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum492264_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum492264_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum492264_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum492265_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum492265_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum492265_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum492265_class(1,0,0)==3);
 assert(ac4_metal_census2p261split2266_class(0,1,1)==0);
 assert(ac4_metal_census2p261split2266_class(1,1,0)==1);
 assert(ac4_metal_census2p261split2266_class(1,0,1)==2);
 assert(ac4_metal_census2p261split2266_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum492267_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum492267_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum492267_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum492267_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum492268_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum492268_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum492268_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum492268_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum492269_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum492269_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum492269_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum492269_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum492270_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum492270_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum492270_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum492270_class(1,0,0)==3);
 assert(ac4_metal_census2p262split2271_class(0,1,1)==0);
 assert(ac4_metal_census2p262split2271_class(1,1,0)==1);
 assert(ac4_metal_census2p262split2271_class(1,0,1)==2);
 assert(ac4_metal_census2p262split2271_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum492272_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum492272_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum492272_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum492272_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum492273_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum492273_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum492273_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum492273_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum492274_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum492274_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum492274_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum492274_class(1,0,0)==3);
 assert(ac4_metal_census2p263split2275_class(0,1,1)==0);
 assert(ac4_metal_census2p263split2275_class(1,1,0)==1);
 assert(ac4_metal_census2p263split2275_class(1,0,1)==2);
 assert(ac4_metal_census2p263split2275_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum492276_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum492276_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum492276_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum492276_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum502277_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum502277_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum502277_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum502277_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum502278_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum502278_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum502278_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum502278_class(1,0,0)==3);
 assert(ac4_metal_census2p264split2279_class(0,1,1)==0);
 assert(ac4_metal_census2p264split2279_class(1,1,0)==1);
 assert(ac4_metal_census2p264split2279_class(1,0,1)==2);
 assert(ac4_metal_census2p264split2279_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum502280_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum502280_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum502280_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum502280_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum502281_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum502281_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum502281_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum502281_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum502282_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum502282_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum502282_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum502282_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum502283_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum502283_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum502283_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum502283_class(1,0,0)==3);
 assert(ac4_metal_census2p265split2284_class(0,1,1)==0);
 assert(ac4_metal_census2p265split2284_class(1,1,0)==1);
 assert(ac4_metal_census2p265split2284_class(1,0,1)==2);
 assert(ac4_metal_census2p265split2284_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum502285_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum502285_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum502285_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum502285_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum502286_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum502286_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum502286_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum502286_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum502287_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum502287_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum502287_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum502287_class(1,0,0)==3);
 assert(ac4_metal_census2p266split2288_class(0,1,1)==0);
 assert(ac4_metal_census2p266split2288_class(1,1,0)==1);
 assert(ac4_metal_census2p266split2288_class(1,0,1)==2);
 assert(ac4_metal_census2p266split2288_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum502289_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum502289_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum502289_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum502289_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum512290_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum512290_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum512290_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum512290_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum512291_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum512291_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum512291_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum512291_class(1,0,0)==3);
 assert(ac4_metal_census2p267split2292_class(0,1,1)==0);
 assert(ac4_metal_census2p267split2292_class(1,1,0)==1);
 assert(ac4_metal_census2p267split2292_class(1,0,1)==2);
 assert(ac4_metal_census2p267split2292_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum512293_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum512293_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum512293_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum512293_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum512294_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum512294_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum512294_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum512294_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum512295_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum512295_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum512295_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum512295_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum512296_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum512296_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum512296_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum512296_class(1,0,0)==3);
 assert(ac4_metal_census2p268split2297_class(0,1,1)==0);
 assert(ac4_metal_census2p268split2297_class(1,1,0)==1);
 assert(ac4_metal_census2p268split2297_class(1,0,1)==2);
 assert(ac4_metal_census2p268split2297_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum512298_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum512298_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum512298_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum512298_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum512299_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum512299_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum512299_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum512299_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum512300_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum512300_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum512300_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum512300_class(1,0,0)==3);
 assert(ac4_metal_census2p269split2301_class(0,1,1)==0);
 assert(ac4_metal_census2p269split2301_class(1,1,0)==1);
 assert(ac4_metal_census2p269split2301_class(1,0,1)==2);
 assert(ac4_metal_census2p269split2301_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum512302_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum512302_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum512302_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum512302_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum522303_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum522303_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum522303_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum522303_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum522304_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum522304_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum522304_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum522304_class(1,0,0)==3);
 assert(ac4_metal_census2p270split2305_class(0,1,1)==0);
 assert(ac4_metal_census2p270split2305_class(1,1,0)==1);
 assert(ac4_metal_census2p270split2305_class(1,0,1)==2);
 assert(ac4_metal_census2p270split2305_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum522306_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum522306_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum522306_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum522306_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum522307_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum522307_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum522307_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum522307_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum522308_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum522308_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum522308_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum522308_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum522309_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum522309_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum522309_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum522309_class(1,0,0)==3);
 assert(ac4_metal_census2p271split2310_class(0,1,1)==0);
 assert(ac4_metal_census2p271split2310_class(1,1,0)==1);
 assert(ac4_metal_census2p271split2310_class(1,0,1)==2);
 assert(ac4_metal_census2p271split2310_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum522311_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum522311_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum522311_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum522311_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum522312_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum522312_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum522312_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum522312_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum522313_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum522313_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum522313_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum522313_class(1,0,0)==3);
 assert(ac4_metal_census2p272split2314_class(0,1,1)==0);
 assert(ac4_metal_census2p272split2314_class(1,1,0)==1);
 assert(ac4_metal_census2p272split2314_class(1,0,1)==2);
 assert(ac4_metal_census2p272split2314_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum522315_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum522315_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum522315_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum522315_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum532316_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum532316_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum532316_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum532316_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum532317_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum532317_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum532317_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum532317_class(1,0,0)==3);
 assert(ac4_metal_census2p273split2318_class(0,1,1)==0);
 assert(ac4_metal_census2p273split2318_class(1,1,0)==1);
 assert(ac4_metal_census2p273split2318_class(1,0,1)==2);
 assert(ac4_metal_census2p273split2318_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum532319_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum532319_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum532319_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum532319_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum532320_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum532320_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum532320_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum532320_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum532321_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum532321_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum532321_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum532321_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum532322_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum532322_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum532322_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum532322_class(1,0,0)==3);
 assert(ac4_metal_census2p274split2323_class(0,1,1)==0);
 assert(ac4_metal_census2p274split2323_class(1,1,0)==1);
 assert(ac4_metal_census2p274split2323_class(1,0,1)==2);
 assert(ac4_metal_census2p274split2323_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum532324_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum532324_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum532324_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum532324_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum532325_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum532325_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum532325_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum532325_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum532326_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum532326_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum532326_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum532326_class(1,0,0)==3);
 assert(ac4_metal_census2p275split2327_class(0,1,1)==0);
 assert(ac4_metal_census2p275split2327_class(1,1,0)==1);
 assert(ac4_metal_census2p275split2327_class(1,0,1)==2);
 assert(ac4_metal_census2p275split2327_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum532328_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum532328_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum532328_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum532328_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum542329_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum542329_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum542329_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum542329_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum542330_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum542330_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum542330_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum542330_class(1,0,0)==3);
 assert(ac4_metal_census2p276split2331_class(0,1,1)==0);
 assert(ac4_metal_census2p276split2331_class(1,1,0)==1);
 assert(ac4_metal_census2p276split2331_class(1,0,1)==2);
 assert(ac4_metal_census2p276split2331_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum542332_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum542332_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum542332_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum542332_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum542333_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum542333_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum542333_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum542333_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum542334_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum542334_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum542334_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum542334_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum542335_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum542335_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum542335_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum542335_class(1,0,0)==3);
 assert(ac4_metal_census2p277split2336_class(0,1,1)==0);
 assert(ac4_metal_census2p277split2336_class(1,1,0)==1);
 assert(ac4_metal_census2p277split2336_class(1,0,1)==2);
 assert(ac4_metal_census2p277split2336_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum542337_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum542337_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum542337_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum542337_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum542338_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum542338_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum542338_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum542338_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum542339_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum542339_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum542339_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum542339_class(1,0,0)==3);
 assert(ac4_metal_census2p278split2340_class(0,1,1)==0);
 assert(ac4_metal_census2p278split2340_class(1,1,0)==1);
 assert(ac4_metal_census2p278split2340_class(1,0,1)==2);
 assert(ac4_metal_census2p278split2340_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum542341_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum542341_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum542341_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum542341_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum552342_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum552342_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum552342_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum552342_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum552343_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum552343_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum552343_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum552343_class(1,0,0)==3);
 assert(ac4_metal_census2p279split2344_class(0,1,1)==0);
 assert(ac4_metal_census2p279split2344_class(1,1,0)==1);
 assert(ac4_metal_census2p279split2344_class(1,0,1)==2);
 assert(ac4_metal_census2p279split2344_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum552345_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum552345_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum552345_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum552345_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum552346_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum552346_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum552346_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum552346_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum552347_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum552347_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum552347_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum552347_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum552348_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum552348_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum552348_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum552348_class(1,0,0)==3);
 assert(ac4_metal_census2p280split2349_class(0,1,1)==0);
 assert(ac4_metal_census2p280split2349_class(1,1,0)==1);
 assert(ac4_metal_census2p280split2349_class(1,0,1)==2);
 assert(ac4_metal_census2p280split2349_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum552350_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum552350_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum552350_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum552350_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum552351_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum552351_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum552351_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum552351_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum552352_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum552352_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum552352_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum552352_class(1,0,0)==3);
 assert(ac4_metal_census2p281split2353_class(0,1,1)==0);
 assert(ac4_metal_census2p281split2353_class(1,1,0)==1);
 assert(ac4_metal_census2p281split2353_class(1,0,1)==2);
 assert(ac4_metal_census2p281split2353_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum552354_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum552354_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum552354_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum552354_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum562355_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum562355_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum562355_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum562355_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum562356_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum562356_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum562356_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum562356_class(1,0,0)==3);
 assert(ac4_metal_census2p282split2357_class(0,1,1)==0);
 assert(ac4_metal_census2p282split2357_class(1,1,0)==1);
 assert(ac4_metal_census2p282split2357_class(1,0,1)==2);
 assert(ac4_metal_census2p282split2357_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum562358_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum562358_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum562358_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum562358_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum562359_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum562359_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum562359_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum562359_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum562360_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum562360_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum562360_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum562360_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum562361_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum562361_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum562361_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum562361_class(1,0,0)==3);
 assert(ac4_metal_census2p283split2362_class(0,1,1)==0);
 assert(ac4_metal_census2p283split2362_class(1,1,0)==1);
 assert(ac4_metal_census2p283split2362_class(1,0,1)==2);
 assert(ac4_metal_census2p283split2362_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum562363_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum562363_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum562363_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum562363_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum562364_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum562364_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum562364_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum562364_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum562365_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum562365_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum562365_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum562365_class(1,0,0)==3);
 assert(ac4_metal_census2p284split2366_class(0,1,1)==0);
 assert(ac4_metal_census2p284split2366_class(1,1,0)==1);
 assert(ac4_metal_census2p284split2366_class(1,0,1)==2);
 assert(ac4_metal_census2p284split2366_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum562367_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum562367_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum562367_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum562367_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum572368_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum572368_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum572368_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum572368_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum572369_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum572369_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum572369_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum572369_class(1,0,0)==3);
 assert(ac4_metal_census2p285split2370_class(0,1,1)==0);
 assert(ac4_metal_census2p285split2370_class(1,1,0)==1);
 assert(ac4_metal_census2p285split2370_class(1,0,1)==2);
 assert(ac4_metal_census2p285split2370_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum572371_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum572371_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum572371_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum572371_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum572372_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum572372_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum572372_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum572372_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum572373_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum572373_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum572373_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum572373_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum572374_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum572374_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum572374_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum572374_class(1,0,0)==3);
 assert(ac4_metal_census2p286split2375_class(0,1,1)==0);
 assert(ac4_metal_census2p286split2375_class(1,1,0)==1);
 assert(ac4_metal_census2p286split2375_class(1,0,1)==2);
 assert(ac4_metal_census2p286split2375_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum572376_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum572376_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum572376_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum572376_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum572377_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum572377_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum572377_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum572377_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum572378_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum572378_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum572378_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum572378_class(1,0,0)==3);
 assert(ac4_metal_census2p287split2379_class(0,1,1)==0);
 assert(ac4_metal_census2p287split2379_class(1,1,0)==1);
 assert(ac4_metal_census2p287split2379_class(1,0,1)==2);
 assert(ac4_metal_census2p287split2379_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum572380_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum572380_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum572380_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum572380_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum582381_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum582381_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum582381_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum582381_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum582382_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum582382_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum582382_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum582382_class(1,0,0)==3);
 assert(ac4_metal_census2p288split2383_class(0,1,1)==0);
 assert(ac4_metal_census2p288split2383_class(1,1,0)==1);
 assert(ac4_metal_census2p288split2383_class(1,0,1)==2);
 assert(ac4_metal_census2p288split2383_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum582384_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum582384_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum582384_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum582384_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum582385_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum582385_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum582385_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum582385_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum582386_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum582386_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum582386_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum582386_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum582387_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum582387_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum582387_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum582387_class(1,0,0)==3);
 assert(ac4_metal_census2p289split2388_class(0,1,1)==0);
 assert(ac4_metal_census2p289split2388_class(1,1,0)==1);
 assert(ac4_metal_census2p289split2388_class(1,0,1)==2);
 assert(ac4_metal_census2p289split2388_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum582389_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum582389_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum582389_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum582389_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum582390_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum582390_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum582390_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum582390_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum582391_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum582391_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum582391_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum582391_class(1,0,0)==3);
 assert(ac4_metal_census2p290split2392_class(0,1,1)==0);
 assert(ac4_metal_census2p290split2392_class(1,1,0)==1);
 assert(ac4_metal_census2p290split2392_class(1,0,1)==2);
 assert(ac4_metal_census2p290split2392_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum582393_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum582393_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum582393_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum582393_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum592394_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum592394_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum592394_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum592394_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum592395_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum592395_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum592395_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum592395_class(1,0,0)==3);
 assert(ac4_metal_census2p291split2396_class(0,1,1)==0);
 assert(ac4_metal_census2p291split2396_class(1,1,0)==1);
 assert(ac4_metal_census2p291split2396_class(1,0,1)==2);
 assert(ac4_metal_census2p291split2396_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum592397_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum592397_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum592397_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum592397_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum592398_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum592398_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum592398_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum592398_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum592399_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum592399_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum592399_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum592399_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum592400_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum592400_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum592400_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum592400_class(1,0,0)==3);
 assert(ac4_metal_census2p292split2401_class(0,1,1)==0);
 assert(ac4_metal_census2p292split2401_class(1,1,0)==1);
 assert(ac4_metal_census2p292split2401_class(1,0,1)==2);
 assert(ac4_metal_census2p292split2401_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum592402_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum592402_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum592402_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum592402_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum592403_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum592403_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum592403_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum592403_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum592404_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum592404_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum592404_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum592404_class(1,0,0)==3);
 assert(ac4_metal_census2p293split2405_class(0,1,1)==0);
 assert(ac4_metal_census2p293split2405_class(1,1,0)==1);
 assert(ac4_metal_census2p293split2405_class(1,0,1)==2);
 assert(ac4_metal_census2p293split2405_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum592406_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum592406_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum592406_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum592406_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum602407_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum602407_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum602407_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum602407_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum602408_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum602408_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum602408_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum602408_class(1,0,0)==3);
 assert(ac4_metal_census2p294split2409_class(0,1,1)==0);
 assert(ac4_metal_census2p294split2409_class(1,1,0)==1);
 assert(ac4_metal_census2p294split2409_class(1,0,1)==2);
 assert(ac4_metal_census2p294split2409_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum602410_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum602410_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum602410_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum602410_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum602411_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum602411_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum602411_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum602411_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum602412_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum602412_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum602412_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum602412_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum602413_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum602413_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum602413_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum602413_class(1,0,0)==3);
 assert(ac4_metal_census2p295split2414_class(0,1,1)==0);
 assert(ac4_metal_census2p295split2414_class(1,1,0)==1);
 assert(ac4_metal_census2p295split2414_class(1,0,1)==2);
 assert(ac4_metal_census2p295split2414_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum602415_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum602415_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum602415_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum602415_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum602416_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum602416_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum602416_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum602416_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum602417_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum602417_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum602417_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum602417_class(1,0,0)==3);
 assert(ac4_metal_census2p296split2418_class(0,1,1)==0);
 assert(ac4_metal_census2p296split2418_class(1,1,0)==1);
 assert(ac4_metal_census2p296split2418_class(1,0,1)==2);
 assert(ac4_metal_census2p296split2418_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum602419_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum602419_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum602419_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum602419_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum612420_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum612420_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum612420_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum612420_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum612421_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum612421_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum612421_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum612421_class(1,0,0)==3);
 assert(ac4_metal_census2p297split2422_class(0,1,1)==0);
 assert(ac4_metal_census2p297split2422_class(1,1,0)==1);
 assert(ac4_metal_census2p297split2422_class(1,0,1)==2);
 assert(ac4_metal_census2p297split2422_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum612423_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum612423_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum612423_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum612423_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum612424_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum612424_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum612424_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum612424_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum612425_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum612425_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum612425_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum612425_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum612426_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum612426_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum612426_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum612426_class(1,0,0)==3);
 assert(ac4_metal_census2p298split2427_class(0,1,1)==0);
 assert(ac4_metal_census2p298split2427_class(1,1,0)==1);
 assert(ac4_metal_census2p298split2427_class(1,0,1)==2);
 assert(ac4_metal_census2p298split2427_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum612428_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum612428_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum612428_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum612428_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum612429_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum612429_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum612429_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum612429_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum612430_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum612430_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum612430_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum612430_class(1,0,0)==3);
 assert(ac4_metal_census2p299split2431_class(0,1,1)==0);
 assert(ac4_metal_census2p299split2431_class(1,1,0)==1);
 assert(ac4_metal_census2p299split2431_class(1,0,1)==2);
 assert(ac4_metal_census2p299split2431_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum612432_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum612432_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum612432_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum612432_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum622433_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum622433_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum622433_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum622433_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum622434_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum622434_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum622434_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum622434_class(1,0,0)==3);
 assert(ac4_metal_census2p300split2435_class(0,1,1)==0);
 assert(ac4_metal_census2p300split2435_class(1,1,0)==1);
 assert(ac4_metal_census2p300split2435_class(1,0,1)==2);
 assert(ac4_metal_census2p300split2435_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum622436_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum622436_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum622436_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum622436_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum622437_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum622437_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum622437_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum622437_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum622438_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum622438_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum622438_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum622438_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum622439_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum622439_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum622439_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum622439_class(1,0,0)==3);
 assert(ac4_metal_census2p301split2440_class(0,1,1)==0);
 assert(ac4_metal_census2p301split2440_class(1,1,0)==1);
 assert(ac4_metal_census2p301split2440_class(1,0,1)==2);
 assert(ac4_metal_census2p301split2440_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum622441_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum622441_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum622441_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum622441_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum622442_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum622442_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum622442_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum622442_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum622443_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum622443_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum622443_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum622443_class(1,0,0)==3);
 assert(ac4_metal_census2p302split2444_class(0,1,1)==0);
 assert(ac4_metal_census2p302split2444_class(1,1,0)==1);
 assert(ac4_metal_census2p302split2444_class(1,0,1)==2);
 assert(ac4_metal_census2p302split2444_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum622445_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum622445_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum622445_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum622445_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum632446_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum632446_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum632446_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum632446_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum632447_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum632447_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum632447_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum632447_class(1,0,0)==3);
 assert(ac4_metal_census2p303split2448_class(0,1,1)==0);
 assert(ac4_metal_census2p303split2448_class(1,1,0)==1);
 assert(ac4_metal_census2p303split2448_class(1,0,1)==2);
 assert(ac4_metal_census2p303split2448_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum632449_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum632449_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum632449_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum632449_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum632450_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum632450_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum632450_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum632450_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum632451_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum632451_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum632451_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum632451_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum632452_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum632452_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum632452_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum632452_class(1,0,0)==3);
 assert(ac4_metal_census2p304split2453_class(0,1,1)==0);
 assert(ac4_metal_census2p304split2453_class(1,1,0)==1);
 assert(ac4_metal_census2p304split2453_class(1,0,1)==2);
 assert(ac4_metal_census2p304split2453_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum632454_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum632454_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum632454_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum632454_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum632455_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum632455_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum632455_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum632455_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum632456_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum632456_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum632456_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum632456_class(1,0,0)==3);
 assert(ac4_metal_census2p305split2457_class(0,1,1)==0);
 assert(ac4_metal_census2p305split2457_class(1,1,0)==1);
 assert(ac4_metal_census2p305split2457_class(1,0,1)==2);
 assert(ac4_metal_census2p305split2457_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum632458_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum632458_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum632458_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum632458_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum642459_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum642459_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum642459_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum642459_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum642460_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum642460_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum642460_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum642460_class(1,0,0)==3);
 assert(ac4_metal_census2p306split2461_class(0,1,1)==0);
 assert(ac4_metal_census2p306split2461_class(1,1,0)==1);
 assert(ac4_metal_census2p306split2461_class(1,0,1)==2);
 assert(ac4_metal_census2p306split2461_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum642462_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum642462_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum642462_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum642462_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum642463_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum642463_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum642463_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum642463_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum642464_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum642464_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum642464_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum642464_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum642465_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum642465_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum642465_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum642465_class(1,0,0)==3);
 assert(ac4_metal_census2p307split2466_class(0,1,1)==0);
 assert(ac4_metal_census2p307split2466_class(1,1,0)==1);
 assert(ac4_metal_census2p307split2466_class(1,0,1)==2);
 assert(ac4_metal_census2p307split2466_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum642467_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum642467_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum642467_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum642467_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum642468_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum642468_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum642468_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum642468_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum642469_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum642469_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum642469_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum642469_class(1,0,0)==3);
 assert(ac4_metal_census2p308split2470_class(0,1,1)==0);
 assert(ac4_metal_census2p308split2470_class(1,1,0)==1);
 assert(ac4_metal_census2p308split2470_class(1,0,1)==2);
 assert(ac4_metal_census2p308split2470_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum642471_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum642471_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum642471_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum642471_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum652472_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum652472_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum652472_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum652472_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum652473_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum652473_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum652473_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum652473_class(1,0,0)==3);
 assert(ac4_metal_census2p309split2474_class(0,1,1)==0);
 assert(ac4_metal_census2p309split2474_class(1,1,0)==1);
 assert(ac4_metal_census2p309split2474_class(1,0,1)==2);
 assert(ac4_metal_census2p309split2474_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum652475_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum652475_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum652475_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum652475_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum652476_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum652476_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum652476_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum652476_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum652477_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum652477_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum652477_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum652477_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum652478_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum652478_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum652478_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum652478_class(1,0,0)==3);
 assert(ac4_metal_census2p310split2479_class(0,1,1)==0);
 assert(ac4_metal_census2p310split2479_class(1,1,0)==1);
 assert(ac4_metal_census2p310split2479_class(1,0,1)==2);
 assert(ac4_metal_census2p310split2479_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum652480_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum652480_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum652480_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum652480_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum652481_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum652481_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum652481_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum652481_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum652482_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum652482_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum652482_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum652482_class(1,0,0)==3);
 assert(ac4_metal_census2p311split2483_class(0,1,1)==0);
 assert(ac4_metal_census2p311split2483_class(1,1,0)==1);
 assert(ac4_metal_census2p311split2483_class(1,0,1)==2);
 assert(ac4_metal_census2p311split2483_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum652484_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum652484_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum652484_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum652484_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum662485_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum662485_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum662485_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum662485_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum662486_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum662486_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum662486_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum662486_class(1,0,0)==3);
 assert(ac4_metal_census2p312split2487_class(0,1,1)==0);
 assert(ac4_metal_census2p312split2487_class(1,1,0)==1);
 assert(ac4_metal_census2p312split2487_class(1,0,1)==2);
 assert(ac4_metal_census2p312split2487_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum662488_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum662488_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum662488_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum662488_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum662489_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum662489_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum662489_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum662489_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum662490_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum662490_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum662490_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum662490_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum662491_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum662491_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum662491_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum662491_class(1,0,0)==3);
 assert(ac4_metal_census2p313split2492_class(0,1,1)==0);
 assert(ac4_metal_census2p313split2492_class(1,1,0)==1);
 assert(ac4_metal_census2p313split2492_class(1,0,1)==2);
 assert(ac4_metal_census2p313split2492_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum662493_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum662493_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum662493_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum662493_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum662494_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum662494_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum662494_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum662494_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum662495_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum662495_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum662495_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum662495_class(1,0,0)==3);
 assert(ac4_metal_census2p314split2496_class(0,1,1)==0);
 assert(ac4_metal_census2p314split2496_class(1,1,0)==1);
 assert(ac4_metal_census2p314split2496_class(1,0,1)==2);
 assert(ac4_metal_census2p314split2496_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum662497_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum662497_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum662497_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum662497_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum672498_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum672498_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum672498_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum672498_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum672499_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum672499_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum672499_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum672499_class(1,0,0)==3);
 assert(ac4_metal_census2p315split2500_class(0,1,1)==0);
 assert(ac4_metal_census2p315split2500_class(1,1,0)==1);
 assert(ac4_metal_census2p315split2500_class(1,0,1)==2);
 assert(ac4_metal_census2p315split2500_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum672501_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum672501_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum672501_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum672501_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum672502_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum672502_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum672502_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum672502_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum672503_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum672503_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum672503_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum672503_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum672504_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum672504_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum672504_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum672504_class(1,0,0)==3);
 assert(ac4_metal_census2p316split2505_class(0,1,1)==0);
 assert(ac4_metal_census2p316split2505_class(1,1,0)==1);
 assert(ac4_metal_census2p316split2505_class(1,0,1)==2);
 assert(ac4_metal_census2p316split2505_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum672506_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum672506_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum672506_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum672506_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum672507_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum672507_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum672507_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum672507_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum672508_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum672508_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum672508_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum672508_class(1,0,0)==3);
 assert(ac4_metal_census2p317split2509_class(0,1,1)==0);
 assert(ac4_metal_census2p317split2509_class(1,1,0)==1);
 assert(ac4_metal_census2p317split2509_class(1,0,1)==2);
 assert(ac4_metal_census2p317split2509_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum672510_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum672510_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum672510_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum672510_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum682511_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum682511_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum682511_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum682511_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum682512_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum682512_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum682512_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum682512_class(1,0,0)==3);
 assert(ac4_metal_census2p318split2513_class(0,1,1)==0);
 assert(ac4_metal_census2p318split2513_class(1,1,0)==1);
 assert(ac4_metal_census2p318split2513_class(1,0,1)==2);
 assert(ac4_metal_census2p318split2513_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum682514_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum682514_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum682514_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum682514_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum682515_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum682515_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum682515_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum682515_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum682516_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum682516_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum682516_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum682516_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum682517_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum682517_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum682517_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum682517_class(1,0,0)==3);
 assert(ac4_metal_census2p319split2518_class(0,1,1)==0);
 assert(ac4_metal_census2p319split2518_class(1,1,0)==1);
 assert(ac4_metal_census2p319split2518_class(1,0,1)==2);
 assert(ac4_metal_census2p319split2518_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum682519_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum682519_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum682519_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum682519_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum682520_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum682520_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum682520_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum682520_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum682521_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum682521_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum682521_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum682521_class(1,0,0)==3);
 assert(ac4_metal_census2p320split2522_class(0,1,1)==0);
 assert(ac4_metal_census2p320split2522_class(1,1,0)==1);
 assert(ac4_metal_census2p320split2522_class(1,0,1)==2);
 assert(ac4_metal_census2p320split2522_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum682523_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum682523_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum682523_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum682523_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum692524_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum692524_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum692524_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum692524_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum692525_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum692525_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum692525_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum692525_class(1,0,0)==3);
 assert(ac4_metal_census2p321split2526_class(0,1,1)==0);
 assert(ac4_metal_census2p321split2526_class(1,1,0)==1);
 assert(ac4_metal_census2p321split2526_class(1,0,1)==2);
 assert(ac4_metal_census2p321split2526_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum692527_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum692527_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum692527_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum692527_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum692528_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum692528_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum692528_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum692528_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum692529_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum692529_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum692529_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum692529_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum692530_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum692530_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum692530_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum692530_class(1,0,0)==3);
 assert(ac4_metal_census2p322split2531_class(0,1,1)==0);
 assert(ac4_metal_census2p322split2531_class(1,1,0)==1);
 assert(ac4_metal_census2p322split2531_class(1,0,1)==2);
 assert(ac4_metal_census2p322split2531_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum692532_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum692532_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum692532_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum692532_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum692533_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum692533_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum692533_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum692533_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum692534_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum692534_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum692534_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum692534_class(1,0,0)==3);
 assert(ac4_metal_census2p323split2535_class(0,1,1)==0);
 assert(ac4_metal_census2p323split2535_class(1,1,0)==1);
 assert(ac4_metal_census2p323split2535_class(1,0,1)==2);
 assert(ac4_metal_census2p323split2535_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum692536_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum692536_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum692536_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum692536_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum702537_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum702537_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum702537_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum702537_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum702538_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum702538_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum702538_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum702538_class(1,0,0)==3);
 assert(ac4_metal_census2p324split2539_class(0,1,1)==0);
 assert(ac4_metal_census2p324split2539_class(1,1,0)==1);
 assert(ac4_metal_census2p324split2539_class(1,0,1)==2);
 assert(ac4_metal_census2p324split2539_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum702540_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum702540_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum702540_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum702540_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum702541_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum702541_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum702541_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum702541_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum702542_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum702542_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum702542_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum702542_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum702543_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum702543_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum702543_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum702543_class(1,0,0)==3);
 assert(ac4_metal_census2p325split2544_class(0,1,1)==0);
 assert(ac4_metal_census2p325split2544_class(1,1,0)==1);
 assert(ac4_metal_census2p325split2544_class(1,0,1)==2);
 assert(ac4_metal_census2p325split2544_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum702545_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum702545_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum702545_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum702545_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum702546_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum702546_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum702546_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum702546_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum702547_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum702547_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum702547_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum702547_class(1,0,0)==3);
 assert(ac4_metal_census2p326split2548_class(0,1,1)==0);
 assert(ac4_metal_census2p326split2548_class(1,1,0)==1);
 assert(ac4_metal_census2p326split2548_class(1,0,1)==2);
 assert(ac4_metal_census2p326split2548_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum702549_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum702549_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum702549_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum702549_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum712550_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum712550_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum712550_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum712550_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum712551_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum712551_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum712551_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum712551_class(1,0,0)==3);
 assert(ac4_metal_census2p327split2552_class(0,1,1)==0);
 assert(ac4_metal_census2p327split2552_class(1,1,0)==1);
 assert(ac4_metal_census2p327split2552_class(1,0,1)==2);
 assert(ac4_metal_census2p327split2552_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum712553_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum712553_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum712553_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum712553_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum712554_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum712554_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum712554_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum712554_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum712555_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum712555_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum712555_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum712555_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum712556_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum712556_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum712556_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum712556_class(1,0,0)==3);
 assert(ac4_metal_census2p328split2557_class(0,1,1)==0);
 assert(ac4_metal_census2p328split2557_class(1,1,0)==1);
 assert(ac4_metal_census2p328split2557_class(1,0,1)==2);
 assert(ac4_metal_census2p328split2557_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum712558_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum712558_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum712558_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum712558_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum712559_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum712559_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum712559_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum712559_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum712560_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum712560_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum712560_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum712560_class(1,0,0)==3);
 assert(ac4_metal_census2p329split2561_class(0,1,1)==0);
 assert(ac4_metal_census2p329split2561_class(1,1,0)==1);
 assert(ac4_metal_census2p329split2561_class(1,0,1)==2);
 assert(ac4_metal_census2p329split2561_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum712562_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum712562_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum712562_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum712562_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum722563_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum722563_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum722563_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum722563_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum722564_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum722564_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum722564_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum722564_class(1,0,0)==3);
 assert(ac4_metal_census2p330split2565_class(0,1,1)==0);
 assert(ac4_metal_census2p330split2565_class(1,1,0)==1);
 assert(ac4_metal_census2p330split2565_class(1,0,1)==2);
 assert(ac4_metal_census2p330split2565_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum722566_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum722566_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum722566_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum722566_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum722567_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum722567_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum722567_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum722567_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum722568_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum722568_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum722568_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum722568_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum722569_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum722569_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum722569_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum722569_class(1,0,0)==3);
 assert(ac4_metal_census2p331split2570_class(0,1,1)==0);
 assert(ac4_metal_census2p331split2570_class(1,1,0)==1);
 assert(ac4_metal_census2p331split2570_class(1,0,1)==2);
 assert(ac4_metal_census2p331split2570_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum722571_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum722571_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum722571_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum722571_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum722572_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum722572_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum722572_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum722572_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum722573_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum722573_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum722573_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum722573_class(1,0,0)==3);
 assert(ac4_metal_census2p332split2574_class(0,1,1)==0);
 assert(ac4_metal_census2p332split2574_class(1,1,0)==1);
 assert(ac4_metal_census2p332split2574_class(1,0,1)==2);
 assert(ac4_metal_census2p332split2574_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum722575_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum722575_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum722575_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum722575_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum732576_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum732576_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum732576_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum732576_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum732577_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum732577_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum732577_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum732577_class(1,0,0)==3);
 assert(ac4_metal_census2p333split2578_class(0,1,1)==0);
 assert(ac4_metal_census2p333split2578_class(1,1,0)==1);
 assert(ac4_metal_census2p333split2578_class(1,0,1)==2);
 assert(ac4_metal_census2p333split2578_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum732579_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum732579_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum732579_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum732579_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum732580_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum732580_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum732580_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum732580_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum732581_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum732581_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum732581_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum732581_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum732582_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum732582_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum732582_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum732582_class(1,0,0)==3);
 assert(ac4_metal_census2p334split2583_class(0,1,1)==0);
 assert(ac4_metal_census2p334split2583_class(1,1,0)==1);
 assert(ac4_metal_census2p334split2583_class(1,0,1)==2);
 assert(ac4_metal_census2p334split2583_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum732584_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum732584_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum732584_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum732584_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum732585_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum732585_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum732585_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum732585_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum732586_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum732586_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum732586_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum732586_class(1,0,0)==3);
 assert(ac4_metal_census2p335split2587_class(0,1,1)==0);
 assert(ac4_metal_census2p335split2587_class(1,1,0)==1);
 assert(ac4_metal_census2p335split2587_class(1,0,1)==2);
 assert(ac4_metal_census2p335split2587_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum732588_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum732588_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum732588_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum732588_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum742589_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum742589_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum742589_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum742589_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum742590_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum742590_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum742590_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum742590_class(1,0,0)==3);
 assert(ac4_metal_census2p336split2591_class(0,1,1)==0);
 assert(ac4_metal_census2p336split2591_class(1,1,0)==1);
 assert(ac4_metal_census2p336split2591_class(1,0,1)==2);
 assert(ac4_metal_census2p336split2591_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum742592_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum742592_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum742592_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum742592_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum742593_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum742593_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum742593_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum742593_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum742594_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum742594_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum742594_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum742594_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum742595_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum742595_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum742595_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum742595_class(1,0,0)==3);
 assert(ac4_metal_census2p337split2596_class(0,1,1)==0);
 assert(ac4_metal_census2p337split2596_class(1,1,0)==1);
 assert(ac4_metal_census2p337split2596_class(1,0,1)==2);
 assert(ac4_metal_census2p337split2596_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum742597_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum742597_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum742597_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum742597_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum742598_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum742598_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum742598_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum742598_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum742599_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum742599_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum742599_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum742599_class(1,0,0)==3);
 assert(ac4_metal_census2p338split2600_class(0,1,1)==0);
 assert(ac4_metal_census2p338split2600_class(1,1,0)==1);
 assert(ac4_metal_census2p338split2600_class(1,0,1)==2);
 assert(ac4_metal_census2p338split2600_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum742601_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum742601_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum742601_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum742601_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum752602_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum752602_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum752602_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum752602_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum752603_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum752603_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum752603_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum752603_class(1,0,0)==3);
 assert(ac4_metal_census2p339split2604_class(0,1,1)==0);
 assert(ac4_metal_census2p339split2604_class(1,1,0)==1);
 assert(ac4_metal_census2p339split2604_class(1,0,1)==2);
 assert(ac4_metal_census2p339split2604_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum752605_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum752605_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum752605_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum752605_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum752606_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum752606_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum752606_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum752606_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum752607_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum752607_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum752607_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum752607_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum752608_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum752608_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum752608_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum752608_class(1,0,0)==3);
 assert(ac4_metal_census2p340split2609_class(0,1,1)==0);
 assert(ac4_metal_census2p340split2609_class(1,1,0)==1);
 assert(ac4_metal_census2p340split2609_class(1,0,1)==2);
 assert(ac4_metal_census2p340split2609_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum752610_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum752610_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum752610_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum752610_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum752611_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum752611_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum752611_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum752611_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum752612_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum752612_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum752612_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum752612_class(1,0,0)==3);
 assert(ac4_metal_census2p341split2613_class(0,1,1)==0);
 assert(ac4_metal_census2p341split2613_class(1,1,0)==1);
 assert(ac4_metal_census2p341split2613_class(1,0,1)==2);
 assert(ac4_metal_census2p341split2613_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum752614_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum752614_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum752614_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum752614_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum762615_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum762615_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum762615_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum762615_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum762616_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum762616_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum762616_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum762616_class(1,0,0)==3);
 assert(ac4_metal_census2p342split2617_class(0,1,1)==0);
 assert(ac4_metal_census2p342split2617_class(1,1,0)==1);
 assert(ac4_metal_census2p342split2617_class(1,0,1)==2);
 assert(ac4_metal_census2p342split2617_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum762618_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum762618_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum762618_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum762618_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum762619_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum762619_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum762619_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum762619_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum762620_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum762620_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum762620_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum762620_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum762621_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum762621_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum762621_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum762621_class(1,0,0)==3);
 assert(ac4_metal_census2p343split2622_class(0,1,1)==0);
 assert(ac4_metal_census2p343split2622_class(1,1,0)==1);
 assert(ac4_metal_census2p343split2622_class(1,0,1)==2);
 assert(ac4_metal_census2p343split2622_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum762623_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum762623_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum762623_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum762623_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum762624_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum762624_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum762624_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum762624_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum762625_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum762625_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum762625_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum762625_class(1,0,0)==3);
 assert(ac4_metal_census2p344split2626_class(0,1,1)==0);
 assert(ac4_metal_census2p344split2626_class(1,1,0)==1);
 assert(ac4_metal_census2p344split2626_class(1,0,1)==2);
 assert(ac4_metal_census2p344split2626_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum762627_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum762627_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum762627_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum762627_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum772628_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum772628_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum772628_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum772628_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum772629_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum772629_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum772629_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum772629_class(1,0,0)==3);
 assert(ac4_metal_census2p345split2630_class(0,1,1)==0);
 assert(ac4_metal_census2p345split2630_class(1,1,0)==1);
 assert(ac4_metal_census2p345split2630_class(1,0,1)==2);
 assert(ac4_metal_census2p345split2630_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum772631_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum772631_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum772631_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum772631_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum772632_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum772632_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum772632_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum772632_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum772633_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum772633_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum772633_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum772633_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum772634_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum772634_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum772634_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum772634_class(1,0,0)==3);
 assert(ac4_metal_census2p346split2635_class(0,1,1)==0);
 assert(ac4_metal_census2p346split2635_class(1,1,0)==1);
 assert(ac4_metal_census2p346split2635_class(1,0,1)==2);
 assert(ac4_metal_census2p346split2635_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum772636_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum772636_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum772636_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum772636_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum772637_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum772637_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum772637_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum772637_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum772638_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum772638_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum772638_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum772638_class(1,0,0)==3);
 assert(ac4_metal_census2p347split2639_class(0,1,1)==0);
 assert(ac4_metal_census2p347split2639_class(1,1,0)==1);
 assert(ac4_metal_census2p347split2639_class(1,0,1)==2);
 assert(ac4_metal_census2p347split2639_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum772640_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum772640_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum772640_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum772640_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum782641_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum782641_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum782641_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum782641_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum782642_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum782642_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum782642_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum782642_class(1,0,0)==3);
 assert(ac4_metal_census2p348split2643_class(0,1,1)==0);
 assert(ac4_metal_census2p348split2643_class(1,1,0)==1);
 assert(ac4_metal_census2p348split2643_class(1,0,1)==2);
 assert(ac4_metal_census2p348split2643_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum782644_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum782644_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum782644_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum782644_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum782645_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum782645_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum782645_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum782645_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum782646_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum782646_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum782646_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum782646_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum782647_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum782647_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum782647_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum782647_class(1,0,0)==3);
 assert(ac4_metal_census2p349split2648_class(0,1,1)==0);
 assert(ac4_metal_census2p349split2648_class(1,1,0)==1);
 assert(ac4_metal_census2p349split2648_class(1,0,1)==2);
 assert(ac4_metal_census2p349split2648_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum782649_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum782649_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum782649_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum782649_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum782650_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum782650_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum782650_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum782650_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum782651_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum782651_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum782651_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum782651_class(1,0,0)==3);
 assert(ac4_metal_census2p350split2652_class(0,1,1)==0);
 assert(ac4_metal_census2p350split2652_class(1,1,0)==1);
 assert(ac4_metal_census2p350split2652_class(1,0,1)==2);
 assert(ac4_metal_census2p350split2652_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum782653_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum782653_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum782653_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum782653_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum792654_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum792654_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum792654_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum792654_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum792655_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum792655_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum792655_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum792655_class(1,0,0)==3);
 assert(ac4_metal_census2p351split2656_class(0,1,1)==0);
 assert(ac4_metal_census2p351split2656_class(1,1,0)==1);
 assert(ac4_metal_census2p351split2656_class(1,0,1)==2);
 assert(ac4_metal_census2p351split2656_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum792657_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum792657_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum792657_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum792657_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum792658_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum792658_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum792658_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum792658_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum792659_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum792659_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum792659_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum792659_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum792660_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum792660_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum792660_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum792660_class(1,0,0)==3);
 assert(ac4_metal_census2p352split2661_class(0,1,1)==0);
 assert(ac4_metal_census2p352split2661_class(1,1,0)==1);
 assert(ac4_metal_census2p352split2661_class(1,0,1)==2);
 assert(ac4_metal_census2p352split2661_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum792662_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum792662_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum792662_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum792662_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum792663_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum792663_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum792663_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum792663_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum792664_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum792664_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum792664_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum792664_class(1,0,0)==3);
 assert(ac4_metal_census2p353split2665_class(0,1,1)==0);
 assert(ac4_metal_census2p353split2665_class(1,1,0)==1);
 assert(ac4_metal_census2p353split2665_class(1,0,1)==2);
 assert(ac4_metal_census2p353split2665_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum792666_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum792666_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum792666_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum792666_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum802667_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum802667_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum802667_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum802667_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum802668_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum802668_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum802668_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum802668_class(1,0,0)==3);
 assert(ac4_metal_census2p354split2669_class(0,1,1)==0);
 assert(ac4_metal_census2p354split2669_class(1,1,0)==1);
 assert(ac4_metal_census2p354split2669_class(1,0,1)==2);
 assert(ac4_metal_census2p354split2669_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum802670_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum802670_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum802670_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum802670_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum802671_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum802671_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum802671_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum802671_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum802672_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum802672_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum802672_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum802672_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum802673_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum802673_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum802673_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum802673_class(1,0,0)==3);
 assert(ac4_metal_census2p355split2674_class(0,1,1)==0);
 assert(ac4_metal_census2p355split2674_class(1,1,0)==1);
 assert(ac4_metal_census2p355split2674_class(1,0,1)==2);
 assert(ac4_metal_census2p355split2674_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum802675_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum802675_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum802675_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum802675_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum802676_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum802676_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum802676_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum802676_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum802677_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum802677_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum802677_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum802677_class(1,0,0)==3);
 assert(ac4_metal_census2p356split2678_class(0,1,1)==0);
 assert(ac4_metal_census2p356split2678_class(1,1,0)==1);
 assert(ac4_metal_census2p356split2678_class(1,0,1)==2);
 assert(ac4_metal_census2p356split2678_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum802679_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum802679_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum802679_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum802679_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum812680_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum812680_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum812680_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum812680_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum812681_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum812681_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum812681_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum812681_class(1,0,0)==3);
 assert(ac4_metal_census2p357split2682_class(0,1,1)==0);
 assert(ac4_metal_census2p357split2682_class(1,1,0)==1);
 assert(ac4_metal_census2p357split2682_class(1,0,1)==2);
 assert(ac4_metal_census2p357split2682_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum812683_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum812683_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum812683_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum812683_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum812684_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum812684_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum812684_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum812684_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum812685_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum812685_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum812685_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum812685_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum812686_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum812686_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum812686_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum812686_class(1,0,0)==3);
 assert(ac4_metal_census2p358split2687_class(0,1,1)==0);
 assert(ac4_metal_census2p358split2687_class(1,1,0)==1);
 assert(ac4_metal_census2p358split2687_class(1,0,1)==2);
 assert(ac4_metal_census2p358split2687_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum812688_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum812688_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum812688_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum812688_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum812689_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum812689_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum812689_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum812689_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum812690_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum812690_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum812690_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum812690_class(1,0,0)==3);
 assert(ac4_metal_census2p359split2691_class(0,1,1)==0);
 assert(ac4_metal_census2p359split2691_class(1,1,0)==1);
 assert(ac4_metal_census2p359split2691_class(1,0,1)==2);
 assert(ac4_metal_census2p359split2691_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum812692_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum812692_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum812692_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum812692_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum822693_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum822693_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum822693_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum822693_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum822694_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum822694_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum822694_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum822694_class(1,0,0)==3);
 assert(ac4_metal_census2p360split2695_class(0,1,1)==0);
 assert(ac4_metal_census2p360split2695_class(1,1,0)==1);
 assert(ac4_metal_census2p360split2695_class(1,0,1)==2);
 assert(ac4_metal_census2p360split2695_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum822696_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum822696_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum822696_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum822696_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum822697_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum822697_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum822697_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum822697_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum822698_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum822698_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum822698_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum822698_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum822699_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum822699_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum822699_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum822699_class(1,0,0)==3);
 assert(ac4_metal_census2p361split2700_class(0,1,1)==0);
 assert(ac4_metal_census2p361split2700_class(1,1,0)==1);
 assert(ac4_metal_census2p361split2700_class(1,0,1)==2);
 assert(ac4_metal_census2p361split2700_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum822701_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum822701_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum822701_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum822701_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum822702_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum822702_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum822702_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum822702_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum822703_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum822703_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum822703_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum822703_class(1,0,0)==3);
 assert(ac4_metal_census2p362split2704_class(0,1,1)==0);
 assert(ac4_metal_census2p362split2704_class(1,1,0)==1);
 assert(ac4_metal_census2p362split2704_class(1,0,1)==2);
 assert(ac4_metal_census2p362split2704_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum822705_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum822705_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum822705_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum822705_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum832706_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum832706_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum832706_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum832706_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum832707_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum832707_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum832707_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum832707_class(1,0,0)==3);
 assert(ac4_metal_census2p363split2708_class(0,1,1)==0);
 assert(ac4_metal_census2p363split2708_class(1,1,0)==1);
 assert(ac4_metal_census2p363split2708_class(1,0,1)==2);
 assert(ac4_metal_census2p363split2708_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum832709_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum832709_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum832709_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum832709_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum832710_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum832710_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum832710_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum832710_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum832711_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum832711_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum832711_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum832711_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum832712_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum832712_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum832712_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum832712_class(1,0,0)==3);
 assert(ac4_metal_census2p364split2713_class(0,1,1)==0);
 assert(ac4_metal_census2p364split2713_class(1,1,0)==1);
 assert(ac4_metal_census2p364split2713_class(1,0,1)==2);
 assert(ac4_metal_census2p364split2713_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum832714_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum832714_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum832714_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum832714_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum832715_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum832715_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum832715_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum832715_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum832716_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum832716_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum832716_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum832716_class(1,0,0)==3);
 assert(ac4_metal_census2p365split2717_class(0,1,1)==0);
 assert(ac4_metal_census2p365split2717_class(1,1,0)==1);
 assert(ac4_metal_census2p365split2717_class(1,0,1)==2);
 assert(ac4_metal_census2p365split2717_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum832718_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum832718_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum832718_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum832718_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum842719_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum842719_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum842719_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum842719_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum842720_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum842720_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum842720_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum842720_class(1,0,0)==3);
 assert(ac4_metal_census2p366split2721_class(0,1,1)==0);
 assert(ac4_metal_census2p366split2721_class(1,1,0)==1);
 assert(ac4_metal_census2p366split2721_class(1,0,1)==2);
 assert(ac4_metal_census2p366split2721_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum842722_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum842722_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum842722_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum842722_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum842723_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum842723_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum842723_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum842723_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum842724_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum842724_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum842724_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum842724_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum842725_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum842725_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum842725_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum842725_class(1,0,0)==3);
 assert(ac4_metal_census2p367split2726_class(0,1,1)==0);
 assert(ac4_metal_census2p367split2726_class(1,1,0)==1);
 assert(ac4_metal_census2p367split2726_class(1,0,1)==2);
 assert(ac4_metal_census2p367split2726_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum842727_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum842727_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum842727_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum842727_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum842728_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum842728_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum842728_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum842728_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum842729_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum842729_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum842729_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum842729_class(1,0,0)==3);
 assert(ac4_metal_census2p368split2730_class(0,1,1)==0);
 assert(ac4_metal_census2p368split2730_class(1,1,0)==1);
 assert(ac4_metal_census2p368split2730_class(1,0,1)==2);
 assert(ac4_metal_census2p368split2730_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum842731_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum842731_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum842731_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum842731_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum852732_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum852732_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum852732_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum852732_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum852733_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum852733_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum852733_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum852733_class(1,0,0)==3);
 assert(ac4_metal_census2p369split2734_class(0,1,1)==0);
 assert(ac4_metal_census2p369split2734_class(1,1,0)==1);
 assert(ac4_metal_census2p369split2734_class(1,0,1)==2);
 assert(ac4_metal_census2p369split2734_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum852735_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum852735_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum852735_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum852735_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum852736_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum852736_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum852736_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum852736_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum852737_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum852737_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum852737_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum852737_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum852738_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum852738_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum852738_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum852738_class(1,0,0)==3);
 assert(ac4_metal_census2p370split2739_class(0,1,1)==0);
 assert(ac4_metal_census2p370split2739_class(1,1,0)==1);
 assert(ac4_metal_census2p370split2739_class(1,0,1)==2);
 assert(ac4_metal_census2p370split2739_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum852740_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum852740_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum852740_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum852740_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum852741_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum852741_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum852741_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum852741_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum852742_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum852742_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum852742_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum852742_class(1,0,0)==3);
 assert(ac4_metal_census2p371split2743_class(0,1,1)==0);
 assert(ac4_metal_census2p371split2743_class(1,1,0)==1);
 assert(ac4_metal_census2p371split2743_class(1,0,1)==2);
 assert(ac4_metal_census2p371split2743_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum852744_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum852744_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum852744_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum852744_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum862745_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum862745_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum862745_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum862745_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum862746_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum862746_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum862746_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum862746_class(1,0,0)==3);
 assert(ac4_metal_census2p372split2747_class(0,1,1)==0);
 assert(ac4_metal_census2p372split2747_class(1,1,0)==1);
 assert(ac4_metal_census2p372split2747_class(1,0,1)==2);
 assert(ac4_metal_census2p372split2747_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum862748_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum862748_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum862748_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum862748_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum862749_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum862749_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum862749_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum862749_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum862750_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum862750_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum862750_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum862750_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum862751_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum862751_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum862751_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum862751_class(1,0,0)==3);
 assert(ac4_metal_census2p373split2752_class(0,1,1)==0);
 assert(ac4_metal_census2p373split2752_class(1,1,0)==1);
 assert(ac4_metal_census2p373split2752_class(1,0,1)==2);
 assert(ac4_metal_census2p373split2752_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum862753_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum862753_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum862753_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum862753_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum862754_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum862754_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum862754_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum862754_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum862755_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum862755_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum862755_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum862755_class(1,0,0)==3);
 assert(ac4_metal_census2p374split2756_class(0,1,1)==0);
 assert(ac4_metal_census2p374split2756_class(1,1,0)==1);
 assert(ac4_metal_census2p374split2756_class(1,0,1)==2);
 assert(ac4_metal_census2p374split2756_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum862757_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum862757_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum862757_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum862757_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum872758_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum872758_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum872758_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum872758_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum872759_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum872759_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum872759_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum872759_class(1,0,0)==3);
 assert(ac4_metal_census2p375split2760_class(0,1,1)==0);
 assert(ac4_metal_census2p375split2760_class(1,1,0)==1);
 assert(ac4_metal_census2p375split2760_class(1,0,1)==2);
 assert(ac4_metal_census2p375split2760_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum872761_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum872761_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum872761_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum872761_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum872762_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum872762_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum872762_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum872762_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum872763_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum872763_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum872763_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum872763_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum872764_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum872764_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum872764_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum872764_class(1,0,0)==3);
 assert(ac4_metal_census2p376split2765_class(0,1,1)==0);
 assert(ac4_metal_census2p376split2765_class(1,1,0)==1);
 assert(ac4_metal_census2p376split2765_class(1,0,1)==2);
 assert(ac4_metal_census2p376split2765_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum872766_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum872766_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum872766_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum872766_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum872767_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum872767_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum872767_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum872767_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum872768_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum872768_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum872768_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum872768_class(1,0,0)==3);
 assert(ac4_metal_census2p377split2769_class(0,1,1)==0);
 assert(ac4_metal_census2p377split2769_class(1,1,0)==1);
 assert(ac4_metal_census2p377split2769_class(1,0,1)==2);
 assert(ac4_metal_census2p377split2769_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum872770_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum872770_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum872770_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum872770_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum882771_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum882771_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum882771_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum882771_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum882772_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum882772_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum882772_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum882772_class(1,0,0)==3);
 assert(ac4_metal_census2p378split2773_class(0,1,1)==0);
 assert(ac4_metal_census2p378split2773_class(1,1,0)==1);
 assert(ac4_metal_census2p378split2773_class(1,0,1)==2);
 assert(ac4_metal_census2p378split2773_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum882774_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum882774_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum882774_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum882774_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum882775_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum882775_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum882775_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum882775_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum882776_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum882776_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum882776_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum882776_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum882777_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum882777_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum882777_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum882777_class(1,0,0)==3);
 assert(ac4_metal_census2p379split2778_class(0,1,1)==0);
 assert(ac4_metal_census2p379split2778_class(1,1,0)==1);
 assert(ac4_metal_census2p379split2778_class(1,0,1)==2);
 assert(ac4_metal_census2p379split2778_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum882779_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum882779_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum882779_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum882779_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum882780_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum882780_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum882780_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum882780_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum882781_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum882781_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum882781_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum882781_class(1,0,0)==3);
 assert(ac4_metal_census2p380split2782_class(0,1,1)==0);
 assert(ac4_metal_census2p380split2782_class(1,1,0)==1);
 assert(ac4_metal_census2p380split2782_class(1,0,1)==2);
 assert(ac4_metal_census2p380split2782_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum882783_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum882783_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum882783_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum882783_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum892784_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum892784_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum892784_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum892784_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum892785_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum892785_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum892785_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum892785_class(1,0,0)==3);
 assert(ac4_metal_census2p381split2786_class(0,1,1)==0);
 assert(ac4_metal_census2p381split2786_class(1,1,0)==1);
 assert(ac4_metal_census2p381split2786_class(1,0,1)==2);
 assert(ac4_metal_census2p381split2786_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum892787_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum892787_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum892787_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum892787_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum892788_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum892788_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum892788_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum892788_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum892789_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum892789_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum892789_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum892789_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum892790_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum892790_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum892790_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum892790_class(1,0,0)==3);
 assert(ac4_metal_census2p382split2791_class(0,1,1)==0);
 assert(ac4_metal_census2p382split2791_class(1,1,0)==1);
 assert(ac4_metal_census2p382split2791_class(1,0,1)==2);
 assert(ac4_metal_census2p382split2791_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum892792_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum892792_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum892792_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum892792_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum892793_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum892793_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum892793_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum892793_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum892794_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum892794_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum892794_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum892794_class(1,0,0)==3);
 assert(ac4_metal_census2p383split2795_class(0,1,1)==0);
 assert(ac4_metal_census2p383split2795_class(1,1,0)==1);
 assert(ac4_metal_census2p383split2795_class(1,0,1)==2);
 assert(ac4_metal_census2p383split2795_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum892796_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum892796_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum892796_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum892796_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum902797_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum902797_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum902797_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum902797_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum902798_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum902798_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum902798_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum902798_class(1,0,0)==3);
 assert(ac4_metal_census2p384split2799_class(0,1,1)==0);
 assert(ac4_metal_census2p384split2799_class(1,1,0)==1);
 assert(ac4_metal_census2p384split2799_class(1,0,1)==2);
 assert(ac4_metal_census2p384split2799_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum902800_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum902800_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum902800_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum902800_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum902801_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum902801_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum902801_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum902801_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum902802_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum902802_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum902802_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum902802_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum902803_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum902803_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum902803_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum902803_class(1,0,0)==3);
 assert(ac4_metal_census2p385split2804_class(0,1,1)==0);
 assert(ac4_metal_census2p385split2804_class(1,1,0)==1);
 assert(ac4_metal_census2p385split2804_class(1,0,1)==2);
 assert(ac4_metal_census2p385split2804_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum902805_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum902805_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum902805_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum902805_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum902806_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum902806_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum902806_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum902806_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum902807_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum902807_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum902807_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum902807_class(1,0,0)==3);
 assert(ac4_metal_census2p386split2808_class(0,1,1)==0);
 assert(ac4_metal_census2p386split2808_class(1,1,0)==1);
 assert(ac4_metal_census2p386split2808_class(1,0,1)==2);
 assert(ac4_metal_census2p386split2808_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum902809_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum902809_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum902809_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum902809_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum912810_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum912810_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum912810_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum912810_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum912811_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum912811_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum912811_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum912811_class(1,0,0)==3);
 assert(ac4_metal_census2p387split2812_class(0,1,1)==0);
 assert(ac4_metal_census2p387split2812_class(1,1,0)==1);
 assert(ac4_metal_census2p387split2812_class(1,0,1)==2);
 assert(ac4_metal_census2p387split2812_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum912813_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum912813_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum912813_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum912813_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum912814_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum912814_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum912814_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum912814_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum912815_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum912815_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum912815_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum912815_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum912816_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum912816_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum912816_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum912816_class(1,0,0)==3);
 assert(ac4_metal_census2p388split2817_class(0,1,1)==0);
 assert(ac4_metal_census2p388split2817_class(1,1,0)==1);
 assert(ac4_metal_census2p388split2817_class(1,0,1)==2);
 assert(ac4_metal_census2p388split2817_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum912818_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum912818_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum912818_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum912818_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum912819_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum912819_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum912819_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum912819_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum912820_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum912820_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum912820_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum912820_class(1,0,0)==3);
 assert(ac4_metal_census2p389split2821_class(0,1,1)==0);
 assert(ac4_metal_census2p389split2821_class(1,1,0)==1);
 assert(ac4_metal_census2p389split2821_class(1,0,1)==2);
 assert(ac4_metal_census2p389split2821_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum912822_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum912822_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum912822_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum912822_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum922823_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum922823_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum922823_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum922823_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum922824_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum922824_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum922824_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum922824_class(1,0,0)==3);
 assert(ac4_metal_census2p390split2825_class(0,1,1)==0);
 assert(ac4_metal_census2p390split2825_class(1,1,0)==1);
 assert(ac4_metal_census2p390split2825_class(1,0,1)==2);
 assert(ac4_metal_census2p390split2825_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum922826_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum922826_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum922826_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum922826_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum922827_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum922827_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum922827_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum922827_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum922828_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum922828_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum922828_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum922828_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum922829_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum922829_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum922829_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum922829_class(1,0,0)==3);
 assert(ac4_metal_census2p391split2830_class(0,1,1)==0);
 assert(ac4_metal_census2p391split2830_class(1,1,0)==1);
 assert(ac4_metal_census2p391split2830_class(1,0,1)==2);
 assert(ac4_metal_census2p391split2830_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum922831_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum922831_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum922831_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum922831_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum922832_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum922832_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum922832_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum922832_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum922833_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum922833_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum922833_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum922833_class(1,0,0)==3);
 assert(ac4_metal_census2p392split2834_class(0,1,1)==0);
 assert(ac4_metal_census2p392split2834_class(1,1,0)==1);
 assert(ac4_metal_census2p392split2834_class(1,0,1)==2);
 assert(ac4_metal_census2p392split2834_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum922835_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum922835_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum922835_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum922835_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum932836_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum932836_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum932836_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum932836_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum932837_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum932837_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum932837_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum932837_class(1,0,0)==3);
 assert(ac4_metal_census2p393split2838_class(0,1,1)==0);
 assert(ac4_metal_census2p393split2838_class(1,1,0)==1);
 assert(ac4_metal_census2p393split2838_class(1,0,1)==2);
 assert(ac4_metal_census2p393split2838_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum932839_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum932839_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum932839_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum932839_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum932840_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum932840_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum932840_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum932840_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum932841_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum932841_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum932841_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum932841_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum932842_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum932842_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum932842_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum932842_class(1,0,0)==3);
 assert(ac4_metal_census2p394split2843_class(0,1,1)==0);
 assert(ac4_metal_census2p394split2843_class(1,1,0)==1);
 assert(ac4_metal_census2p394split2843_class(1,0,1)==2);
 assert(ac4_metal_census2p394split2843_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum932844_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum932844_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum932844_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum932844_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum932845_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum932845_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum932845_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum932845_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum932846_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum932846_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum932846_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum932846_class(1,0,0)==3);
 assert(ac4_metal_census2p395split2847_class(0,1,1)==0);
 assert(ac4_metal_census2p395split2847_class(1,1,0)==1);
 assert(ac4_metal_census2p395split2847_class(1,0,1)==2);
 assert(ac4_metal_census2p395split2847_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum932848_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum932848_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum932848_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum932848_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum942849_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum942849_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum942849_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum942849_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum942850_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum942850_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum942850_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum942850_class(1,0,0)==3);
 assert(ac4_metal_census2p396split2851_class(0,1,1)==0);
 assert(ac4_metal_census2p396split2851_class(1,1,0)==1);
 assert(ac4_metal_census2p396split2851_class(1,0,1)==2);
 assert(ac4_metal_census2p396split2851_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum942852_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum942852_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum942852_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum942852_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum942853_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum942853_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum942853_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum942853_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum942854_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum942854_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum942854_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum942854_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum942855_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum942855_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum942855_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum942855_class(1,0,0)==3);
 assert(ac4_metal_census2p397split2856_class(0,1,1)==0);
 assert(ac4_metal_census2p397split2856_class(1,1,0)==1);
 assert(ac4_metal_census2p397split2856_class(1,0,1)==2);
 assert(ac4_metal_census2p397split2856_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum942857_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum942857_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum942857_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum942857_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum942858_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum942858_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum942858_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum942858_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum942859_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum942859_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum942859_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum942859_class(1,0,0)==3);
 assert(ac4_metal_census2p398split2860_class(0,1,1)==0);
 assert(ac4_metal_census2p398split2860_class(1,1,0)==1);
 assert(ac4_metal_census2p398split2860_class(1,0,1)==2);
 assert(ac4_metal_census2p398split2860_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum942861_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum942861_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum942861_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum942861_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum952862_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum952862_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum952862_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum952862_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum952863_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum952863_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum952863_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum952863_class(1,0,0)==3);
 assert(ac4_metal_census2p399split2864_class(0,1,1)==0);
 assert(ac4_metal_census2p399split2864_class(1,1,0)==1);
 assert(ac4_metal_census2p399split2864_class(1,0,1)==2);
 assert(ac4_metal_census2p399split2864_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum952865_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum952865_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum952865_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum952865_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum952866_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum952866_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum952866_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum952866_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum952867_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum952867_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum952867_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum952867_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum952868_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum952868_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum952868_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum952868_class(1,0,0)==3);
 assert(ac4_metal_census2p400split2869_class(0,1,1)==0);
 assert(ac4_metal_census2p400split2869_class(1,1,0)==1);
 assert(ac4_metal_census2p400split2869_class(1,0,1)==2);
 assert(ac4_metal_census2p400split2869_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum952870_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum952870_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum952870_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum952870_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum952871_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum952871_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum952871_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum952871_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum952872_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum952872_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum952872_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum952872_class(1,0,0)==3);
 assert(ac4_metal_census2p401split2873_class(0,1,1)==0);
 assert(ac4_metal_census2p401split2873_class(1,1,0)==1);
 assert(ac4_metal_census2p401split2873_class(1,0,1)==2);
 assert(ac4_metal_census2p401split2873_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum952874_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum952874_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum952874_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum952874_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum962875_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum962875_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum962875_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum962875_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum962876_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum962876_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum962876_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum962876_class(1,0,0)==3);
 assert(ac4_metal_census2p402split2877_class(0,1,1)==0);
 assert(ac4_metal_census2p402split2877_class(1,1,0)==1);
 assert(ac4_metal_census2p402split2877_class(1,0,1)==2);
 assert(ac4_metal_census2p402split2877_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum962878_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum962878_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum962878_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum962878_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum962879_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum962879_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum962879_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum962879_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum962880_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum962880_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum962880_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum962880_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum962881_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum962881_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum962881_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum962881_class(1,0,0)==3);
 assert(ac4_metal_census2p403split2882_class(0,1,1)==0);
 assert(ac4_metal_census2p403split2882_class(1,1,0)==1);
 assert(ac4_metal_census2p403split2882_class(1,0,1)==2);
 assert(ac4_metal_census2p403split2882_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum962883_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum962883_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum962883_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum962883_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum962884_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum962884_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum962884_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum962884_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum962885_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum962885_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum962885_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum962885_class(1,0,0)==3);
 assert(ac4_metal_census2p404split2886_class(0,1,1)==0);
 assert(ac4_metal_census2p404split2886_class(1,1,0)==1);
 assert(ac4_metal_census2p404split2886_class(1,0,1)==2);
 assert(ac4_metal_census2p404split2886_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum962887_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum962887_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum962887_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum962887_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum972888_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum972888_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum972888_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum972888_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum972889_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum972889_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum972889_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum972889_class(1,0,0)==3);
 assert(ac4_metal_census2p405split2890_class(0,1,1)==0);
 assert(ac4_metal_census2p405split2890_class(1,1,0)==1);
 assert(ac4_metal_census2p405split2890_class(1,0,1)==2);
 assert(ac4_metal_census2p405split2890_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum972891_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum972891_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum972891_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum972891_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum972892_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum972892_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum972892_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum972892_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum972893_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum972893_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum972893_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum972893_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum972894_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum972894_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum972894_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum972894_class(1,0,0)==3);
 assert(ac4_metal_census2p406split2895_class(0,1,1)==0);
 assert(ac4_metal_census2p406split2895_class(1,1,0)==1);
 assert(ac4_metal_census2p406split2895_class(1,0,1)==2);
 assert(ac4_metal_census2p406split2895_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum972896_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum972896_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum972896_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum972896_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum972897_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum972897_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum972897_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum972897_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum972898_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum972898_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum972898_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum972898_class(1,0,0)==3);
 assert(ac4_metal_census2p407split2899_class(0,1,1)==0);
 assert(ac4_metal_census2p407split2899_class(1,1,0)==1);
 assert(ac4_metal_census2p407split2899_class(1,0,1)==2);
 assert(ac4_metal_census2p407split2899_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum972900_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum972900_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum972900_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum972900_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum982901_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum982901_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum982901_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum982901_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum982902_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum982902_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum982902_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum982902_class(1,0,0)==3);
 assert(ac4_metal_census2p408split2903_class(0,1,1)==0);
 assert(ac4_metal_census2p408split2903_class(1,1,0)==1);
 assert(ac4_metal_census2p408split2903_class(1,0,1)==2);
 assert(ac4_metal_census2p408split2903_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum982904_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum982904_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum982904_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum982904_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum982905_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum982905_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum982905_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum982905_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum982906_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum982906_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum982906_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum982906_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum982907_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum982907_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum982907_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum982907_class(1,0,0)==3);
 assert(ac4_metal_census2p409split2908_class(0,1,1)==0);
 assert(ac4_metal_census2p409split2908_class(1,1,0)==1);
 assert(ac4_metal_census2p409split2908_class(1,0,1)==2);
 assert(ac4_metal_census2p409split2908_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum982909_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum982909_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum982909_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum982909_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum982910_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum982910_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum982910_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum982910_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum982911_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum982911_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum982911_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum982911_class(1,0,0)==3);
 assert(ac4_metal_census2p410split2912_class(0,1,1)==0);
 assert(ac4_metal_census2p410split2912_class(1,1,0)==1);
 assert(ac4_metal_census2p410split2912_class(1,0,1)==2);
 assert(ac4_metal_census2p410split2912_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum982913_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum982913_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum982913_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum982913_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum992914_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum992914_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum992914_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum992914_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum992915_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum992915_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum992915_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum992915_class(1,0,0)==3);
 assert(ac4_metal_census2p411split2916_class(0,1,1)==0);
 assert(ac4_metal_census2p411split2916_class(1,1,0)==1);
 assert(ac4_metal_census2p411split2916_class(1,0,1)==2);
 assert(ac4_metal_census2p411split2916_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum992917_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum992917_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum992917_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum992917_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum992918_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum992918_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum992918_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum992918_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum992919_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum992919_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum992919_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum992919_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum992920_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum992920_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum992920_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum992920_class(1,0,0)==3);
 assert(ac4_metal_census2p412split2921_class(0,1,1)==0);
 assert(ac4_metal_census2p412split2921_class(1,1,0)==1);
 assert(ac4_metal_census2p412split2921_class(1,0,1)==2);
 assert(ac4_metal_census2p412split2921_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum992922_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum992922_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum992922_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum992922_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum992923_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum992923_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum992923_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum992923_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum992924_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum992924_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum992924_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum992924_class(1,0,0)==3);
 assert(ac4_metal_census2p413split2925_class(0,1,1)==0);
 assert(ac4_metal_census2p413split2925_class(1,1,0)==1);
 assert(ac4_metal_census2p413split2925_class(1,0,1)==2);
 assert(ac4_metal_census2p413split2925_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum992926_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum992926_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum992926_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum992926_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1002927_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1002927_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1002927_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1002927_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1002928_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1002928_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1002928_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1002928_class(1,0,0)==3);
 assert(ac4_metal_census2p414split2929_class(0,1,1)==0);
 assert(ac4_metal_census2p414split2929_class(1,1,0)==1);
 assert(ac4_metal_census2p414split2929_class(1,0,1)==2);
 assert(ac4_metal_census2p414split2929_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1002930_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1002930_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1002930_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1002930_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1002931_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1002931_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1002931_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1002931_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1002932_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1002932_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1002932_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1002932_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1002933_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1002933_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1002933_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1002933_class(1,0,0)==3);
 assert(ac4_metal_census2p415split2934_class(0,1,1)==0);
 assert(ac4_metal_census2p415split2934_class(1,1,0)==1);
 assert(ac4_metal_census2p415split2934_class(1,0,1)==2);
 assert(ac4_metal_census2p415split2934_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1002935_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1002935_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1002935_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1002935_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1002936_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1002936_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1002936_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1002936_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1002937_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1002937_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1002937_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1002937_class(1,0,0)==3);
 assert(ac4_metal_census2p416split2938_class(0,1,1)==0);
 assert(ac4_metal_census2p416split2938_class(1,1,0)==1);
 assert(ac4_metal_census2p416split2938_class(1,0,1)==2);
 assert(ac4_metal_census2p416split2938_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1002939_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1002939_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1002939_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1002939_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1012940_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1012940_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1012940_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1012940_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1012941_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1012941_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1012941_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1012941_class(1,0,0)==3);
 assert(ac4_metal_census2p417split2942_class(0,1,1)==0);
 assert(ac4_metal_census2p417split2942_class(1,1,0)==1);
 assert(ac4_metal_census2p417split2942_class(1,0,1)==2);
 assert(ac4_metal_census2p417split2942_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1012943_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1012943_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1012943_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1012943_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1012944_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1012944_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1012944_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1012944_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1012945_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1012945_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1012945_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1012945_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1012946_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1012946_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1012946_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1012946_class(1,0,0)==3);
 assert(ac4_metal_census2p418split2947_class(0,1,1)==0);
 assert(ac4_metal_census2p418split2947_class(1,1,0)==1);
 assert(ac4_metal_census2p418split2947_class(1,0,1)==2);
 assert(ac4_metal_census2p418split2947_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1012948_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1012948_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1012948_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1012948_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1012949_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1012949_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1012949_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1012949_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1012950_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1012950_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1012950_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1012950_class(1,0,0)==3);
 assert(ac4_metal_census2p419split2951_class(0,1,1)==0);
 assert(ac4_metal_census2p419split2951_class(1,1,0)==1);
 assert(ac4_metal_census2p419split2951_class(1,0,1)==2);
 assert(ac4_metal_census2p419split2951_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1012952_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1012952_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1012952_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1012952_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1022953_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1022953_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1022953_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1022953_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1022954_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1022954_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1022954_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1022954_class(1,0,0)==3);
 assert(ac4_metal_census2p420split2955_class(0,1,1)==0);
 assert(ac4_metal_census2p420split2955_class(1,1,0)==1);
 assert(ac4_metal_census2p420split2955_class(1,0,1)==2);
 assert(ac4_metal_census2p420split2955_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1022956_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1022956_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1022956_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1022956_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1022957_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1022957_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1022957_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1022957_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1022958_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1022958_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1022958_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1022958_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1022959_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1022959_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1022959_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1022959_class(1,0,0)==3);
 assert(ac4_metal_census2p421split2960_class(0,1,1)==0);
 assert(ac4_metal_census2p421split2960_class(1,1,0)==1);
 assert(ac4_metal_census2p421split2960_class(1,0,1)==2);
 assert(ac4_metal_census2p421split2960_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1022961_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1022961_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1022961_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1022961_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1022962_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1022962_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1022962_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1022962_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1022963_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1022963_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1022963_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1022963_class(1,0,0)==3);
 assert(ac4_metal_census2p422split2964_class(0,1,1)==0);
 assert(ac4_metal_census2p422split2964_class(1,1,0)==1);
 assert(ac4_metal_census2p422split2964_class(1,0,1)==2);
 assert(ac4_metal_census2p422split2964_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1022965_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1022965_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1022965_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1022965_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1032966_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1032966_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1032966_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1032966_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1032967_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1032967_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1032967_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1032967_class(1,0,0)==3);
 assert(ac4_metal_census2p423split2968_class(0,1,1)==0);
 assert(ac4_metal_census2p423split2968_class(1,1,0)==1);
 assert(ac4_metal_census2p423split2968_class(1,0,1)==2);
 assert(ac4_metal_census2p423split2968_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1032969_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1032969_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1032969_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1032969_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1032970_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1032970_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1032970_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1032970_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1032971_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1032971_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1032971_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1032971_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1032972_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1032972_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1032972_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1032972_class(1,0,0)==3);
 assert(ac4_metal_census2p424split2973_class(0,1,1)==0);
 assert(ac4_metal_census2p424split2973_class(1,1,0)==1);
 assert(ac4_metal_census2p424split2973_class(1,0,1)==2);
 assert(ac4_metal_census2p424split2973_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1032974_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1032974_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1032974_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1032974_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1032975_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1032975_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1032975_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1032975_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1032976_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1032976_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1032976_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1032976_class(1,0,0)==3);
 assert(ac4_metal_census2p425split2977_class(0,1,1)==0);
 assert(ac4_metal_census2p425split2977_class(1,1,0)==1);
 assert(ac4_metal_census2p425split2977_class(1,0,1)==2);
 assert(ac4_metal_census2p425split2977_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1032978_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1032978_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1032978_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1032978_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1042979_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1042979_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1042979_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1042979_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1042980_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1042980_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1042980_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1042980_class(1,0,0)==3);
 assert(ac4_metal_census2p426split2981_class(0,1,1)==0);
 assert(ac4_metal_census2p426split2981_class(1,1,0)==1);
 assert(ac4_metal_census2p426split2981_class(1,0,1)==2);
 assert(ac4_metal_census2p426split2981_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1042982_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1042982_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1042982_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1042982_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1042983_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1042983_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1042983_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1042983_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1042984_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1042984_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1042984_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1042984_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1042985_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1042985_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1042985_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1042985_class(1,0,0)==3);
 assert(ac4_metal_census2p427split2986_class(0,1,1)==0);
 assert(ac4_metal_census2p427split2986_class(1,1,0)==1);
 assert(ac4_metal_census2p427split2986_class(1,0,1)==2);
 assert(ac4_metal_census2p427split2986_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1042987_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1042987_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1042987_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1042987_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1042988_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1042988_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1042988_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1042988_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1042989_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1042989_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1042989_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1042989_class(1,0,0)==3);
 assert(ac4_metal_census2p428split2990_class(0,1,1)==0);
 assert(ac4_metal_census2p428split2990_class(1,1,0)==1);
 assert(ac4_metal_census2p428split2990_class(1,0,1)==2);
 assert(ac4_metal_census2p428split2990_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1042991_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1042991_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1042991_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1042991_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1052992_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1052992_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1052992_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1052992_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1052993_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1052993_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1052993_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1052993_class(1,0,0)==3);
 assert(ac4_metal_census2p429split2994_class(0,1,1)==0);
 assert(ac4_metal_census2p429split2994_class(1,1,0)==1);
 assert(ac4_metal_census2p429split2994_class(1,0,1)==2);
 assert(ac4_metal_census2p429split2994_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1052995_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1052995_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1052995_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1052995_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1052996_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1052996_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1052996_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1052996_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1052997_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1052997_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1052997_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1052997_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1052998_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1052998_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1052998_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1052998_class(1,0,0)==3);
 assert(ac4_metal_census2p430split2999_class(0,1,1)==0);
 assert(ac4_metal_census2p430split2999_class(1,1,0)==1);
 assert(ac4_metal_census2p430split2999_class(1,0,1)==2);
 assert(ac4_metal_census2p430split2999_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1053000_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1053000_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1053000_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1053000_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1053001_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1053001_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1053001_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1053001_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1053002_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1053002_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1053002_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1053002_class(1,0,0)==3);
 assert(ac4_metal_census2p431split3003_class(0,1,1)==0);
 assert(ac4_metal_census2p431split3003_class(1,1,0)==1);
 assert(ac4_metal_census2p431split3003_class(1,0,1)==2);
 assert(ac4_metal_census2p431split3003_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1053004_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1053004_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1053004_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1053004_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1063005_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1063005_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1063005_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1063005_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1063006_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1063006_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1063006_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1063006_class(1,0,0)==3);
 assert(ac4_metal_census2p432split3007_class(0,1,1)==0);
 assert(ac4_metal_census2p432split3007_class(1,1,0)==1);
 assert(ac4_metal_census2p432split3007_class(1,0,1)==2);
 assert(ac4_metal_census2p432split3007_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1063008_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1063008_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1063008_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1063008_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1063009_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1063009_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1063009_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1063009_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1063010_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1063010_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1063010_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1063010_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1063011_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1063011_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1063011_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1063011_class(1,0,0)==3);
 assert(ac4_metal_census2p433split3012_class(0,1,1)==0);
 assert(ac4_metal_census2p433split3012_class(1,1,0)==1);
 assert(ac4_metal_census2p433split3012_class(1,0,1)==2);
 assert(ac4_metal_census2p433split3012_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1063013_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1063013_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1063013_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1063013_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1063014_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1063014_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1063014_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1063014_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1063015_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1063015_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1063015_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1063015_class(1,0,0)==3);
 assert(ac4_metal_census2p434split3016_class(0,1,1)==0);
 assert(ac4_metal_census2p434split3016_class(1,1,0)==1);
 assert(ac4_metal_census2p434split3016_class(1,0,1)==2);
 assert(ac4_metal_census2p434split3016_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1063017_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1063017_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1063017_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1063017_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1073018_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1073018_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1073018_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1073018_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1073019_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1073019_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1073019_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1073019_class(1,0,0)==3);
 assert(ac4_metal_census2p435split3020_class(0,1,1)==0);
 assert(ac4_metal_census2p435split3020_class(1,1,0)==1);
 assert(ac4_metal_census2p435split3020_class(1,0,1)==2);
 assert(ac4_metal_census2p435split3020_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1073021_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1073021_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1073021_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1073021_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1073022_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1073022_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1073022_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1073022_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1073023_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1073023_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1073023_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1073023_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1073024_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1073024_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1073024_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1073024_class(1,0,0)==3);
 assert(ac4_metal_census2p436split3025_class(0,1,1)==0);
 assert(ac4_metal_census2p436split3025_class(1,1,0)==1);
 assert(ac4_metal_census2p436split3025_class(1,0,1)==2);
 assert(ac4_metal_census2p436split3025_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1073026_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1073026_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1073026_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1073026_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1073027_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1073027_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1073027_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1073027_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1073028_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1073028_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1073028_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1073028_class(1,0,0)==3);
 assert(ac4_metal_census2p437split3029_class(0,1,1)==0);
 assert(ac4_metal_census2p437split3029_class(1,1,0)==1);
 assert(ac4_metal_census2p437split3029_class(1,0,1)==2);
 assert(ac4_metal_census2p437split3029_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1073030_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1073030_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1073030_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1073030_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1083031_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1083031_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1083031_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1083031_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1083032_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1083032_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1083032_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1083032_class(1,0,0)==3);
 assert(ac4_metal_census2p438split3033_class(0,1,1)==0);
 assert(ac4_metal_census2p438split3033_class(1,1,0)==1);
 assert(ac4_metal_census2p438split3033_class(1,0,1)==2);
 assert(ac4_metal_census2p438split3033_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1083034_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1083034_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1083034_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1083034_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1083035_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1083035_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1083035_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1083035_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1083036_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1083036_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1083036_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1083036_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1083037_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1083037_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1083037_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1083037_class(1,0,0)==3);
 assert(ac4_metal_census2p439split3038_class(0,1,1)==0);
 assert(ac4_metal_census2p439split3038_class(1,1,0)==1);
 assert(ac4_metal_census2p439split3038_class(1,0,1)==2);
 assert(ac4_metal_census2p439split3038_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1083039_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1083039_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1083039_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1083039_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1083040_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1083040_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1083040_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1083040_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1083041_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1083041_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1083041_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1083041_class(1,0,0)==3);
 assert(ac4_metal_census2p440split3042_class(0,1,1)==0);
 assert(ac4_metal_census2p440split3042_class(1,1,0)==1);
 assert(ac4_metal_census2p440split3042_class(1,0,1)==2);
 assert(ac4_metal_census2p440split3042_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1083043_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1083043_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1083043_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1083043_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1093044_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1093044_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1093044_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1093044_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1093045_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1093045_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1093045_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1093045_class(1,0,0)==3);
 assert(ac4_metal_census2p441split3046_class(0,1,1)==0);
 assert(ac4_metal_census2p441split3046_class(1,1,0)==1);
 assert(ac4_metal_census2p441split3046_class(1,0,1)==2);
 assert(ac4_metal_census2p441split3046_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1093047_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1093047_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1093047_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1093047_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1093048_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1093048_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1093048_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1093048_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1093049_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1093049_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1093049_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1093049_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1093050_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1093050_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1093050_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1093050_class(1,0,0)==3);
 assert(ac4_metal_census2p442split3051_class(0,1,1)==0);
 assert(ac4_metal_census2p442split3051_class(1,1,0)==1);
 assert(ac4_metal_census2p442split3051_class(1,0,1)==2);
 assert(ac4_metal_census2p442split3051_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1093052_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1093052_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1093052_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1093052_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1093053_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1093053_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1093053_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1093053_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1093054_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1093054_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1093054_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1093054_class(1,0,0)==3);
 assert(ac4_metal_census2p443split3055_class(0,1,1)==0);
 assert(ac4_metal_census2p443split3055_class(1,1,0)==1);
 assert(ac4_metal_census2p443split3055_class(1,0,1)==2);
 assert(ac4_metal_census2p443split3055_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1093056_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1093056_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1093056_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1093056_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1103057_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1103057_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1103057_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1103057_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1103058_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1103058_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1103058_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1103058_class(1,0,0)==3);
 assert(ac4_metal_census2p444split3059_class(0,1,1)==0);
 assert(ac4_metal_census2p444split3059_class(1,1,0)==1);
 assert(ac4_metal_census2p444split3059_class(1,0,1)==2);
 assert(ac4_metal_census2p444split3059_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1103060_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1103060_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1103060_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1103060_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1103061_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1103061_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1103061_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1103061_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1103062_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1103062_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1103062_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1103062_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1103063_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1103063_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1103063_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1103063_class(1,0,0)==3);
 assert(ac4_metal_census2p445split3064_class(0,1,1)==0);
 assert(ac4_metal_census2p445split3064_class(1,1,0)==1);
 assert(ac4_metal_census2p445split3064_class(1,0,1)==2);
 assert(ac4_metal_census2p445split3064_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1103065_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1103065_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1103065_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1103065_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1103066_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1103066_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1103066_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1103066_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1103067_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1103067_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1103067_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1103067_class(1,0,0)==3);
 assert(ac4_metal_census2p446split3068_class(0,1,1)==0);
 assert(ac4_metal_census2p446split3068_class(1,1,0)==1);
 assert(ac4_metal_census2p446split3068_class(1,0,1)==2);
 assert(ac4_metal_census2p446split3068_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1103069_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1103069_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1103069_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1103069_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1113070_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1113070_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1113070_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1113070_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1113071_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1113071_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1113071_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1113071_class(1,0,0)==3);
 assert(ac4_metal_census2p447split3072_class(0,1,1)==0);
 assert(ac4_metal_census2p447split3072_class(1,1,0)==1);
 assert(ac4_metal_census2p447split3072_class(1,0,1)==2);
 assert(ac4_metal_census2p447split3072_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1113073_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1113073_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1113073_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1113073_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1113074_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1113074_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1113074_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1113074_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1113075_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1113075_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1113075_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1113075_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1113076_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1113076_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1113076_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1113076_class(1,0,0)==3);
 assert(ac4_metal_census2p448split3077_class(0,1,1)==0);
 assert(ac4_metal_census2p448split3077_class(1,1,0)==1);
 assert(ac4_metal_census2p448split3077_class(1,0,1)==2);
 assert(ac4_metal_census2p448split3077_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1113078_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1113078_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1113078_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1113078_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1113079_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1113079_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1113079_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1113079_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1113080_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1113080_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1113080_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1113080_class(1,0,0)==3);
 assert(ac4_metal_census2p449split3081_class(0,1,1)==0);
 assert(ac4_metal_census2p449split3081_class(1,1,0)==1);
 assert(ac4_metal_census2p449split3081_class(1,0,1)==2);
 assert(ac4_metal_census2p449split3081_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1113082_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1113082_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1113082_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1113082_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1123083_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1123083_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1123083_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1123083_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1123084_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1123084_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1123084_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1123084_class(1,0,0)==3);
 assert(ac4_metal_census2p450split3085_class(0,1,1)==0);
 assert(ac4_metal_census2p450split3085_class(1,1,0)==1);
 assert(ac4_metal_census2p450split3085_class(1,0,1)==2);
 assert(ac4_metal_census2p450split3085_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1123086_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1123086_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1123086_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1123086_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1123087_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1123087_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1123087_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1123087_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1123088_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1123088_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1123088_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1123088_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1123089_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1123089_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1123089_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1123089_class(1,0,0)==3);
 assert(ac4_metal_census2p451split3090_class(0,1,1)==0);
 assert(ac4_metal_census2p451split3090_class(1,1,0)==1);
 assert(ac4_metal_census2p451split3090_class(1,0,1)==2);
 assert(ac4_metal_census2p451split3090_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1123091_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1123091_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1123091_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1123091_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1123092_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1123092_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1123092_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1123092_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1123093_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1123093_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1123093_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1123093_class(1,0,0)==3);
 assert(ac4_metal_census2p452split3094_class(0,1,1)==0);
 assert(ac4_metal_census2p452split3094_class(1,1,0)==1);
 assert(ac4_metal_census2p452split3094_class(1,0,1)==2);
 assert(ac4_metal_census2p452split3094_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1123095_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1123095_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1123095_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1123095_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1133096_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1133096_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1133096_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1133096_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1133097_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1133097_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1133097_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1133097_class(1,0,0)==3);
 assert(ac4_metal_census2p453split3098_class(0,1,1)==0);
 assert(ac4_metal_census2p453split3098_class(1,1,0)==1);
 assert(ac4_metal_census2p453split3098_class(1,0,1)==2);
 assert(ac4_metal_census2p453split3098_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1133099_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1133099_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1133099_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1133099_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1133100_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1133100_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1133100_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1133100_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1133101_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1133101_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1133101_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1133101_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1133102_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1133102_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1133102_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1133102_class(1,0,0)==3);
 assert(ac4_metal_census2p454split3103_class(0,1,1)==0);
 assert(ac4_metal_census2p454split3103_class(1,1,0)==1);
 assert(ac4_metal_census2p454split3103_class(1,0,1)==2);
 assert(ac4_metal_census2p454split3103_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1133104_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1133104_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1133104_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1133104_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1133105_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1133105_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1133105_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1133105_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1133106_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1133106_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1133106_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1133106_class(1,0,0)==3);
 assert(ac4_metal_census2p455split3107_class(0,1,1)==0);
 assert(ac4_metal_census2p455split3107_class(1,1,0)==1);
 assert(ac4_metal_census2p455split3107_class(1,0,1)==2);
 assert(ac4_metal_census2p455split3107_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1133108_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1133108_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1133108_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1133108_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1143109_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1143109_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1143109_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1143109_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1143110_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1143110_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1143110_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1143110_class(1,0,0)==3);
 assert(ac4_metal_census2p456split3111_class(0,1,1)==0);
 assert(ac4_metal_census2p456split3111_class(1,1,0)==1);
 assert(ac4_metal_census2p456split3111_class(1,0,1)==2);
 assert(ac4_metal_census2p456split3111_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1143112_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1143112_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1143112_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1143112_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1143113_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1143113_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1143113_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1143113_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1143114_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1143114_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1143114_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1143114_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1143115_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1143115_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1143115_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1143115_class(1,0,0)==3);
 assert(ac4_metal_census2p457split3116_class(0,1,1)==0);
 assert(ac4_metal_census2p457split3116_class(1,1,0)==1);
 assert(ac4_metal_census2p457split3116_class(1,0,1)==2);
 assert(ac4_metal_census2p457split3116_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1143117_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1143117_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1143117_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1143117_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1143118_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1143118_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1143118_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1143118_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1143119_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1143119_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1143119_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1143119_class(1,0,0)==3);
 assert(ac4_metal_census2p458split3120_class(0,1,1)==0);
 assert(ac4_metal_census2p458split3120_class(1,1,0)==1);
 assert(ac4_metal_census2p458split3120_class(1,0,1)==2);
 assert(ac4_metal_census2p458split3120_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1143121_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1143121_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1143121_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1143121_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1153122_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1153122_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1153122_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1153122_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1153123_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1153123_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1153123_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1153123_class(1,0,0)==3);
 assert(ac4_metal_census2p459split3124_class(0,1,1)==0);
 assert(ac4_metal_census2p459split3124_class(1,1,0)==1);
 assert(ac4_metal_census2p459split3124_class(1,0,1)==2);
 assert(ac4_metal_census2p459split3124_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1153125_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1153125_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1153125_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1153125_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1153126_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1153126_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1153126_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1153126_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1153127_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1153127_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1153127_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1153127_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1153128_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1153128_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1153128_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1153128_class(1,0,0)==3);
 assert(ac4_metal_census2p460split3129_class(0,1,1)==0);
 assert(ac4_metal_census2p460split3129_class(1,1,0)==1);
 assert(ac4_metal_census2p460split3129_class(1,0,1)==2);
 assert(ac4_metal_census2p460split3129_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1153130_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1153130_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1153130_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1153130_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1153131_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1153131_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1153131_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1153131_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1153132_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1153132_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1153132_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1153132_class(1,0,0)==3);
 assert(ac4_metal_census2p461split3133_class(0,1,1)==0);
 assert(ac4_metal_census2p461split3133_class(1,1,0)==1);
 assert(ac4_metal_census2p461split3133_class(1,0,1)==2);
 assert(ac4_metal_census2p461split3133_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1153134_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1153134_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1153134_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1153134_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1163135_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1163135_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1163135_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1163135_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1163136_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1163136_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1163136_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1163136_class(1,0,0)==3);
 assert(ac4_metal_census2p462split3137_class(0,1,1)==0);
 assert(ac4_metal_census2p462split3137_class(1,1,0)==1);
 assert(ac4_metal_census2p462split3137_class(1,0,1)==2);
 assert(ac4_metal_census2p462split3137_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1163138_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1163138_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1163138_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1163138_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1163139_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1163139_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1163139_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1163139_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1163140_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1163140_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1163140_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1163140_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1163141_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1163141_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1163141_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1163141_class(1,0,0)==3);
 assert(ac4_metal_census2p463split3142_class(0,1,1)==0);
 assert(ac4_metal_census2p463split3142_class(1,1,0)==1);
 assert(ac4_metal_census2p463split3142_class(1,0,1)==2);
 assert(ac4_metal_census2p463split3142_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1163143_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1163143_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1163143_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1163143_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1163144_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1163144_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1163144_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1163144_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1163145_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1163145_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1163145_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1163145_class(1,0,0)==3);
 assert(ac4_metal_census2p464split3146_class(0,1,1)==0);
 assert(ac4_metal_census2p464split3146_class(1,1,0)==1);
 assert(ac4_metal_census2p464split3146_class(1,0,1)==2);
 assert(ac4_metal_census2p464split3146_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1163147_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1163147_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1163147_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1163147_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1173148_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1173148_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1173148_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1173148_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1173149_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1173149_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1173149_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1173149_class(1,0,0)==3);
 assert(ac4_metal_census2p465split3150_class(0,1,1)==0);
 assert(ac4_metal_census2p465split3150_class(1,1,0)==1);
 assert(ac4_metal_census2p465split3150_class(1,0,1)==2);
 assert(ac4_metal_census2p465split3150_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1173151_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1173151_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1173151_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1173151_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1173152_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1173152_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1173152_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1173152_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1173153_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1173153_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1173153_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1173153_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1173154_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1173154_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1173154_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1173154_class(1,0,0)==3);
 assert(ac4_metal_census2p466split3155_class(0,1,1)==0);
 assert(ac4_metal_census2p466split3155_class(1,1,0)==1);
 assert(ac4_metal_census2p466split3155_class(1,0,1)==2);
 assert(ac4_metal_census2p466split3155_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1173156_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1173156_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1173156_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1173156_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1173157_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1173157_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1173157_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1173157_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1173158_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1173158_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1173158_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1173158_class(1,0,0)==3);
 assert(ac4_metal_census2p467split3159_class(0,1,1)==0);
 assert(ac4_metal_census2p467split3159_class(1,1,0)==1);
 assert(ac4_metal_census2p467split3159_class(1,0,1)==2);
 assert(ac4_metal_census2p467split3159_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1173160_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1173160_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1173160_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1173160_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1183161_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1183161_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1183161_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1183161_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1183162_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1183162_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1183162_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1183162_class(1,0,0)==3);
 assert(ac4_metal_census2p468split3163_class(0,1,1)==0);
 assert(ac4_metal_census2p468split3163_class(1,1,0)==1);
 assert(ac4_metal_census2p468split3163_class(1,0,1)==2);
 assert(ac4_metal_census2p468split3163_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1183164_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1183164_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1183164_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1183164_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1183165_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1183165_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1183165_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1183165_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1183166_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1183166_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1183166_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1183166_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1183167_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1183167_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1183167_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1183167_class(1,0,0)==3);
 assert(ac4_metal_census2p469split3168_class(0,1,1)==0);
 assert(ac4_metal_census2p469split3168_class(1,1,0)==1);
 assert(ac4_metal_census2p469split3168_class(1,0,1)==2);
 assert(ac4_metal_census2p469split3168_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1183169_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1183169_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1183169_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1183169_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1183170_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1183170_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1183170_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1183170_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1183171_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1183171_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1183171_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1183171_class(1,0,0)==3);
 assert(ac4_metal_census2p470split3172_class(0,1,1)==0);
 assert(ac4_metal_census2p470split3172_class(1,1,0)==1);
 assert(ac4_metal_census2p470split3172_class(1,0,1)==2);
 assert(ac4_metal_census2p470split3172_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1183173_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1183173_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1183173_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1183173_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1193174_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1193174_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1193174_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1193174_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1193175_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1193175_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1193175_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1193175_class(1,0,0)==3);
 assert(ac4_metal_census2p471split3176_class(0,1,1)==0);
 assert(ac4_metal_census2p471split3176_class(1,1,0)==1);
 assert(ac4_metal_census2p471split3176_class(1,0,1)==2);
 assert(ac4_metal_census2p471split3176_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1193177_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1193177_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1193177_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1193177_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1193178_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1193178_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1193178_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1193178_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1193179_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1193179_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1193179_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1193179_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1193180_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1193180_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1193180_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1193180_class(1,0,0)==3);
 assert(ac4_metal_census2p472split3181_class(0,1,1)==0);
 assert(ac4_metal_census2p472split3181_class(1,1,0)==1);
 assert(ac4_metal_census2p472split3181_class(1,0,1)==2);
 assert(ac4_metal_census2p472split3181_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1193182_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1193182_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1193182_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1193182_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1193183_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1193183_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1193183_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1193183_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1193184_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1193184_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1193184_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1193184_class(1,0,0)==3);
 assert(ac4_metal_census2p473split3185_class(0,1,1)==0);
 assert(ac4_metal_census2p473split3185_class(1,1,0)==1);
 assert(ac4_metal_census2p473split3185_class(1,0,1)==2);
 assert(ac4_metal_census2p473split3185_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1193186_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1193186_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1193186_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1193186_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1203187_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1203187_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1203187_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1203187_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1203188_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1203188_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1203188_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1203188_class(1,0,0)==3);
 assert(ac4_metal_census2p474split3189_class(0,1,1)==0);
 assert(ac4_metal_census2p474split3189_class(1,1,0)==1);
 assert(ac4_metal_census2p474split3189_class(1,0,1)==2);
 assert(ac4_metal_census2p474split3189_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1203190_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1203190_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1203190_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1203190_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1203191_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1203191_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1203191_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1203191_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1203192_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1203192_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1203192_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1203192_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1203193_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1203193_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1203193_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1203193_class(1,0,0)==3);
 assert(ac4_metal_census2p475split3194_class(0,1,1)==0);
 assert(ac4_metal_census2p475split3194_class(1,1,0)==1);
 assert(ac4_metal_census2p475split3194_class(1,0,1)==2);
 assert(ac4_metal_census2p475split3194_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1203195_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1203195_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1203195_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1203195_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1203196_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1203196_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1203196_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1203196_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1203197_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1203197_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1203197_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1203197_class(1,0,0)==3);
 assert(ac4_metal_census2p476split3198_class(0,1,1)==0);
 assert(ac4_metal_census2p476split3198_class(1,1,0)==1);
 assert(ac4_metal_census2p476split3198_class(1,0,1)==2);
 assert(ac4_metal_census2p476split3198_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1203199_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1203199_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1203199_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1203199_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1213200_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1213200_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1213200_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1213200_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1213201_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1213201_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1213201_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1213201_class(1,0,0)==3);
 assert(ac4_metal_census2p477split3202_class(0,1,1)==0);
 assert(ac4_metal_census2p477split3202_class(1,1,0)==1);
 assert(ac4_metal_census2p477split3202_class(1,0,1)==2);
 assert(ac4_metal_census2p477split3202_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1213203_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1213203_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1213203_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1213203_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1213204_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1213204_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1213204_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1213204_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1213205_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1213205_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1213205_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1213205_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1213206_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1213206_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1213206_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1213206_class(1,0,0)==3);
 assert(ac4_metal_census2p478split3207_class(0,1,1)==0);
 assert(ac4_metal_census2p478split3207_class(1,1,0)==1);
 assert(ac4_metal_census2p478split3207_class(1,0,1)==2);
 assert(ac4_metal_census2p478split3207_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1213208_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1213208_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1213208_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1213208_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1213209_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1213209_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1213209_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1213209_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1213210_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1213210_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1213210_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1213210_class(1,0,0)==3);
 assert(ac4_metal_census2p479split3211_class(0,1,1)==0);
 assert(ac4_metal_census2p479split3211_class(1,1,0)==1);
 assert(ac4_metal_census2p479split3211_class(1,0,1)==2);
 assert(ac4_metal_census2p479split3211_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1213212_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1213212_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1213212_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1213212_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1223213_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1223213_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1223213_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1223213_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1223214_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1223214_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1223214_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1223214_class(1,0,0)==3);
 assert(ac4_metal_census2p480split3215_class(0,1,1)==0);
 assert(ac4_metal_census2p480split3215_class(1,1,0)==1);
 assert(ac4_metal_census2p480split3215_class(1,0,1)==2);
 assert(ac4_metal_census2p480split3215_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1223216_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1223216_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1223216_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1223216_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1223217_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1223217_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1223217_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1223217_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1223218_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1223218_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1223218_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1223218_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1223219_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1223219_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1223219_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1223219_class(1,0,0)==3);
 assert(ac4_metal_census2p481split3220_class(0,1,1)==0);
 assert(ac4_metal_census2p481split3220_class(1,1,0)==1);
 assert(ac4_metal_census2p481split3220_class(1,0,1)==2);
 assert(ac4_metal_census2p481split3220_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1223221_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1223221_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1223221_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1223221_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1223222_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1223222_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1223222_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1223222_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1223223_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1223223_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1223223_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1223223_class(1,0,0)==3);
 assert(ac4_metal_census2p482split3224_class(0,1,1)==0);
 assert(ac4_metal_census2p482split3224_class(1,1,0)==1);
 assert(ac4_metal_census2p482split3224_class(1,0,1)==2);
 assert(ac4_metal_census2p482split3224_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1223225_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1223225_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1223225_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1223225_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1233226_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1233226_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1233226_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1233226_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1233227_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1233227_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1233227_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1233227_class(1,0,0)==3);
 assert(ac4_metal_census2p483split3228_class(0,1,1)==0);
 assert(ac4_metal_census2p483split3228_class(1,1,0)==1);
 assert(ac4_metal_census2p483split3228_class(1,0,1)==2);
 assert(ac4_metal_census2p483split3228_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1233229_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1233229_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1233229_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1233229_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1233230_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1233230_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1233230_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1233230_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1233231_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1233231_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1233231_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1233231_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1233232_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1233232_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1233232_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1233232_class(1,0,0)==3);
 assert(ac4_metal_census2p484split3233_class(0,1,1)==0);
 assert(ac4_metal_census2p484split3233_class(1,1,0)==1);
 assert(ac4_metal_census2p484split3233_class(1,0,1)==2);
 assert(ac4_metal_census2p484split3233_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1233234_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1233234_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1233234_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1233234_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1233235_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1233235_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1233235_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1233235_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1233236_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1233236_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1233236_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1233236_class(1,0,0)==3);
 assert(ac4_metal_census2p485split3237_class(0,1,1)==0);
 assert(ac4_metal_census2p485split3237_class(1,1,0)==1);
 assert(ac4_metal_census2p485split3237_class(1,0,1)==2);
 assert(ac4_metal_census2p485split3237_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1233238_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1233238_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1233238_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1233238_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1243239_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1243239_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1243239_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1243239_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1243240_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1243240_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1243240_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1243240_class(1,0,0)==3);
 assert(ac4_metal_census2p486split3241_class(0,1,1)==0);
 assert(ac4_metal_census2p486split3241_class(1,1,0)==1);
 assert(ac4_metal_census2p486split3241_class(1,0,1)==2);
 assert(ac4_metal_census2p486split3241_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1243242_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1243242_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1243242_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1243242_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1243243_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1243243_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1243243_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1243243_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1243244_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1243244_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1243244_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1243244_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1243245_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1243245_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1243245_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1243245_class(1,0,0)==3);
 assert(ac4_metal_census2p487split3246_class(0,1,1)==0);
 assert(ac4_metal_census2p487split3246_class(1,1,0)==1);
 assert(ac4_metal_census2p487split3246_class(1,0,1)==2);
 assert(ac4_metal_census2p487split3246_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1243247_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1243247_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1243247_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1243247_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1243248_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1243248_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1243248_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1243248_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1243249_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1243249_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1243249_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1243249_class(1,0,0)==3);
 assert(ac4_metal_census2p488split3250_class(0,1,1)==0);
 assert(ac4_metal_census2p488split3250_class(1,1,0)==1);
 assert(ac4_metal_census2p488split3250_class(1,0,1)==2);
 assert(ac4_metal_census2p488split3250_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1243251_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1243251_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1243251_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1243251_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1253252_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1253252_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1253252_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1253252_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1253253_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1253253_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1253253_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1253253_class(1,0,0)==3);
 assert(ac4_metal_census2p489split3254_class(0,1,1)==0);
 assert(ac4_metal_census2p489split3254_class(1,1,0)==1);
 assert(ac4_metal_census2p489split3254_class(1,0,1)==2);
 assert(ac4_metal_census2p489split3254_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1253255_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1253255_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1253255_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1253255_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1253256_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1253256_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1253256_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1253256_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1253257_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1253257_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1253257_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1253257_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1253258_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1253258_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1253258_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1253258_class(1,0,0)==3);
 assert(ac4_metal_census2p490split3259_class(0,1,1)==0);
 assert(ac4_metal_census2p490split3259_class(1,1,0)==1);
 assert(ac4_metal_census2p490split3259_class(1,0,1)==2);
 assert(ac4_metal_census2p490split3259_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1253260_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1253260_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1253260_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1253260_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1253261_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1253261_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1253261_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1253261_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1253262_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1253262_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1253262_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1253262_class(1,0,0)==3);
 assert(ac4_metal_census2p491split3263_class(0,1,1)==0);
 assert(ac4_metal_census2p491split3263_class(1,1,0)==1);
 assert(ac4_metal_census2p491split3263_class(1,0,1)==2);
 assert(ac4_metal_census2p491split3263_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1253264_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1253264_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1253264_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1253264_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1263265_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1263265_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1263265_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1263265_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1263266_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1263266_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1263266_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1263266_class(1,0,0)==3);
 assert(ac4_metal_census2p492split3267_class(0,1,1)==0);
 assert(ac4_metal_census2p492split3267_class(1,1,0)==1);
 assert(ac4_metal_census2p492split3267_class(1,0,1)==2);
 assert(ac4_metal_census2p492split3267_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1263268_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1263268_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1263268_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1263268_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1263269_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1263269_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1263269_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1263269_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1263270_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1263270_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1263270_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1263270_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1263271_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1263271_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1263271_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1263271_class(1,0,0)==3);
 assert(ac4_metal_census2p493split3272_class(0,1,1)==0);
 assert(ac4_metal_census2p493split3272_class(1,1,0)==1);
 assert(ac4_metal_census2p493split3272_class(1,0,1)==2);
 assert(ac4_metal_census2p493split3272_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1263273_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1263273_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1263273_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1263273_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1263274_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1263274_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1263274_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1263274_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1263275_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1263275_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1263275_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1263275_class(1,0,0)==3);
 assert(ac4_metal_census2p494split3276_class(0,1,1)==0);
 assert(ac4_metal_census2p494split3276_class(1,1,0)==1);
 assert(ac4_metal_census2p494split3276_class(1,0,1)==2);
 assert(ac4_metal_census2p494split3276_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1263277_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1263277_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1263277_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1263277_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1273278_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1273278_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1273278_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1273278_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1273279_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1273279_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1273279_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1273279_class(1,0,0)==3);
 assert(ac4_metal_census2p495split3280_class(0,1,1)==0);
 assert(ac4_metal_census2p495split3280_class(1,1,0)==1);
 assert(ac4_metal_census2p495split3280_class(1,0,1)==2);
 assert(ac4_metal_census2p495split3280_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1273281_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1273281_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1273281_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1273281_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1273282_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1273282_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1273282_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1273282_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1273283_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1273283_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1273283_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1273283_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1273284_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1273284_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1273284_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1273284_class(1,0,0)==3);
 assert(ac4_metal_census2p496split3285_class(0,1,1)==0);
 assert(ac4_metal_census2p496split3285_class(1,1,0)==1);
 assert(ac4_metal_census2p496split3285_class(1,0,1)==2);
 assert(ac4_metal_census2p496split3285_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1273286_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1273286_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1273286_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1273286_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1273287_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1273287_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1273287_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1273287_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1273288_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1273288_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1273288_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1273288_class(1,0,0)==3);
 assert(ac4_metal_census2p497split3289_class(0,1,1)==0);
 assert(ac4_metal_census2p497split3289_class(1,1,0)==1);
 assert(ac4_metal_census2p497split3289_class(1,0,1)==2);
 assert(ac4_metal_census2p497split3289_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1273290_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1273290_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1273290_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1273290_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1283291_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1283291_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1283291_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1283291_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1283292_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1283292_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1283292_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1283292_class(1,0,0)==3);
 assert(ac4_metal_census2p498split3293_class(0,1,1)==0);
 assert(ac4_metal_census2p498split3293_class(1,1,0)==1);
 assert(ac4_metal_census2p498split3293_class(1,0,1)==2);
 assert(ac4_metal_census2p498split3293_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1283294_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1283294_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1283294_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1283294_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1283295_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1283295_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1283295_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1283295_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1283296_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1283296_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1283296_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1283296_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1283297_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1283297_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1283297_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1283297_class(1,0,0)==3);
 assert(ac4_metal_census2p499split3298_class(0,1,1)==0);
 assert(ac4_metal_census2p499split3298_class(1,1,0)==1);
 assert(ac4_metal_census2p499split3298_class(1,0,1)==2);
 assert(ac4_metal_census2p499split3298_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1283299_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1283299_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1283299_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1283299_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1283300_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1283300_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1283300_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1283300_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1283301_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1283301_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1283301_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1283301_class(1,0,0)==3);
 assert(ac4_metal_census2p500split3302_class(0,1,1)==0);
 assert(ac4_metal_census2p500split3302_class(1,1,0)==1);
 assert(ac4_metal_census2p500split3302_class(1,0,1)==2);
 assert(ac4_metal_census2p500split3302_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1283303_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1283303_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1283303_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1283303_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1293304_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1293304_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1293304_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1293304_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1293305_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1293305_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1293305_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1293305_class(1,0,0)==3);
 assert(ac4_metal_census2p501split3306_class(0,1,1)==0);
 assert(ac4_metal_census2p501split3306_class(1,1,0)==1);
 assert(ac4_metal_census2p501split3306_class(1,0,1)==2);
 assert(ac4_metal_census2p501split3306_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1293307_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1293307_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1293307_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1293307_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1293308_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1293308_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1293308_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1293308_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1293309_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1293309_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1293309_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1293309_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1293310_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1293310_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1293310_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1293310_class(1,0,0)==3);
 assert(ac4_metal_census2p502split3311_class(0,1,1)==0);
 assert(ac4_metal_census2p502split3311_class(1,1,0)==1);
 assert(ac4_metal_census2p502split3311_class(1,0,1)==2);
 assert(ac4_metal_census2p502split3311_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1293312_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1293312_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1293312_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1293312_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1293313_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1293313_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1293313_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1293313_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1293314_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1293314_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1293314_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1293314_class(1,0,0)==3);
 assert(ac4_metal_census2p503split3315_class(0,1,1)==0);
 assert(ac4_metal_census2p503split3315_class(1,1,0)==1);
 assert(ac4_metal_census2p503split3315_class(1,0,1)==2);
 assert(ac4_metal_census2p503split3315_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1293316_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1293316_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1293316_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1293316_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1303317_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1303317_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1303317_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1303317_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1303318_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1303318_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1303318_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1303318_class(1,0,0)==3);
 assert(ac4_metal_census2p504split3319_class(0,1,1)==0);
 assert(ac4_metal_census2p504split3319_class(1,1,0)==1);
 assert(ac4_metal_census2p504split3319_class(1,0,1)==2);
 assert(ac4_metal_census2p504split3319_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1303320_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1303320_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1303320_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1303320_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1303321_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1303321_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1303321_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1303321_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1303322_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1303322_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1303322_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1303322_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1303323_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1303323_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1303323_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1303323_class(1,0,0)==3);
 assert(ac4_metal_census2p505split3324_class(0,1,1)==0);
 assert(ac4_metal_census2p505split3324_class(1,1,0)==1);
 assert(ac4_metal_census2p505split3324_class(1,0,1)==2);
 assert(ac4_metal_census2p505split3324_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1303325_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1303325_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1303325_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1303325_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1303326_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1303326_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1303326_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1303326_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1303327_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1303327_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1303327_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1303327_class(1,0,0)==3);
 assert(ac4_metal_census2p506split3328_class(0,1,1)==0);
 assert(ac4_metal_census2p506split3328_class(1,1,0)==1);
 assert(ac4_metal_census2p506split3328_class(1,0,1)==2);
 assert(ac4_metal_census2p506split3328_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1303329_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1303329_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1303329_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1303329_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1313330_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1313330_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1313330_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1313330_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1313331_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1313331_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1313331_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1313331_class(1,0,0)==3);
 assert(ac4_metal_census2p507split3332_class(0,1,1)==0);
 assert(ac4_metal_census2p507split3332_class(1,1,0)==1);
 assert(ac4_metal_census2p507split3332_class(1,0,1)==2);
 assert(ac4_metal_census2p507split3332_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1313333_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1313333_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1313333_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1313333_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1313334_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1313334_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1313334_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1313334_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1313335_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1313335_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1313335_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1313335_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1313336_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1313336_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1313336_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1313336_class(1,0,0)==3);
 assert(ac4_metal_census2p508split3337_class(0,1,1)==0);
 assert(ac4_metal_census2p508split3337_class(1,1,0)==1);
 assert(ac4_metal_census2p508split3337_class(1,0,1)==2);
 assert(ac4_metal_census2p508split3337_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1313338_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1313338_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1313338_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1313338_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1313339_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1313339_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1313339_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1313339_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1313340_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1313340_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1313340_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1313340_class(1,0,0)==3);
 assert(ac4_metal_census2p509split3341_class(0,1,1)==0);
 assert(ac4_metal_census2p509split3341_class(1,1,0)==1);
 assert(ac4_metal_census2p509split3341_class(1,0,1)==2);
 assert(ac4_metal_census2p509split3341_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1313342_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1313342_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1313342_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1313342_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1323343_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1323343_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1323343_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1323343_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1323344_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1323344_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1323344_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1323344_class(1,0,0)==3);
 assert(ac4_metal_census2p510split3345_class(0,1,1)==0);
 assert(ac4_metal_census2p510split3345_class(1,1,0)==1);
 assert(ac4_metal_census2p510split3345_class(1,0,1)==2);
 assert(ac4_metal_census2p510split3345_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1323346_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1323346_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1323346_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1323346_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1323347_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1323347_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1323347_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1323347_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1323348_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1323348_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1323348_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1323348_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1323349_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1323349_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1323349_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1323349_class(1,0,0)==3);
 assert(ac4_metal_census2p511split3350_class(0,1,1)==0);
 assert(ac4_metal_census2p511split3350_class(1,1,0)==1);
 assert(ac4_metal_census2p511split3350_class(1,0,1)==2);
 assert(ac4_metal_census2p511split3350_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1323351_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1323351_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1323351_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1323351_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1323352_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1323352_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1323352_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1323352_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1323353_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1323353_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1323353_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1323353_class(1,0,0)==3);
 assert(ac4_metal_census2p512split3354_class(0,1,1)==0);
 assert(ac4_metal_census2p512split3354_class(1,1,0)==1);
 assert(ac4_metal_census2p512split3354_class(1,0,1)==2);
 assert(ac4_metal_census2p512split3354_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1323355_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1323355_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1323355_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1323355_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1333356_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1333356_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1333356_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1333356_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1333357_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1333357_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1333357_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1333357_class(1,0,0)==3);
 assert(ac4_metal_census2p513split3358_class(0,1,1)==0);
 assert(ac4_metal_census2p513split3358_class(1,1,0)==1);
 assert(ac4_metal_census2p513split3358_class(1,0,1)==2);
 assert(ac4_metal_census2p513split3358_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1333359_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1333359_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1333359_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1333359_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1333360_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1333360_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1333360_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1333360_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1333361_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1333361_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1333361_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1333361_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1333362_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1333362_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1333362_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1333362_class(1,0,0)==3);
 assert(ac4_metal_census2p514split3363_class(0,1,1)==0);
 assert(ac4_metal_census2p514split3363_class(1,1,0)==1);
 assert(ac4_metal_census2p514split3363_class(1,0,1)==2);
 assert(ac4_metal_census2p514split3363_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1333364_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1333364_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1333364_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1333364_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1333365_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1333365_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1333365_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1333365_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1333366_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1333366_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1333366_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1333366_class(1,0,0)==3);
 assert(ac4_metal_census2p515split3367_class(0,1,1)==0);
 assert(ac4_metal_census2p515split3367_class(1,1,0)==1);
 assert(ac4_metal_census2p515split3367_class(1,0,1)==2);
 assert(ac4_metal_census2p515split3367_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1333368_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1333368_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1333368_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1333368_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1343369_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1343369_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1343369_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1343369_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1343370_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1343370_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1343370_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1343370_class(1,0,0)==3);
 assert(ac4_metal_census2p516split3371_class(0,1,1)==0);
 assert(ac4_metal_census2p516split3371_class(1,1,0)==1);
 assert(ac4_metal_census2p516split3371_class(1,0,1)==2);
 assert(ac4_metal_census2p516split3371_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1343372_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1343372_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1343372_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1343372_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1343373_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1343373_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1343373_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1343373_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1343374_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1343374_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1343374_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1343374_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1343375_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1343375_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1343375_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1343375_class(1,0,0)==3);
 assert(ac4_metal_census2p517split3376_class(0,1,1)==0);
 assert(ac4_metal_census2p517split3376_class(1,1,0)==1);
 assert(ac4_metal_census2p517split3376_class(1,0,1)==2);
 assert(ac4_metal_census2p517split3376_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1343377_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1343377_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1343377_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1343377_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1343378_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1343378_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1343378_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1343378_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1343379_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1343379_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1343379_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1343379_class(1,0,0)==3);
 assert(ac4_metal_census2p518split3380_class(0,1,1)==0);
 assert(ac4_metal_census2p518split3380_class(1,1,0)==1);
 assert(ac4_metal_census2p518split3380_class(1,0,1)==2);
 assert(ac4_metal_census2p518split3380_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1343381_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1343381_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1343381_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1343381_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1353382_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1353382_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1353382_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1353382_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1353383_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1353383_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1353383_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1353383_class(1,0,0)==3);
 assert(ac4_metal_census2p519split3384_class(0,1,1)==0);
 assert(ac4_metal_census2p519split3384_class(1,1,0)==1);
 assert(ac4_metal_census2p519split3384_class(1,0,1)==2);
 assert(ac4_metal_census2p519split3384_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1353385_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1353385_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1353385_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1353385_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1353386_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1353386_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1353386_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1353386_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1353387_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1353387_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1353387_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1353387_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1353388_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1353388_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1353388_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1353388_class(1,0,0)==3);
 assert(ac4_metal_census2p520split3389_class(0,1,1)==0);
 assert(ac4_metal_census2p520split3389_class(1,1,0)==1);
 assert(ac4_metal_census2p520split3389_class(1,0,1)==2);
 assert(ac4_metal_census2p520split3389_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1353390_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1353390_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1353390_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1353390_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1353391_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1353391_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1353391_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1353391_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1353392_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1353392_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1353392_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1353392_class(1,0,0)==3);
 assert(ac4_metal_census2p521split3393_class(0,1,1)==0);
 assert(ac4_metal_census2p521split3393_class(1,1,0)==1);
 assert(ac4_metal_census2p521split3393_class(1,0,1)==2);
 assert(ac4_metal_census2p521split3393_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1353394_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1353394_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1353394_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1353394_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1363395_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1363395_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1363395_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1363395_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1363396_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1363396_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1363396_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1363396_class(1,0,0)==3);
 assert(ac4_metal_census2p522split3397_class(0,1,1)==0);
 assert(ac4_metal_census2p522split3397_class(1,1,0)==1);
 assert(ac4_metal_census2p522split3397_class(1,0,1)==2);
 assert(ac4_metal_census2p522split3397_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1363398_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1363398_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1363398_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1363398_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1363399_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1363399_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1363399_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1363399_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1363400_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1363400_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1363400_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1363400_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1363401_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1363401_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1363401_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1363401_class(1,0,0)==3);
 assert(ac4_metal_census2p523split3402_class(0,1,1)==0);
 assert(ac4_metal_census2p523split3402_class(1,1,0)==1);
 assert(ac4_metal_census2p523split3402_class(1,0,1)==2);
 assert(ac4_metal_census2p523split3402_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1363403_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1363403_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1363403_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1363403_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1363404_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1363404_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1363404_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1363404_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1363405_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1363405_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1363405_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1363405_class(1,0,0)==3);
 assert(ac4_metal_census2p524split3406_class(0,1,1)==0);
 assert(ac4_metal_census2p524split3406_class(1,1,0)==1);
 assert(ac4_metal_census2p524split3406_class(1,0,1)==2);
 assert(ac4_metal_census2p524split3406_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1363407_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1363407_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1363407_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1363407_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1373408_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1373408_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1373408_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1373408_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1373409_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1373409_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1373409_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1373409_class(1,0,0)==3);
 assert(ac4_metal_census2p525split3410_class(0,1,1)==0);
 assert(ac4_metal_census2p525split3410_class(1,1,0)==1);
 assert(ac4_metal_census2p525split3410_class(1,0,1)==2);
 assert(ac4_metal_census2p525split3410_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1373411_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1373411_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1373411_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1373411_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1373412_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1373412_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1373412_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1373412_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1373413_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1373413_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1373413_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1373413_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1373414_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1373414_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1373414_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1373414_class(1,0,0)==3);
 assert(ac4_metal_census2p526split3415_class(0,1,1)==0);
 assert(ac4_metal_census2p526split3415_class(1,1,0)==1);
 assert(ac4_metal_census2p526split3415_class(1,0,1)==2);
 assert(ac4_metal_census2p526split3415_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1373416_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1373416_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1373416_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1373416_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1373417_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1373417_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1373417_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1373417_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1373418_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1373418_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1373418_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1373418_class(1,0,0)==3);
 assert(ac4_metal_census2p527split3419_class(0,1,1)==0);
 assert(ac4_metal_census2p527split3419_class(1,1,0)==1);
 assert(ac4_metal_census2p527split3419_class(1,0,1)==2);
 assert(ac4_metal_census2p527split3419_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1373420_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1373420_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1373420_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1373420_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1383421_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1383421_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1383421_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1383421_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1383422_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1383422_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1383422_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1383422_class(1,0,0)==3);
 assert(ac4_metal_census2p528split3423_class(0,1,1)==0);
 assert(ac4_metal_census2p528split3423_class(1,1,0)==1);
 assert(ac4_metal_census2p528split3423_class(1,0,1)==2);
 assert(ac4_metal_census2p528split3423_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1383424_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1383424_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1383424_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1383424_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1383425_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1383425_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1383425_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1383425_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1383426_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1383426_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1383426_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1383426_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1383427_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1383427_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1383427_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1383427_class(1,0,0)==3);
 assert(ac4_metal_census2p529split3428_class(0,1,1)==0);
 assert(ac4_metal_census2p529split3428_class(1,1,0)==1);
 assert(ac4_metal_census2p529split3428_class(1,0,1)==2);
 assert(ac4_metal_census2p529split3428_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1383429_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1383429_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1383429_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1383429_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1383430_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1383430_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1383430_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1383430_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1383431_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1383431_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1383431_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1383431_class(1,0,0)==3);
 assert(ac4_metal_census2p530split3432_class(0,1,1)==0);
 assert(ac4_metal_census2p530split3432_class(1,1,0)==1);
 assert(ac4_metal_census2p530split3432_class(1,0,1)==2);
 assert(ac4_metal_census2p530split3432_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1383433_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1383433_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1383433_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1383433_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1393434_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1393434_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1393434_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1393434_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1393435_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1393435_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1393435_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1393435_class(1,0,0)==3);
 assert(ac4_metal_census2p531split3436_class(0,1,1)==0);
 assert(ac4_metal_census2p531split3436_class(1,1,0)==1);
 assert(ac4_metal_census2p531split3436_class(1,0,1)==2);
 assert(ac4_metal_census2p531split3436_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1393437_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1393437_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1393437_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1393437_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1393438_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1393438_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1393438_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1393438_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1393439_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1393439_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1393439_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1393439_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1393440_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1393440_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1393440_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1393440_class(1,0,0)==3);
 assert(ac4_metal_census2p532split3441_class(0,1,1)==0);
 assert(ac4_metal_census2p532split3441_class(1,1,0)==1);
 assert(ac4_metal_census2p532split3441_class(1,0,1)==2);
 assert(ac4_metal_census2p532split3441_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1393442_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1393442_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1393442_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1393442_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1393443_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1393443_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1393443_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1393443_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1393444_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1393444_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1393444_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1393444_class(1,0,0)==3);
 assert(ac4_metal_census2p533split3445_class(0,1,1)==0);
 assert(ac4_metal_census2p533split3445_class(1,1,0)==1);
 assert(ac4_metal_census2p533split3445_class(1,0,1)==2);
 assert(ac4_metal_census2p533split3445_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1393446_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1393446_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1393446_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1393446_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1403447_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1403447_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1403447_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1403447_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1403448_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1403448_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1403448_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1403448_class(1,0,0)==3);
 assert(ac4_metal_census2p534split3449_class(0,1,1)==0);
 assert(ac4_metal_census2p534split3449_class(1,1,0)==1);
 assert(ac4_metal_census2p534split3449_class(1,0,1)==2);
 assert(ac4_metal_census2p534split3449_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1403450_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1403450_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1403450_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1403450_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1403451_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1403451_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1403451_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1403451_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1403452_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1403452_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1403452_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1403452_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1403453_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1403453_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1403453_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1403453_class(1,0,0)==3);
 assert(ac4_metal_census2p535split3454_class(0,1,1)==0);
 assert(ac4_metal_census2p535split3454_class(1,1,0)==1);
 assert(ac4_metal_census2p535split3454_class(1,0,1)==2);
 assert(ac4_metal_census2p535split3454_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1403455_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1403455_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1403455_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1403455_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1403456_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1403456_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1403456_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1403456_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1403457_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1403457_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1403457_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1403457_class(1,0,0)==3);
 assert(ac4_metal_census2p536split3458_class(0,1,1)==0);
 assert(ac4_metal_census2p536split3458_class(1,1,0)==1);
 assert(ac4_metal_census2p536split3458_class(1,0,1)==2);
 assert(ac4_metal_census2p536split3458_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1403459_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1403459_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1403459_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1403459_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1413460_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1413460_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1413460_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1413460_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1413461_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1413461_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1413461_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1413461_class(1,0,0)==3);
 assert(ac4_metal_census2p537split3462_class(0,1,1)==0);
 assert(ac4_metal_census2p537split3462_class(1,1,0)==1);
 assert(ac4_metal_census2p537split3462_class(1,0,1)==2);
 assert(ac4_metal_census2p537split3462_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1413463_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1413463_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1413463_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1413463_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1413464_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1413464_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1413464_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1413464_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1413465_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1413465_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1413465_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1413465_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1413466_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1413466_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1413466_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1413466_class(1,0,0)==3);
 assert(ac4_metal_census2p538split3467_class(0,1,1)==0);
 assert(ac4_metal_census2p538split3467_class(1,1,0)==1);
 assert(ac4_metal_census2p538split3467_class(1,0,1)==2);
 assert(ac4_metal_census2p538split3467_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1413468_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1413468_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1413468_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1413468_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1413469_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1413469_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1413469_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1413469_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1413470_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1413470_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1413470_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1413470_class(1,0,0)==3);
 assert(ac4_metal_census2p539split3471_class(0,1,1)==0);
 assert(ac4_metal_census2p539split3471_class(1,1,0)==1);
 assert(ac4_metal_census2p539split3471_class(1,0,1)==2);
 assert(ac4_metal_census2p539split3471_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1413472_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1413472_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1413472_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1413472_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1423473_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1423473_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1423473_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1423473_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1423474_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1423474_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1423474_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1423474_class(1,0,0)==3);
 assert(ac4_metal_census2p540split3475_class(0,1,1)==0);
 assert(ac4_metal_census2p540split3475_class(1,1,0)==1);
 assert(ac4_metal_census2p540split3475_class(1,0,1)==2);
 assert(ac4_metal_census2p540split3475_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1423476_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1423476_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1423476_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1423476_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1423477_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1423477_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1423477_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1423477_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1423478_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1423478_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1423478_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1423478_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1423479_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1423479_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1423479_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1423479_class(1,0,0)==3);
 assert(ac4_metal_census2p541split3480_class(0,1,1)==0);
 assert(ac4_metal_census2p541split3480_class(1,1,0)==1);
 assert(ac4_metal_census2p541split3480_class(1,0,1)==2);
 assert(ac4_metal_census2p541split3480_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1423481_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1423481_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1423481_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1423481_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1423482_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1423482_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1423482_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1423482_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1423483_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1423483_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1423483_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1423483_class(1,0,0)==3);
 assert(ac4_metal_census2p542split3484_class(0,1,1)==0);
 assert(ac4_metal_census2p542split3484_class(1,1,0)==1);
 assert(ac4_metal_census2p542split3484_class(1,0,1)==2);
 assert(ac4_metal_census2p542split3484_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1423485_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1423485_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1423485_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1423485_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1433486_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1433486_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1433486_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1433486_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1433487_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1433487_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1433487_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1433487_class(1,0,0)==3);
 assert(ac4_metal_census2p543split3488_class(0,1,1)==0);
 assert(ac4_metal_census2p543split3488_class(1,1,0)==1);
 assert(ac4_metal_census2p543split3488_class(1,0,1)==2);
 assert(ac4_metal_census2p543split3488_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1433489_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1433489_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1433489_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1433489_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1433490_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1433490_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1433490_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1433490_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1433491_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1433491_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1433491_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1433491_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1433492_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1433492_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1433492_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1433492_class(1,0,0)==3);
 assert(ac4_metal_census2p544split3493_class(0,1,1)==0);
 assert(ac4_metal_census2p544split3493_class(1,1,0)==1);
 assert(ac4_metal_census2p544split3493_class(1,0,1)==2);
 assert(ac4_metal_census2p544split3493_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1433494_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1433494_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1433494_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1433494_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1433495_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1433495_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1433495_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1433495_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1433496_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1433496_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1433496_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1433496_class(1,0,0)==3);
 assert(ac4_metal_census2p545split3497_class(0,1,1)==0);
 assert(ac4_metal_census2p545split3497_class(1,1,0)==1);
 assert(ac4_metal_census2p545split3497_class(1,0,1)==2);
 assert(ac4_metal_census2p545split3497_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1433498_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1433498_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1433498_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1433498_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1443499_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1443499_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1443499_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1443499_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1443500_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1443500_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1443500_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1443500_class(1,0,0)==3);
 assert(ac4_metal_census2p546split3501_class(0,1,1)==0);
 assert(ac4_metal_census2p546split3501_class(1,1,0)==1);
 assert(ac4_metal_census2p546split3501_class(1,0,1)==2);
 assert(ac4_metal_census2p546split3501_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1443502_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1443502_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1443502_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1443502_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1443503_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1443503_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1443503_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1443503_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1443504_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1443504_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1443504_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1443504_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1443505_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1443505_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1443505_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1443505_class(1,0,0)==3);
 assert(ac4_metal_census2p547split3506_class(0,1,1)==0);
 assert(ac4_metal_census2p547split3506_class(1,1,0)==1);
 assert(ac4_metal_census2p547split3506_class(1,0,1)==2);
 assert(ac4_metal_census2p547split3506_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1443507_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1443507_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1443507_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1443507_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1443508_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1443508_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1443508_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1443508_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1443509_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1443509_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1443509_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1443509_class(1,0,0)==3);
 assert(ac4_metal_census2p548split3510_class(0,1,1)==0);
 assert(ac4_metal_census2p548split3510_class(1,1,0)==1);
 assert(ac4_metal_census2p548split3510_class(1,0,1)==2);
 assert(ac4_metal_census2p548split3510_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1443511_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1443511_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1443511_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1443511_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1453512_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1453512_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1453512_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1453512_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1453513_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1453513_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1453513_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1453513_class(1,0,0)==3);
 assert(ac4_metal_census2p549split3514_class(0,1,1)==0);
 assert(ac4_metal_census2p549split3514_class(1,1,0)==1);
 assert(ac4_metal_census2p549split3514_class(1,0,1)==2);
 assert(ac4_metal_census2p549split3514_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1453515_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1453515_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1453515_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1453515_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1453516_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1453516_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1453516_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1453516_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1453517_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1453517_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1453517_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1453517_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1453518_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1453518_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1453518_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1453518_class(1,0,0)==3);
 assert(ac4_metal_census2p550split3519_class(0,1,1)==0);
 assert(ac4_metal_census2p550split3519_class(1,1,0)==1);
 assert(ac4_metal_census2p550split3519_class(1,0,1)==2);
 assert(ac4_metal_census2p550split3519_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1453520_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1453520_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1453520_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1453520_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1453521_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1453521_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1453521_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1453521_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1453522_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1453522_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1453522_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1453522_class(1,0,0)==3);
 assert(ac4_metal_census2p551split3523_class(0,1,1)==0);
 assert(ac4_metal_census2p551split3523_class(1,1,0)==1);
 assert(ac4_metal_census2p551split3523_class(1,0,1)==2);
 assert(ac4_metal_census2p551split3523_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1453524_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1453524_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1453524_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1453524_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1463525_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1463525_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1463525_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1463525_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1463526_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1463526_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1463526_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1463526_class(1,0,0)==3);
 assert(ac4_metal_census2p552split3527_class(0,1,1)==0);
 assert(ac4_metal_census2p552split3527_class(1,1,0)==1);
 assert(ac4_metal_census2p552split3527_class(1,0,1)==2);
 assert(ac4_metal_census2p552split3527_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1463528_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1463528_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1463528_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1463528_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1463529_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1463529_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1463529_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1463529_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1463530_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1463530_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1463530_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1463530_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1463531_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1463531_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1463531_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1463531_class(1,0,0)==3);
 assert(ac4_metal_census2p553split3532_class(0,1,1)==0);
 assert(ac4_metal_census2p553split3532_class(1,1,0)==1);
 assert(ac4_metal_census2p553split3532_class(1,0,1)==2);
 assert(ac4_metal_census2p553split3532_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1463533_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1463533_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1463533_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1463533_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1463534_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1463534_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1463534_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1463534_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1463535_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1463535_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1463535_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1463535_class(1,0,0)==3);
 assert(ac4_metal_census2p554split3536_class(0,1,1)==0);
 assert(ac4_metal_census2p554split3536_class(1,1,0)==1);
 assert(ac4_metal_census2p554split3536_class(1,0,1)==2);
 assert(ac4_metal_census2p554split3536_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1463537_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1463537_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1463537_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1463537_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1473538_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1473538_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1473538_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1473538_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1473539_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1473539_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1473539_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1473539_class(1,0,0)==3);
 assert(ac4_metal_census2p555split3540_class(0,1,1)==0);
 assert(ac4_metal_census2p555split3540_class(1,1,0)==1);
 assert(ac4_metal_census2p555split3540_class(1,0,1)==2);
 assert(ac4_metal_census2p555split3540_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1473541_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1473541_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1473541_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1473541_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1473542_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1473542_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1473542_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1473542_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1473543_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1473543_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1473543_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1473543_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1473544_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1473544_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1473544_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1473544_class(1,0,0)==3);
 assert(ac4_metal_census2p556split3545_class(0,1,1)==0);
 assert(ac4_metal_census2p556split3545_class(1,1,0)==1);
 assert(ac4_metal_census2p556split3545_class(1,0,1)==2);
 assert(ac4_metal_census2p556split3545_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1473546_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1473546_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1473546_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1473546_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1473547_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1473547_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1473547_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1473547_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1473548_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1473548_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1473548_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1473548_class(1,0,0)==3);
 assert(ac4_metal_census2p557split3549_class(0,1,1)==0);
 assert(ac4_metal_census2p557split3549_class(1,1,0)==1);
 assert(ac4_metal_census2p557split3549_class(1,0,1)==2);
 assert(ac4_metal_census2p557split3549_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1473550_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1473550_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1473550_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1473550_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1483551_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1483551_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1483551_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1483551_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1483552_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1483552_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1483552_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1483552_class(1,0,0)==3);
 assert(ac4_metal_census2p558split3553_class(0,1,1)==0);
 assert(ac4_metal_census2p558split3553_class(1,1,0)==1);
 assert(ac4_metal_census2p558split3553_class(1,0,1)==2);
 assert(ac4_metal_census2p558split3553_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1483554_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1483554_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1483554_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1483554_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1483555_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1483555_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1483555_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1483555_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1483556_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1483556_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1483556_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1483556_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1483557_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1483557_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1483557_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1483557_class(1,0,0)==3);
 assert(ac4_metal_census2p559split3558_class(0,1,1)==0);
 assert(ac4_metal_census2p559split3558_class(1,1,0)==1);
 assert(ac4_metal_census2p559split3558_class(1,0,1)==2);
 assert(ac4_metal_census2p559split3558_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1483559_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1483559_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1483559_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1483559_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1483560_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1483560_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1483560_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1483560_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1483561_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1483561_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1483561_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1483561_class(1,0,0)==3);
 assert(ac4_metal_census2p560split3562_class(0,1,1)==0);
 assert(ac4_metal_census2p560split3562_class(1,1,0)==1);
 assert(ac4_metal_census2p560split3562_class(1,0,1)==2);
 assert(ac4_metal_census2p560split3562_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1483563_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1483563_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1483563_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1483563_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1493564_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1493564_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1493564_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1493564_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1493565_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1493565_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1493565_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1493565_class(1,0,0)==3);
 assert(ac4_metal_census2p561split3566_class(0,1,1)==0);
 assert(ac4_metal_census2p561split3566_class(1,1,0)==1);
 assert(ac4_metal_census2p561split3566_class(1,0,1)==2);
 assert(ac4_metal_census2p561split3566_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1493567_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1493567_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1493567_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1493567_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1493568_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1493568_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1493568_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1493568_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1493569_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1493569_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1493569_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1493569_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1493570_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1493570_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1493570_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1493570_class(1,0,0)==3);
 assert(ac4_metal_census2p562split3571_class(0,1,1)==0);
 assert(ac4_metal_census2p562split3571_class(1,1,0)==1);
 assert(ac4_metal_census2p562split3571_class(1,0,1)==2);
 assert(ac4_metal_census2p562split3571_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1493572_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1493572_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1493572_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1493572_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1493573_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1493573_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1493573_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1493573_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1493574_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1493574_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1493574_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1493574_class(1,0,0)==3);
 assert(ac4_metal_census2p563split3575_class(0,1,1)==0);
 assert(ac4_metal_census2p563split3575_class(1,1,0)==1);
 assert(ac4_metal_census2p563split3575_class(1,0,1)==2);
 assert(ac4_metal_census2p563split3575_class(1,0,0)==3);
 assert(ac4_metal_nonblitbothsum1493576_class(0,1,1)==0);
 assert(ac4_metal_nonblitbothsum1493576_class(1,1,0)==1);
 assert(ac4_metal_nonblitbothsum1493576_class(1,0,1)==2);
 assert(ac4_metal_nonblitbothsum1493576_class(1,0,0)==3);
 assert(ac4_metal_blitbothsum1503577_class(0,1,1)==0);
 assert(ac4_metal_blitbothsum1503577_class(1,1,0)==1);
 assert(ac4_metal_blitbothsum1503577_class(1,0,1)==2);
 assert(ac4_metal_blitbothsum1503577_class(1,0,0)==3);
 assert(ac4_metal_fholdbothsum1503578_class(0,1,1)==0);
 assert(ac4_metal_fholdbothsum1503578_class(1,1,0)==1);
 assert(ac4_metal_fholdbothsum1503578_class(1,0,1)==2);
 assert(ac4_metal_fholdbothsum1503578_class(1,0,0)==3);
 assert(ac4_metal_census2p564split3579_class(0,1,1)==0);
 assert(ac4_metal_census2p564split3579_class(1,1,0)==1);
 assert(ac4_metal_census2p564split3579_class(1,0,1)==2);
 assert(ac4_metal_census2p564split3579_class(1,0,0)==3);
 assert(ac4_metal_tornbothsum1503580_class(0,1,1)==0);
 assert(ac4_metal_tornbothsum1503580_class(1,1,0)==1);
 assert(ac4_metal_tornbothsum1503580_class(1,0,1)==2);
 assert(ac4_metal_tornbothsum1503580_class(1,0,0)==3);
 assert(ac4_metal_nwholdbothsum1503581_class(0,1,1)==0);
 assert(ac4_metal_nwholdbothsum1503581_class(1,1,0)==1);
 assert(ac4_metal_nwholdbothsum1503581_class(1,0,1)==2);
 assert(ac4_metal_nwholdbothsum1503581_class(1,0,0)==3);
 assert(ac4_metal_noencbothsum1503582_class(0,1,1)==0);
 assert(ac4_metal_noencbothsum1503582_class(1,1,0)==1);
 assert(ac4_metal_noencbothsum1503582_class(1,0,1)==2);
 assert(ac4_metal_noencbothsum1503582_class(1,0,0)==3);
 assert(ac4_metal_retrybothsum1503583_class(0,1,1)==0);
 assert(ac4_metal_retrybothsum1503583_class(1,1,0)==1);
 assert(ac4_metal_retrybothsum1503583_class(1,0,1)==2);
 assert(ac4_metal_retrybothsum1503583_class(1,0,0)==3);
 assert(ac4_metal_census2p565split3584_class(0,1,1)==0);
 assert(ac4_metal_census2p565split3584_class(1,1,0)==1);
 assert(ac4_metal_census2p565split3584_class(1,0,1)==2);
 assert(ac4_metal_census2p565split3584_class(1,0,0)==3);
 assert(ac4_metal_nodrawbothsum1503585_class(0,1,1)==0);
 assert(ac4_metal_nodrawbothsum1503585_class(1,1,0)==1);
 assert(ac4_metal_nodrawbothsum1503585_class(1,0,1)==2);
 assert(ac4_metal_nodrawbothsum1503585_class(1,0,0)==3);
 assert(ac4_metal_fmtbothsum1503586_class(0,1,1)==0);
 assert(ac4_metal_fmtbothsum1503586_class(1,1,0)==1);
 assert(ac4_metal_fmtbothsum1503586_class(1,0,1)==2);
 assert(ac4_metal_fmtbothsum1503586_class(1,0,0)==3);
 assert(ac4_metal_notexbothsum1503587_class(0,1,1)==0);
 assert(ac4_metal_notexbothsum1503587_class(1,1,0)==1);
 assert(ac4_metal_notexbothsum1503587_class(1,0,1)==2);
 assert(ac4_metal_notexbothsum1503587_class(1,0,0)==3);
 ac4_metal_stats_dump(); ac4_metal_shutdown();
 printf("metal_backend_test PASS\n"); return 0; }
