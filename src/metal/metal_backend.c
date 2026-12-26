/* Portable recording Metal backend (phase 27): same ABI as Apple .mm.
 * Validates state, counts commands, implements Map ring + pipeline LRU
 * logic in portable C so host harness A/B proves the surface. No pixels.
 * On Apple the .mm replaces this TU (never link both). */
#include "metal_backend.h"
#include <stdlib.h>
#include <string.h>
#include <stdio.h>
#include <pthread.h>

#define MAX_RES 16384
typedef struct { Ac4MetalHandle h; int kind; /*0 buf 1 tex 2 view 3 shader 4 layout 5 state 6 swap*/
    uint32_t bytes, format, stage, fnv; void *backing; uint32_t map_off;
    Ac4MetalHandle resource; /* view -> resource (phase 29 key recording) */
    int view_kind; /* phase 40: 0 SRV 1 UAV 2 RTV 3 DSV */
    int astc_uploaded; /* phase 40: texture consumed validated ASTC
                        * subs (phase 39); placeholder != uploaded */
    uint32_t dxgi_format; /* texture guest DXGI (phase 40 family check) */
    int state_kind; uint32_t words[18]; uint32_t nwords;
    float min_lod; /* round16 truthful MinLOD store */ } Res;
static Res res[MAX_RES]; static int nres;
static Ac4MetalConfig cfg; static int inited;
static Ac4MetalStats st;
static pthread_mutex_t lock=PTHREAD_MUTEX_INITIALIZER;
/* CB ring */
static uint8_t *ring; static size_t ring_size, ring_head; static int ring_seg;
/* pipeline LRU */
#define MAX_PIPE 4096
static uint64_t pipe_keys[MAX_PIPE]; static uint32_t pipe_age[MAX_PIPE];
static uint32_t npipe, pipe_clock, pipe_evict;
/* per-context bound shaders (small table) */
#define MAX_CTX 64
static struct { Ac4MetalHandle ctx; Ac4MetalHandle sh[6];
    Ac4MetalHandle layout, rtv[8], dsv, blend, depth, raster;
    uint32_t nrtv; int deferred;
    uint64_t pend_draws, pend_indexed, pend_dispatch; } ctxs[MAX_CTX];
/* Phase 58: finished deferred lists (counts only, recording backend) */
static struct { Ac4MetalHandle list; uint64_t draws, indexed, dispatch; }
    lists58[256];
/* Distinct touched pipeline keys (phase 29), insertion order. */
#define MAX_REC_KEYS 8192
static Ac4PipelineKey rec_keys[MAX_REC_KEYS]; static uint32_t nrec_keys;
static Ac4MetalHandle swapchain_h59; /* phase59 fallback attachment */
static int background60; /* phase60 lifecycle */

static Res*find_res(Ac4MetalHandle h){
    for(int i=0;i<nres;i++) if(res[i].h==h) return &res[i]; return NULL; }
static Res*new_res(Ac4MetalHandle h,int kind){
    Res*r=find_res(h); if(r){ r->kind=kind;
        /* handle reuse: never inherit phase-40 upload/view state */
        r->astc_uploaded=0; r->dxgi_format=0; r->view_kind=0;
        r->resource=0; return r; }
    if(nres>=MAX_RES) return NULL;
    r=&res[nres++]; memset(r,0,sizeof*r); r->h=h; r->kind=kind; return r; }

int ac4_metal_init(const Ac4MetalConfig*c){
    pthread_mutex_lock(&lock);
    if(inited){ pthread_mutex_unlock(&lock); return 0; }
    memset(&cfg,0,sizeof cfg);
    cfg.max_live_pipelines=512; cfg.texture_budget_mb=768; cfg.cb_ring_mb=32;
    if(c){ if(c->max_live_pipelines)cfg.max_live_pipelines=c->max_live_pipelines;
           if(c->texture_budget_mb)cfg.texture_budget_mb=c->texture_budget_mb;
           if(c->cb_ring_mb)cfg.cb_ring_mb=c->cb_ring_mb;
           cfg.archive_path=c->archive_path; cfg.msl_dir=c->msl_dir; }
    ring_size=(size_t)cfg.cb_ring_mb<<20; ring=malloc(ring_size);
    inited=ring?1:0;
    pthread_mutex_unlock(&lock);
    return inited?0:-1;
}
void ac4_metal_shutdown(void){ pthread_mutex_lock(&lock);
    for(int i=0;i<nres;i++) free(res[i].backing);
    nres=0; free(ring); ring=NULL; inited=0; npipe=0; nrec_keys=0;
    memset(ctxs,0,sizeof ctxs);
    pthread_mutex_unlock(&lock); }
int ac4_metal_is_apple(void){ return 0; }
void ac4_metal_set_drawable_source(void*layer){ (void)layer; }

void ac4_metal_create_swapchain(Ac4MetalHandle h,const Ac4SwapDesc*d){
    pthread_mutex_lock(&lock); if(!inited)ac4_metal_init(NULL);
    Res*r=new_res(h,6); if(r&&d){r->format=d->format;r->bytes=d->width*d->height*4;
        st.swap_w=d->width; st.swap_h=d->height;}
    swapchain_h59=h;
    st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_swapchain_resize(Ac4MetalHandle h,uint32_t w,uint32_t ht){
    pthread_mutex_lock(&lock); Res*r=find_res(h);
    if(r) r->bytes=w*ht*4; st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_swapchain_resize2(Ac4MetalHandle h,uint32_t w,uint32_t ht,
    uint32_t format,uint32_t buffer_count,uint32_t flags){
    (void)buffer_count;(void)flags; /* census at dispatcher */
    pthread_mutex_lock(&lock); Res*r=find_res(h);
    if(r){ r->bytes=w*ht*4; if(format) r->format=format; }
    st.swap_w=w; st.swap_h=ht;
    st.commands++; pthread_mutex_unlock(&lock); }
int ac4_metal_is_background(void){ return background60; }
void ac4_metal_note21(uint32_t kind,uint32_t n){
    pthread_mutex_lock(&lock);
    switch(kind){
    case AC4_NOTE21_SWAP_CREATE: st.swap_create++; break;
    case AC4_NOTE21_SWAP_ZERO: st.swap_create_zero++; break;
    case AC4_NOTE21_SWAP_MSAA: st.swap_create_msaa++; break;
    case AC4_NOTE21_SWAP_FLIP: st.swap_create_flip++; break;
    case AC4_NOTE21_SWAP_TEARING: st.swap_create_tearing++; break;
    case AC4_NOTE21_SWAP_MODESWITCH: st.swap_create_modeswitch++; break;
    case AC4_NOTE21_FMT_RGBA: st.swap_fmt_rgba++; break;
    case AC4_NOTE21_FMT_BGRA: st.swap_fmt_bgra++; break;
    case AC4_NOTE21_FMT_SRGB: st.swap_fmt_srgb++; break;
    case AC4_NOTE21_FMT_OTHER: st.swap_fmt_other++; break;
    case AC4_NOTE21_SYNC0: st.pres_sync0++; break;
    case AC4_NOTE21_SYNC1: st.pres_sync1++; break;
    case AC4_NOTE21_SYNC_GT1: st.pres_sync_gt1++; break;
    case AC4_NOTE21_SYNC_INVALID: st.pres_sync_invalid++; break;
    case AC4_NOTE21_FLAG_TEST: st.pres_flag_test++; break;
    case AC4_NOTE21_FLAG_DONOTWAIT: st.pres_flag_donotwait++; break;
    case AC4_NOTE21_FLAG_TEARING: st.pres_flag_tearing++; break;
    case AC4_NOTE21_FLAG_UNKNOWN: st.pres_flag_unknown++; break;
    case AC4_NOTE21_TEST_OCCLUDED: st.pres_test_occluded++; break;
    case AC4_NOTE21_TEARING_INVALID: st.pres_tearing_invalid++; break;
    case AC4_NOTE21_RESIZE: st.swap_resize++; break;
    case AC4_NOTE21_RESIZE_ZERO: st.swap_resize_zero++; break;
    case AC4_NOTE21_RESIZE_FMT: st.swap_resize_fmt++; break;
    case AC4_NOTE21_RESIZE_BUFCOUNT: st.swap_resize_bufcount++; break;
    case AC4_NOTE21_RESIZE_FLAGS: st.swap_resize_flags++; break;
    case AC4_NOTE21_RESIZE_TARGET: st.swap_resize_target++; break;
    case AC4_NOTE21_FS_SET: st.swap_fullscreen_set++; break;
    case AC4_NOTE21_FS_GET: st.swap_fullscreen_get++; break;
    case AC4_NOTE21_GETBUFFER: st.swap_getbuffer++; break;
    case AC4_NOTE21_GETBUFFER_BAD: st.swap_getbuffer_bad++; break;
    case AC4_NOTE21_FRAMESTATS: st.swap_framestats++; break;
    case AC4_NOTE21_CONTAINING: st.swap_containing++; break;
    case AC4_NOTE21_MODE_LIST: st.output_mode_list++; break;
    case AC4_NOTE21_MODE_CAP: st.output_mode_cap++; break;
    case AC4_NOTE21_CLOSEST: st.output_closest++; break;
    case AC4_NOTE21_ASSOC_SET: st.factory_assoc_set++; break;
    case AC4_NOTE21_ASSOC_GET: st.factory_assoc_get++; break;
    case AC4_NOTE21_ISCURRENT: st.factory_iscurrent++; break;
    case AC4_NOTE21_LATENCY_SET: st.latency_set++; break;
    case AC4_NOTE21_LATENCY_GET: st.latency_get++; break;
    case AC4_NOTE21_OFFER: st.offer_calls++; break;
    case AC4_NOTE21_RECLAIM: st.reclaim_calls++; break;
    case AC4_NOTE21_SINGLETON: st.dxgi_singleton_reuse++; break;
    case AC4_NOTE21_DXGI_OTHER: st.dxgi_other++; break;
    case AC4_NOTE21_LATENCY_VALUE: st.latency_value=n; break;
    default: break; }
    pthread_mutex_unlock(&lock); }
void ac4_metal_alias_resource(Ac4MetalHandle alias,Ac4MetalHandle target){
    pthread_mutex_lock(&lock); if(!inited)ac4_metal_init(NULL);
    Res*t=find_res(target);
    if(t&&alias&&alias!=target){ Res*r=new_res(alias,2);
        if(r){ r->resource=target; r->view_kind=4; r->format=t->format; } }
    st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_alias_context(Ac4MetalHandle alias,Ac4MetalHandle target){
    (void)alias;(void)target; pthread_mutex_lock(&lock);
    st.commands++; pthread_mutex_unlock(&lock); }
static int ctx_idx(Ac4MetalHandle ctx);
void ac4_metal_ctx_set_deferred(Ac4MetalHandle ctx,int deferred){
    pthread_mutex_lock(&lock); ctxs[ctx_idx(ctx)].deferred=deferred;
    st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_note20(uint32_t kind,uint32_t n){
    pthread_mutex_lock(&lock);
    switch(kind){
    case AC4_NOTE20_COM_DEV: st.com_dev_addref++; break;
    case AC4_NOTE20_COM_CTX: st.com_ctx_addref++; break;
    case AC4_NOTE20_Q_CREATE:
        switch(ac4_metal_query_bucket(n)){
        case 0: st.q_create_event++; break;
        case 1: st.q_create_occ++; break;
        case 2: st.q_create_ts++; break;
        case 3: st.q_create_disjoint++; break;
        case 4: st.q_create_pipe++; break;
        case 5: st.q_create_pred++; break;
        default: st.q_create_other++; break; } break;
    case AC4_NOTE20_Q_BEGIN: st.q_begin++; break;
    case AC4_NOTE20_Q_END: st.q_end++; break;
    case AC4_NOTE20_Q_GETDATA: st.q_getdata++; break;
    case AC4_NOTE20_Q_NOTREADY: st.q_getdata_notready++; break;
    case AC4_NOTE20_Q_NOFLUSH: st.q_getdata_noflush++; break;
    case AC4_NOTE20_Q_DATASIZE: st.q_datasize++; break;
    case AC4_NOTE20_FENCE_ENQ: st.fence_enqueue++; break;
    case AC4_NOTE20_FENCE_SIG: st.fence_signaled++; break;
    case AC4_NOTE20_FENCE_INV: st.fence_invalid++; break;
    case AC4_NOTE20_WAIT_VBLANK: st.wait_vblank++; break;
    default: break; }
    pthread_mutex_unlock(&lock); }
void ac4_metal_set_background(int background){
    pthread_mutex_lock(&lock); background60=background?1:0;
    pthread_mutex_unlock(&lock); }
void ac4_metal_present(Ac4MetalHandle h,uint32_t sync){
    ac4_metal_present_ex(h,sync,0); }
void ac4_metal_present_ex(Ac4MetalHandle h,uint32_t sync,uint32_t flags){
    (void)sync;(void)flags; pthread_mutex_lock(&lock);
    if(h&&find_res(h))swapchain_h59=h;
    st.presents++;
    if(background60) st.background_presents++;
    else st.present_blits++;
    ring_seg=(ring_seg+1)%3; ring_head=(size_t)ring_seg*(ring_size/3);
    pthread_mutex_unlock(&lock); }

void ac4_metal_create_buffer(Ac4MetalHandle h,const Ac4BufferDesc*d,
                             const void*init,size_t n){
    pthread_mutex_lock(&lock); if(!inited)ac4_metal_init(NULL);
    Res*r=new_res(h,0);
    if(r&&d){ r->bytes=d->byte_width; free(r->backing);
        r->backing=malloc(d->byte_width?d->byte_width:16);
        if(r->backing&&init&&n) memcpy(r->backing,init,
            n<d->byte_width?n:d->byte_width); }
    st.buffers++; st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_create_texture2d_subs(Ac4MetalHandle h,const Ac4Tex2DDesc*d,
    const Ac4TexSubInit*subs,uint32_t nsubs){
    pthread_mutex_lock(&lock); if(!inited)ac4_metal_init(NULL);
    Res*r=new_res(h,1); int astc=0;
    if(d){ /* round18 BC/format census parity */
        switch(ac4_metal_bc_family(d->format)){
        case 1: st.bc1_creates++; break;
        case 2: st.bc2_creates++; break;
        case 3: st.bc3_creates++; break;
        case 4: st.bc4_creates++; break;
        case 5: st.bc5_creates++; break;
        case 6: st.bc6_creates++; break;
        case 7: st.bc7_creates++; break;
        default: break; }
        if(ac4_metal_dxgi_is_bc_typeless(d->format))
            st.bc_typeless_creates++;
        if(d->format==72||d->format==75||d->format==78||
           d->format==99) st.srgb_bc_creates++;
        if(d->misc&0x1) st.tex_genmips_misc++;
        if(d->misc&0x80) st.tex_res_clamp_misc++;
        if((d->misc&0x4)&&d->array_size>=6) st.tex_cube_creates++;
        { uint32_t m=ac4_metal_format_map(d->format,NULL),blk=0;
          if(!m) st.unknown_fmt_creates++;
          if(ac4_metal_astc_block_for_format(m,&blk,NULL)){
              if(blk==4) st.astc_block4_creates++;
              else if(blk==6) st.astc_block6_creates++; } } }
    if(r&&d){ r->format=ac4_metal_format_map(d->format,&astc);
        r->dxgi_format=d->format; r->astc_uploaded=0;
        r->bytes=d->width*d->height*4;
        if(d->astc_mtl_format_override){
            /* Phase 39 real ASTC: validate exact tight subs before
             * counting consumption. Valid: not a placeholder,
             * upload textures/subs/bytes counted. Invalid/unknown
             * override id: reject + placeholder, subs NOT consumed
             * as ASTC (tex_init forwarding count below still
             * records what the caller handed us). */
            uint32_t mips=d->mip_levels?d->mip_levels:1;
            uint32_t slices=d->array_size?d->array_size:1;
            uint64_t bytes=0;
            if(ac4_metal_astc_validate_subs(
                   d->astc_mtl_format_override,d->width,d->height,
                   mips,slices,subs,nsubs,&bytes)){
                r->format=d->astc_mtl_format_override; astc=0;
                r->astc_uploaded=1; /* phase 40 view-override gate */
                r->bytes=(uint32_t)bytes;
                st.astc_upload_textures++;
                st.astc_upload_subs+=nsubs;
                st.astc_upload_bytes+=bytes;
            } else {
                st.astc_upload_rejects++; astc=1;
                fprintf(stderr,"[metal] astc override reject h=0x%x "
                        "fmt=%u override=%u %ux%u mips=%u slices=%u "
                        "nsubs=%u (placeholder fallback)\n",
                        h,d->format,d->astc_mtl_format_override,
                        d->width,d->height,mips,slices,nsubs);
            }
        }
        if(astc) st.astc_placeholders++; }
    /* Recording backend: validate + count every subresource init so the
     * A/B guard proves mip-chain forwarding; no pixels on Linux. */
    for(uint32_t i=0;i<nsubs;i++) if(subs&&subs[i].data&&subs[i].bytes){
        st.tex_init_subs++; st.tex_init_bytes+=subs[i].bytes; }
    st.textures++; st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_create_texture2d(Ac4MetalHandle h,const Ac4Tex2DDesc*d,
    const void*init,size_t n,uint32_t pitch){
    Ac4TexSubInit s0={init,n,pitch,0};
    ac4_metal_create_texture2d_subs(h,d,init?&s0:NULL,init?1:0); }
void ac4_metal_create_view(Ac4MetalHandle h,Ac4MetalHandle resource,
                           const Ac4ViewDesc*d,int kind){
    pthread_mutex_lock(&lock);
    /* Phase 40: resolve against the resource BEFORE new_res(h)
     * (h==resource would reset its upload state). Override only
     * for a texture that consumed validated ASTC subs; every
     * other outcome is the exact prior BC-mapped/inherit format.
     * Default/dry-run: no uploaded textures, override never set
     * by the caller, all new counters stay zero. */
    Res*o=find_res(resource);
    int uploaded=(o&&o->kind==1&&o->astc_uploaded)?1:0;
    uint32_t resolved=0;
    int outcome=ac4_metal_astc_resolve_view_format(
        d?d->format:0,d?d->astc_mtl_format_override:0,kind,
        uploaded,o?o->format:0,o?o->dxgi_format:0,&resolved);
    if(outcome==AC4_VIEW_FMT_OVERRIDE){ st.astc_view_overrides++;
        if(kind==0)st.astc_view_override_srv++;
        else if(kind==1)st.astc_view_override_uav++;
        else if(kind==2)st.astc_view_override_rtv++;
        else if(kind==3)st.astc_view_override_dsv++; }
    else if(outcome==AC4_VIEW_FMT_REJECT){
        st.astc_view_override_rejects++;
        fprintf(stderr,"[metal] astc view override reject h=0x%x "
                "resource=0x%x kind=%d view_fmt=%u override=%u "
                "uploaded=%d res_mtl=%u res_dxgi=%u "
                "(prior format fallback)\n",h,resource,kind,
                d?d->format:0,d?d->astc_mtl_format_override:0,
                uploaded,o?o->format:0,o?o->dxgi_format:0); }
    else if(outcome==AC4_VIEW_FMT_FALLBACK) st.astc_view_fallback++;
    if(outcome==AC4_VIEW_FMT_OVERRIDE&&
       ac4_metal_astc_is_srgb(resolved)) st.astc_srgb_views++;
    Res*r=new_res(h,2); if(r){ r->resource=resource;
        r->view_kind=kind; r->format=resolved; }
    st.views++; st.commands++; pthread_mutex_unlock(&lock); }
uint32_t ac4_metal_view_mtl_format(Ac4MetalHandle h){
    pthread_mutex_lock(&lock); Res*r=find_res(h);
    uint32_t f=(r&&r->kind==2)?r->format:0;
    pthread_mutex_unlock(&lock); return f; }
void ac4_metal_create_shader(Ac4MetalHandle h,int stage,uint32_t fnv,uint32_t bytes){
    (void)bytes; pthread_mutex_lock(&lock);
    Res*r=new_res(h,3); if(r){r->stage=(uint32_t)stage;r->fnv=fnv;}
    if(stage==AC4_STAGE_PS&&ac4_metal_is_big_ps(fnv))
        st.shadow_ps_creates++; /* round5 */
    st.shaders++; st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_create_input_layout(Ac4MetalHandle h,uint32_t n,uint32_t fnv){
    (void)n; pthread_mutex_lock(&lock);
    Res*r=new_res(h,4); if(r)r->fnv=fnv; st.commands++;
    pthread_mutex_unlock(&lock); }
void ac4_metal_create_input_layout_elems(Ac4MetalHandle h,
    const Ac4InputElem*elems,uint32_t n,uint32_t fnv){
    /* Round19 layout census parity (append resolved on
     * a bounded copy; portable stores no elements). */
    Ac4InputElem tmp[31]; uint32_t m=n<31?n:31;
    if(elems&&m) memcpy(tmp,elems,m*sizeof tmp[0]);
    pthread_mutex_lock(&lock);
    st.layout_creates++; st.layout_elems+=n;
    if(n>31) st.layout_elem_gt31++;
    st.layout_append+=ac4_metal_resolve_append(tmp,m);
    { int seen[16]; for(int i=0;i<16;i++) seen[i]=-1;
      int mixed=0;
      for(uint32_t i=0;i<m;i++){
        int fc=ac4_metal_vertex_format_class(tmp[i].format);
        if(fc==1) st.layout_approx_fmt++;
        else if(fc==2) st.layout_unknown_fmt++;
        if(tmp[i].slot>=16) st.layout_slot_ge16++;
        if(tmp[i].slot_class==1){ st.layout_inst_elems++;
            if(tmp[i].step_rate>1) st.layout_step_gt1++; }
        if(tmp[i].slot<16){ int cls=tmp[i].slot_class==1;
            if(seen[tmp[i].slot]>=0&&seen[tmp[i].slot]!=cls)
                mixed=1;
            seen[tmp[i].slot]=cls; } }
      if(mixed) st.layout_mixed_class++; }
    pthread_mutex_unlock(&lock);
    ac4_metal_create_input_layout(h,n,fnv); }
void ac4_metal_create_texture1d(Ac4MetalHandle h,const Ac4Tex2DDesc*d){
    pthread_mutex_lock(&lock); st.tex1d_creates++;
    pthread_mutex_unlock(&lock);
    if(d) ac4_metal_create_texture2d_subs(h,d,NULL,0); }
void ac4_metal_create_texture3d(Ac4MetalHandle h,const Ac4Tex2DDesc*d){
    pthread_mutex_lock(&lock); st.tex3d_creates++;
    pthread_mutex_unlock(&lock);
    if(d) ac4_metal_create_texture2d_subs(h,d,NULL,0); }
void ac4_metal_create_state(Ac4MetalHandle h,int kind,const uint32_t*w,uint32_t n){
    pthread_mutex_lock(&lock);
    if(kind==1||kind==3){ /* round20 state-cache parity:
        * exact kind+words match against live states */
        int hit=0; uint32_t nw=n<18?n:18;
        for(int i=0;i<nres&&!hit;i++){ Res*q=&res[i];
            if(!q->h||q->h==h||q->kind!=5||q->state_kind!=kind||
               q->nwords!=nw) continue;
            hit=1; for(uint32_t j=0;j<nw;j++)
                if(q->words[j]!=(w?w[j]:0)){ hit=0; break; } }
        if(hit) st.state_cache_hit++;
        else { st.state_cache_miss++; st.state_cache_distinct++; } }
    Res*r=new_res(h,5); uint32_t fnv=2166136261u;
    for(uint32_t i=0;i<n;i++){fnv^=w?w[i]:0;fnv*=16777619u;}
    if(r){ r->fnv=fnv; r->state_kind=kind; r->nwords=n<18?n:18;
        for(uint32_t i=0;i<r->nwords;i++) r->words[i]=w?w[i]:0; }
    if(kind==3&&w&&n>=6){ /* round18 sampler census parity */
        uint32_t filter=w[0]; float bias; uint32_t bu=w[4];
        memcpy(&bias,&bu,4);
        if(ac4_metal_lod_bias_nonzero(bias)){
            st.sampler_lod_bias++;
            if(bias<0) st.sampler_bias_neg++;
            else st.sampler_bias_pos++; }
        if(w[5]>1) st.sampler_aniso++;
        if(ac4_metal_sampler_is_comparison(filter))
            st.sampler_cmp_create++;
        if(filter&0x40u) st.sampler_aniso_true++;
        else if(w[5]>1) st.sampler_aniso_suppressed++;
        if(ac4_metal_sampler_is_minmax(filter))
            st.sampler_minmax++; }
    { uint32_t m19=ac4_metal_state19_mask(kind,w,n); /* round19 */
      if(kind==0){ if(m19&1)st.blend_a2c++;
          if(m19&2)st.blend_indep++;
          if(m19&4)st.blend_dual_src++; }
      else if(kind==1){ if(m19&1)st.depth_stencil_on++; }
      else if(kind==2){ if(m19&1)st.raster_depthclip_off++;
          if(m19&2)st.raster_wireframe++;
          if(m19&4)st.raster_cull_none++;
          if(m19&8)st.raster_scissor++;
          if(m19&16)st.raster_msaa_line++; } }
    st.states++; st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_release(Ac4MetalHandle h){ pthread_mutex_lock(&lock);
    Res*r=find_res(h); if(r){ free(r->backing); r->backing=NULL; r->h=0;
        st.destroys++; } /* round7 */
    pthread_mutex_unlock(&lock); }

static int ctx_idx(Ac4MetalHandle ctx){
    for(int i=0;i<MAX_CTX;i++) if(ctxs[i].ctx==ctx) return i;
    for(int i=0;i<MAX_CTX;i++) if(!ctxs[i].ctx){ctxs[i].ctx=ctx;return i;}
    return 0; }
void ac4_metal_ctx_set_shader(Ac4MetalHandle ctx,int stage,Ac4MetalHandle sh){
    pthread_mutex_lock(&lock);
    if(stage>=0&&stage<6) ctxs[ctx_idx(ctx)].sh[stage]=sh;
    st.commands++; pthread_mutex_unlock(&lock); }
#define SETTER(name) void name(Ac4MetalHandle ctx,int stage,uint32_t slot,\
    const Ac4MetalHandle*a,uint32_t n){(void)ctx;(void)stage;(void)slot;\
    (void)a;(void)n;pthread_mutex_lock(&lock);st.commands++;\
    pthread_mutex_unlock(&lock);}
SETTER(ac4_metal_ctx_set_cbuffers)
SETTER(ac4_metal_ctx_set_srvs)
SETTER(ac4_metal_ctx_set_samplers)
void ac4_metal_ctx_set_uavs(Ac4MetalHandle ctx,uint32_t slot,
    const Ac4MetalHandle*a,uint32_t n){(void)ctx;(void)slot;(void)a;(void)n;
    pthread_mutex_lock(&lock);st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_note_uav_init_counts(Ac4MetalHandle ctx,
    uint32_t nonneg){(void)ctx;pthread_mutex_lock(&lock);
    st.cs_uav_init_counts+=nonneg;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_input_layout(Ac4MetalHandle ctx,Ac4MetalHandle l){
    pthread_mutex_lock(&lock);ctxs[ctx_idx(ctx)].layout=l;st.commands++;
    pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_vertex_buffers(Ac4MetalHandle ctx,uint32_t slot,
    const Ac4MetalHandle*b,const uint32_t*s,const uint32_t*o,uint32_t n){
    (void)ctx;(void)slot;(void)b;(void)s;(void)o;(void)n;
    pthread_mutex_lock(&lock);st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_index_buffer(Ac4MetalHandle ctx,Ac4MetalHandle b,
    uint32_t f,uint32_t o){(void)ctx;(void)b;(void)f;(void)o;
    pthread_mutex_lock(&lock);st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_topology(Ac4MetalHandle ctx,uint32_t t){(void)ctx;(void)t;
    pthread_mutex_lock(&lock);st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_render_targets(Ac4MetalHandle ctx,
    const Ac4MetalHandle*r,uint32_t n,Ac4MetalHandle d){
    pthread_mutex_lock(&lock);int i=ctx_idx(ctx);
    ctxs[i].nrtv=n<8?n:8; ctxs[i].dsv=d;
    for(uint32_t j=0;j<8;j++) ctxs[i].rtv[j]=(r&&j<n)?r[j]:0;
    st.commands++; pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_blend(Ac4MetalHandle ctx,Ac4MetalHandle s,
    const float f[4],uint32_t m){(void)f;(void)m;
    pthread_mutex_lock(&lock);ctxs[ctx_idx(ctx)].blend=s;st.commands++;
    pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_depth_state(Ac4MetalHandle ctx,Ac4MetalHandle s,
    uint32_t r){(void)r;pthread_mutex_lock(&lock);
    ctxs[ctx_idx(ctx)].depth=s;st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_rasterizer(Ac4MetalHandle ctx,Ac4MetalHandle s){
    pthread_mutex_lock(&lock);ctxs[ctx_idx(ctx)].raster=s;st.commands++;
    pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_viewports(Ac4MetalHandle ctx,const float*v,uint32_t n){
    (void)ctx;(void)v;(void)n;pthread_mutex_lock(&lock);st.commands++;
    pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_set_scissors(Ac4MetalHandle ctx,const int32_t*r,uint32_t n){
    (void)ctx;(void)r;(void)n;pthread_mutex_lock(&lock);st.commands++;
    pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_clear_rtv(Ac4MetalHandle ctx,Ac4MetalHandle r,const float c[4]){
    (void)ctx;(void)c;pthread_mutex_lock(&lock);
    if((!r||!find_res(r))&&swapchain_h59&&find_res(swapchain_h59))
        st.fallback_rt_clears++;
    st.commands++;
    pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_clear_dsv(Ac4MetalHandle ctx,Ac4MetalHandle d,uint32_t f,
    float dep,uint32_t s){(void)ctx;(void)d;(void)f;(void)dep;(void)s;
    pthread_mutex_lock(&lock);st.commands++;pthread_mutex_unlock(&lock);}

static int ctx_fallback_rt(Ac4MetalHandle ctx);
static int gs_hs_ds_bound(Ac4MetalHandle ctx){
    int i=ctx_idx(ctx);
    return ctxs[i].sh[AC4_STAGE_GS]||ctxs[i].sh[AC4_STAGE_HS]
        ||ctxs[i].sh[AC4_STAGE_DS]; }
static uint32_t hash_words29(const uint32_t*w,uint32_t n,uint32_t seed){
    uint32_t h=seed; /* mirrors Apple hash_words exactly */
    for(uint32_t i=0;i<n;i++){h^=w[i];h*=16777619u;h^=h>>13;}
    return h?h:1; }
static uint32_t view_mtl_format(Ac4MetalHandle h){
    Res*r=find_res(h); if(!r) return 0;
    if(r->kind==2){ Res*o=find_res(r->resource); if(!o) return 0;
        if(o->kind==2) return r->format?r->format:view_mtl_format(r->resource);
        return r->format?r->format:o->format; }
    return r->format; }
static void touch_pipeline(Ac4MetalHandle ctx,int is_compute){
    int i=ctx_idx(ctx); Ac4PipelineKey k; memset(&k,0,sizeof k);
    Res*vs=find_res(ctxs[i].sh[AC4_STAGE_VS]);
    Res*ps=find_res(ctxs[i].sh[AC4_STAGE_PS]);
    Res*cs=find_res(ctxs[i].sh[AC4_STAGE_CS]);
    k.vs_fnv=vs?vs->fnv:0; k.ps_fnv=ps?ps->fnv:0; k.cs_fnv=cs?cs->fnv:0;
    if(!k.vs_fnv&&!k.ps_fnv&&!k.cs_fnv) return;
    /* Full key, same construction as Apple pipeline_for_ctx (phase 29):
     * compute keys are cs-only there, so only fill render fields when
     * a vertex shader is bound. */
    if(is_compute){ k.vs_fnv=0; k.ps_fnv=0; } /* Apple compute key: cs only */
    else if(k.vs_fnv){
        k.cs_fnv=0; /* Apple render key carries no CS (phase 29 parity) */
        Res*layout=find_res(ctxs[i].layout);
        k.layout_fnv=layout?layout->fnv:0;
        for(uint32_t j=0;j<ctxs[i].nrtv&&j<8;j++)
            k.rt_formats[j]=view_mtl_format(ctxs[i].rtv[j]);
        if(ctx_fallback_rt(ctx))
            k.rt_formats[0]=view_mtl_format(swapchain_h59);
        if(ctxs[i].dsv) k.ds_format=view_mtl_format(ctxs[i].dsv);
        Res*blend=find_res(ctxs[i].blend);
        uint32_t wh=0;
        if(blend) wh=hash_words29(blend->words,blend->nwords,wh^0xB1);
        /* phase74 parity: depth/raster are not pipeline-descriptor
         * inputs; hashing them minted duplicate pipelines. */
        k.state_fnv=wh;
    }
    { int dup=0; for(uint32_t j=0;j<nrec_keys;j++)
          if(!memcmp(&rec_keys[j],&k,sizeof k)){dup=1;break;}
      if(!dup&&nrec_keys<MAX_REC_KEYS) rec_keys[nrec_keys++]=k; }
    uint64_t h=ac4_metal_pipeline_key_hash(&k); pipe_clock++;
    for(uint32_t j=0;j<npipe;j++) if(pipe_keys[j]==h){pipe_age[j]=pipe_clock;return;}
    if(npipe>=cfg.max_live_pipelines&&npipe){
        uint32_t old=0; for(uint32_t j=1;j<npipe;j++)
            if(pipe_age[j]<pipe_age[old]) old=j;
        pipe_keys[old]=h; pipe_age[old]=pipe_clock; pipe_evict++; return; }
    if(npipe<MAX_PIPE){ pipe_keys[npipe]=h; pipe_age[npipe]=pipe_clock; npipe++; }
}
static int ctx_fallback_rt(Ac4MetalHandle ctx){
    int i=ctx_idx(ctx);
    for(uint32_t j=0;j<ctxs[i].nrtv&&j<8;j++)
        if(ctxs[i].rtv[j]&&find_res(ctxs[i].rtv[j]))return 0;
    if(ctxs[i].dsv&&find_res(ctxs[i].dsv))return 0;
    return swapchain_h59&&find_res(swapchain_h59)?1:0; }
void ac4_metal_ctx_draw(Ac4MetalHandle ctx,uint32_t v,uint32_t s){
    (void)v;(void)s;pthread_mutex_lock(&lock); st.draw_attempts++;
    if(ctx_fallback_rt(ctx)&&!ctxs[ctx_idx(ctx)].deferred)st.fallback_rt_draws++;
    int gs=gs_hs_ds_bound(ctx);
    if(gs) st.skipped_gs_hs_ds++; /* phase74: fallback draw, not skip */
    touch_pipeline(ctx,0);
    int i=ctx_idx(ctx);
    if(ctxs[i].deferred){ ctxs[i].pend_draws++; st.deferred_recorded++; }
    else st.draws++;
    st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_draw_indexed(Ac4MetalHandle ctx,uint32_t n,uint32_t s,int32_t b){
    (void)n;(void)s;(void)b;pthread_mutex_lock(&lock); st.indexed_attempts++;
    if(ctx_fallback_rt(ctx)&&!ctxs[ctx_idx(ctx)].deferred)st.fallback_rt_draws++;
    int gs=gs_hs_ds_bound(ctx);
    if(gs) st.skipped_gs_hs_ds++; /* phase74: fallback draw, not skip */
    touch_pipeline(ctx,0);
    int i=ctx_idx(ctx);
    if(ctxs[i].deferred){ ctxs[i].pend_indexed++; st.deferred_recorded++; }
    else st.draw_indexed++;
    st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_draw_instanced(Ac4MetalHandle ctx,uint32_t v,uint32_t i,
    uint32_t s,uint32_t si){(void)i;(void)si;ac4_metal_ctx_draw(ctx,v,s);}
void ac4_metal_ctx_draw_indexed_instanced(Ac4MetalHandle ctx,uint32_t n,
    uint32_t i,uint32_t s,int32_t b,uint32_t si){(void)i;(void)si;
    ac4_metal_ctx_draw_indexed(ctx,n,s,b);}
void ac4_metal_ctx_dispatch(Ac4MetalHandle ctx,uint32_t x,uint32_t y,uint32_t z){
    (void)x;(void)y;(void)z;pthread_mutex_lock(&lock);
    st.dispatch_attempts++; touch_pipeline(ctx,1);
    int i=ctx_idx(ctx);
    if(ctxs[i].deferred){ ctxs[i].pend_dispatch++; st.deferred_recorded++; }
    else st.dispatches++;
    st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_copy_resource(Ac4MetalHandle ctx,Ac4MetalHandle d,
    Ac4MetalHandle s){(void)ctx;(void)d;(void)s;pthread_mutex_lock(&lock);
    st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_copy_subresource_region(Ac4MetalHandle ctx,
    Ac4MetalHandle d,uint32_t ds,uint32_t x,uint32_t y,uint32_t z,
    Ac4MetalHandle s,uint32_t ss,const uint32_t box[6]){
    (void)ctx;(void)d;(void)ds;(void)x;(void)y;(void)z;(void)s;(void)ss;
    (void)box; pthread_mutex_lock(&lock);
    st.copy_regions++; st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_ctx_resolve_subresource(Ac4MetalHandle ctx,Ac4MetalHandle d,
    uint32_t ds,Ac4MetalHandle s,uint32_t ss,uint32_t f){
    (void)ctx;(void)d;(void)ds;(void)s;(void)ss;(void)f;
    pthread_mutex_lock(&lock); st.resolves++; st.commands++;
    pthread_mutex_unlock(&lock); }
void ac4_metal_ctx_generate_mips(Ac4MetalHandle ctx,Ac4MetalHandle srv){
    (void)ctx; pthread_mutex_lock(&lock); st.genmips_calls++;
    { Res*r=find_res(srv); uint32_t fmt=0;
      if(r){ fmt=r->format;
          if(r->kind==2){ Res*o=find_res(r->resource);
              if(o&&!fmt) fmt=o->format; } }
      if(!r||ac4_metal_astc_is_any(fmt)||
         ac4_metal_mtl_is_integer(fmt)||
         fmt==AC4_MTL_DEPTH32_FLOAT||
         fmt==AC4_MTL_DEPTH24_STENCIL8||
         fmt==AC4_MTL_DEPTH16_UNORM) st.genmips_skip++;
      else { st.genmips_encoded++;
          if(fmt==AC4_MTL_RGBA8_UNORM_SRGB||
             fmt==AC4_MTL_BGRA8_UNORM_SRGB) st.genmips_srgb++; } }
    st.commands++; pthread_mutex_unlock(&lock); }
/* Round16: MinLOD stored per resource, read back truthfully;
 * unforwarded draw/dispatch classes counted only. */
void ac4_metal_ctx_set_resource_min_lod(Ac4MetalHandle ctx,
    Ac4MetalHandle res,float min_lod){ (void)ctx;
    pthread_mutex_lock(&lock); Res*r=find_res(res);
    if(r) r->min_lod=min_lod;
    st.minlod_set++;
    if(ac4_metal_minlod_nonzero(min_lod)) st.minlod_nonzero++;
    st.commands++; pthread_mutex_unlock(&lock); }
float ac4_metal_ctx_get_resource_min_lod(Ac4MetalHandle ctx,
    Ac4MetalHandle res){ (void)ctx;
    pthread_mutex_lock(&lock); Res*r=find_res(res);
    float v=r?r->min_lod:0.0f; st.minlod_get++;
    pthread_mutex_unlock(&lock); return v; }
void ac4_metal_ctx_note_unforwarded(Ac4MetalHandle ctx,uint32_t kind){
    (void)ctx; pthread_mutex_lock(&lock);
    switch(kind){
    case AC4_UNFWD_DRAW_AUTO: st.unfwd_draw_auto++; break;
    case AC4_UNFWD_DRAW_INDIRECT: st.unfwd_draw_indirect++; break;
    case AC4_UNFWD_DISPATCH_INDIRECT:
        st.unfwd_dispatch_indirect++; break;
    case AC4_UNFWD_SO_TARGETS: st.unfwd_so_targets++; break;
    case AC4_UNFWD_COPY_STRUCTURE_COUNT:
        st.unfwd_copy_structure++; break;
    case AC4_UNFWD_SET_PREDICATION: st.unfwd_predication++; break;
    default: break; }
    st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_ctx_clear_uav(Ac4MetalHandle ctx,Ac4MetalHandle u,
    const uint32_t v[4],int isf){ (void)ctx;(void)u;(void)v;(void)isf;
    pthread_mutex_lock(&lock); st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_ctx_set_render_targets_uavs(Ac4MetalHandle ctx,
    const Ac4MetalHandle*r,uint32_t n,Ac4MetalHandle d,uint32_t us,
    const Ac4MetalHandle*u,uint32_t nu){
    (void)us;(void)u;(void)nu;
    ac4_metal_ctx_set_render_targets(ctx,r,n,d); }
void ac4_metal_ctx_clear_state(Ac4MetalHandle ctx){
    pthread_mutex_lock(&lock); int i=ctx_idx(ctx);
    memset(ctxs[i].sh,0,sizeof ctxs[i].sh);
    ctxs[i].layout=ctxs[i].dsv=ctxs[i].blend=ctxs[i].depth=ctxs[i].raster=0;
    ctxs[i].nrtv=0; memset(ctxs[i].rtv,0,sizeof ctxs[i].rtv);
    st.commands++; pthread_mutex_unlock(&lock); }
void ac4_metal_ctx_update_subresource(Ac4MetalHandle ctx,Ac4MetalHandle d,
    uint32_t sub,const void*data,size_t n,uint32_t pitch){(void)ctx;(void)sub;
    (void)pitch;pthread_mutex_lock(&lock);Res*r=find_res(d);
    if(r&&r->backing&&data)memcpy(r->backing,data,n<r->bytes?n:r->bytes);
    st.commands++;pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_flush(Ac4MetalHandle ctx){(void)ctx;
    pthread_mutex_lock(&lock);st.flush_calls++;st.commands++;
    pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_finish_command_list(Ac4MetalHandle ctx,Ac4MetalHandle l){
    pthread_mutex_lock(&lock); int i=ctx_idx(ctx);
    st.def_finish++;
    if(!ctxs[i].deferred) st.def_finish_immediate++;
    if(!ctxs[i].pend_draws&&!ctxs[i].pend_indexed&&
       !ctxs[i].pend_dispatch) st.def_finish_empty++;
    for(int j=0;j<256;j++) if(!lists58[j].list||lists58[j].list==l){
        lists58[j].list=l; lists58[j].draws=ctxs[i].pend_draws;
        lists58[j].indexed=ctxs[i].pend_indexed;
        lists58[j].dispatch=ctxs[i].pend_dispatch; break; }
    ctxs[i].pend_draws=ctxs[i].pend_indexed=ctxs[i].pend_dispatch=0;
    memset(ctxs[i].sh,0,sizeof ctxs[i].sh); ctxs[i].nrtv=0; ctxs[i].dsv=0;
    st.commands++; pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_execute_command_list_restore(Ac4MetalHandle ctx,
    Ac4MetalHandle l,int restore){
    pthread_mutex_lock(&lock);
    if(restore) st.def_restore++;
    if(ctxs[ctx_idx(ctx)].deferred){
        st.def_execute_on_deferred++;
        st.commands++; pthread_mutex_unlock(&lock); return; }
    int found=0;
    for(int j=0;j<256;j++) if(lists58[j].list==l){
        st.draws+=lists58[j].draws; st.draw_indexed+=lists58[j].indexed;
        st.dispatches+=lists58[j].dispatch; st.deferred_executed++;
        st.def_replay_cmds+=lists58[j].draws+lists58[j].indexed+
            lists58[j].dispatch; found=1; break; }
    if(!found) st.def_execute_unknown++;
    st.commands++; pthread_mutex_unlock(&lock);}
void ac4_metal_ctx_execute_command_list(Ac4MetalHandle ctx,Ac4MetalHandle l){
    ac4_metal_ctx_execute_command_list_restore(ctx,l,0); }

void*ac4_metal_map(Ac4MetalHandle ctx,Ac4MetalHandle h,uint32_t sub,
    uint32_t type,uint32_t flags,uint32_t*pitch){
    pthread_mutex_lock(&lock); if(!inited)ac4_metal_init(NULL);
    { uint32_t fm=ac4_metal_map_flag_mask(flags); /* round20 */
      if(fm&1) st.map_do_not_wait++;
      if(fm&2) st.map_unknown_flags++;
      if(!ac4_metal_map_type_valid(type)) st.map_invalid_type++;
      if(ctxs[ctx_idx(ctx)].deferred){ st.map_deferred++;
          if(!ac4_metal_map_deferred_ok(type))
              st.map_deferred_badtype++; }
      Res*rr=find_res(h);
      if(rr&&rr->kind==0&&sub) st.map_buf_sub++;
      if(rr&&rr->kind==1&&sub) st.map_tex_slice++; }
    Res*r=find_res(h); void*p=NULL;
    if(pitch)*pitch=r?r->bytes:0;
    if(r&&r->kind==0&&ring){ /* CB ring: 256B align, wrap in segment */
        size_t seg=ring_size/3, base=(size_t)ring_seg*seg;
        size_t need=(r->bytes+255)&~(size_t)255; if(!need)need=256;
        if(ring_head<base||ring_head+need>base+seg) ring_head=base;
        r->map_off=(uint32_t)(ring_head-base); p=ring+ring_head;
        ring_head+=need; if(pitch)*pitch=r->bytes;
    } else if(r){ if(!r->backing)r->backing=malloc(r->bytes?r->bytes:16);
        p=r->backing; }
    st.maps++; pthread_mutex_unlock(&lock); return p; }
void ac4_metal_unmap(Ac4MetalHandle ctx,Ac4MetalHandle h,uint32_t sub){
    (void)ctx;(void)sub;pthread_mutex_lock(&lock);Res*r=find_res(h);
    if(r&&r->kind==0&&ring&&r->backing) /* ring -> backing for A/B checks */
        memcpy(r->backing,ring+(size_t)ring_seg*(ring_size/3)+r->map_off,
               r->bytes);
    st.unmaps++; pthread_mutex_unlock(&lock); }

void ac4_metal_unmap_data(Ac4MetalHandle ctx,Ac4MetalHandle h,uint32_t sub,
    const void*data,size_t n,uint32_t pitch){
    (void)pitch; pthread_mutex_lock(&lock); Res*r=find_res(h);
    if(r&&data&&n){ if(!r->backing) r->backing=malloc(r->bytes?r->bytes:16);
        if(r->backing) memcpy(r->backing,data,n<r->bytes?n:r->bytes); }
    pthread_mutex_unlock(&lock); ac4_metal_unmap(ctx,h,sub); }
size_t ac4_metal_readback_data(Ac4MetalHandle h,uint32_t sub,void*dst,
    size_t cap,uint32_t*pitch){ (void)sub; if(pitch)*pitch=0;
    pthread_mutex_lock(&lock); Res*r=find_res(h); size_t n=0;
    if(r&&r->backing&&dst){ n=cap<r->bytes?cap:r->bytes;
        memcpy(dst,r->backing,n); }
    pthread_mutex_unlock(&lock); return n; }
uint64_t ac4_metal_pipeline_key_hash(const Ac4PipelineKey*k){
    uint64_t h=1469598103934665603ull; const uint32_t*w=(const uint32_t*)k;
    for(size_t i=0;i<sizeof(*k)/4;i++){h^=w[i];h*=1099511628211ull;h^=h>>29;}
    return h?h:1; } /* round3: match Apple word-wise mix */
int ac4_metal_bake_pipelines(const Ac4PipelineKey*keys,uint32_t n,
    void(*progress)(float,void*),void*ctx){
    /* Recording backend: validate keys + progress; Apple writes archive.
     * Resumable sidecar handled by Apple impl (archive + count file). */
    for(uint32_t i=0;i<n;i++){ (void)ac4_metal_pipeline_key_hash(&keys[i]);
        if(progress&&(i%64==0||i+1==n)) progress((float)(i+1)/(float)n,ctx); }
    return 0; }
int ac4_metal_build_all_shaders(void(*progress)(float,void*),void*ctx){
    if(progress)progress(1.0f,ctx); return 0; }
void ac4_metal_note_shaders_built(uint32_t n){(void)n;}
int ac4_metal_build_whole_game(void(*progress)(float,void*),void*ctx){ if(progress)progress(1.0f,ctx); return 1; } /* phase115 portable stub */
int ac4_metal_reload_whole_game_resident(void(*progress)(float,void*),void*ctx){ if(progress)progress(1.0f,ctx); return 1; } /* phase118 portable stub */
uint32_t ac4_metal_recorded_pipeline_keys(Ac4PipelineKey*out,uint32_t max){
    pthread_mutex_lock(&lock);
    uint32_t n=nrec_keys<max?nrec_keys:max;
    if(out&&n) memcpy(out,rec_keys,n*sizeof(Ac4PipelineKey));
    uint32_t total=nrec_keys; pthread_mutex_unlock(&lock); return total; }
int ac4_metal_dump_pipeline_keys(const char*path){
    if(!path||!path[0]) return -1;
    pthread_mutex_lock(&lock);
    FILE*f=fopen(path,"wb"); if(!f){pthread_mutex_unlock(&lock);return -1;}
    size_t wr=fwrite(rec_keys,sizeof(Ac4PipelineKey),nrec_keys,f);
    int ok=(wr==nrec_keys&&fclose(f)==0);
    uint32_t n=nrec_keys; pthread_mutex_unlock(&lock);
    fprintf(stderr,"[metal] pipeline_keys dump %s keys=%u bytes=%u ok=%d\n",
        path,n,(uint32_t)(n*sizeof(Ac4PipelineKey)),ok);
    return ok?(int)n:-1; }
uint32_t ac4_metal_live_pipelines(void){ return npipe; }
void ac4_metal_memory_pressure(int level){
    pthread_mutex_lock(&lock); st.pressure_events++;
    uint32_t keep=level>=2?0:npipe/2;
    pipe_evict+=npipe-keep; npipe=keep;
    if(level>=2)nrec_keys=0;
    pthread_mutex_unlock(&lock); }
uint32_t ac4_metal_pipeline_evictions(void){ return pipe_evict; }
void ac4_metal_stats(Ac4MetalStats*out){ if(!out)return;
    pthread_mutex_lock(&lock); *out=st;
    out->live_buf=out->live_tex=out->live_view=0;
    out->live_state=out->live_shader=0; /* round7 */
    for(int i=0;i<nres;i++){ if(!res[i].h)continue;
        if(res[i].kind==0)out->live_buf++;
        else if(res[i].kind==1)out->live_tex++;
        else if(res[i].kind==2)out->live_view++;
        else if(res[i].kind==5)out->live_state++;
        else if(res[i].kind==3)out->live_shader++; }
    pthread_mutex_unlock(&lock); }
void ac4_metal_stats_dump(void){
    fprintf(stderr,"[metal] apple=%d draws=%llu indexed=%llu dispatch=%llu "
      "present=%llu map=%llu buffers=%llu tex=%llu views=%llu shaders=%llu "
      "live_pipelines=%u evictions=%u skipped_gs_hs_ds=%llu astc_ph=%llu "
      "tex_init_subs=%llu tex_init_bytes=%llu astc_up_tex=%llu "
      "astc_up_subs=%llu astc_up_bytes=%llu astc_up_reject=%llu "
      "astc_view_ovr=%llu srv=%llu uav=%llu rtv=%llu dsv=%llu "
      "astc_view_reject=%llu astc_view_fallback=%llu "
      "attempts=%llu/%llu/%llu skip_rt=%llu skip_pipe=%llu skip_ib=%llu "
      "copy_region=%llu resolve=%llu blits=%llu def_rec=%llu def_exec=%llu fb_rt=%llu/%llu\n",
      ac4_metal_is_apple(),(unsigned long long)st.draws,
      (unsigned long long)st.draw_indexed,(unsigned long long)st.dispatches,
      (unsigned long long)st.presents,(unsigned long long)st.maps,
      (unsigned long long)st.buffers,(unsigned long long)st.textures,
      (unsigned long long)st.views,(unsigned long long)st.shaders,
      npipe,pipe_evict,(unsigned long long)st.skipped_gs_hs_ds,
      (unsigned long long)st.astc_placeholders,
      (unsigned long long)st.tex_init_subs,
      (unsigned long long)st.tex_init_bytes,
      (unsigned long long)st.astc_upload_textures,
      (unsigned long long)st.astc_upload_subs,
      (unsigned long long)st.astc_upload_bytes,
      (unsigned long long)st.astc_upload_rejects,
      (unsigned long long)st.astc_view_overrides,
      (unsigned long long)st.astc_view_override_srv,
      (unsigned long long)st.astc_view_override_uav,
      (unsigned long long)st.astc_view_override_rtv,
      (unsigned long long)st.astc_view_override_dsv,
      (unsigned long long)st.astc_view_override_rejects,
      (unsigned long long)st.astc_view_fallback,
      (unsigned long long)st.draw_attempts,
      (unsigned long long)st.indexed_attempts,
      (unsigned long long)st.dispatch_attempts,
      (unsigned long long)st.skipped_no_rt,
      (unsigned long long)st.skipped_no_pipeline,
      (unsigned long long)st.skipped_no_ib,
      (unsigned long long)st.copy_regions,
      (unsigned long long)st.resolves,
      (unsigned long long)st.present_blits,
      (unsigned long long)st.deferred_recorded,
      (unsigned long long)st.deferred_executed,
      (unsigned long long)st.fallback_rt_draws,
      (unsigned long long)st.fallback_rt_clears);
    fprintf(stderr,"[metal] recorded_pipeline_keys=%u key_bytes=%u\n",
      nrec_keys,(uint32_t)sizeof(Ac4PipelineKey));
    { const char*pk=getenv("AC4_PIPELINE_KEYS_OUT");
      if(pk&&pk[0]) ac4_metal_dump_pipeline_keys(pk); } }

int ac4_metal_prebuild_recipes(void){return 0;} /* phase86 portable stub */
