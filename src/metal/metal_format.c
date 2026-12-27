/* DXGI->Metal format map: own TU so Apple app links it with
 * metal_backend_apple.mm without duplicate recording-backend symbols. */
#include "metal_backend.h"
#include <stddef.h>
uint32_t ac4_metal_format_map(uint32_t f, int *astc){
    if(astc) *astc=0;
    switch(f){
    /* Phase 69 sweep (see metal_backend.h): every format the guest
     * creates host cap3000 / device 0.67, plus typeless family.
     * Typeless storage picks the family default; depth typeless
     * picks real depth storage so DSV + depth SRV both bind. */
    case AC4_FMT_RGBA32_TYPELESS: case AC4_FMT_RGBA32_FLOAT:
        return AC4_MTL_RGBA32_FLOAT;
    case AC4_FMT_RGBA32_UINT: return AC4_MTL_RGBA32_UINT;
    case AC4_FMT_RGBA32_SINT: return AC4_MTL_RGBA32_SINT;
    case AC4_FMT_RGBA16_TYPELESS: case AC4_FMT_RGBA16_FLOAT:
        return AC4_MTL_RGBA16_FLOAT;
    case AC4_FMT_RGBA16_UNORM: return AC4_MTL_RGBA16_UNORM;
    case AC4_FMT_RGBA16_UINT: return AC4_MTL_RGBA16_UINT;
    case AC4_FMT_RGBA16_SNORM: return AC4_MTL_RGBA16_SNORM;
    case AC4_FMT_RGBA16_SINT: return AC4_MTL_RGBA16_SINT;
    case AC4_FMT_RG32_TYPELESS: case AC4_FMT_RG32_FLOAT:
        return AC4_MTL_RG32_FLOAT;
    case AC4_FMT_RG32_UINT: return AC4_MTL_RG32_UINT;
    case AC4_FMT_RG32_SINT: return AC4_MTL_RG32_SINT;
    case AC4_FMT_R32G8X24_TYPELESS: case AC4_FMT_D32_FLOAT_S8X24:
    case AC4_FMT_R32_FLOAT_X8X24: case AC4_FMT_X32_G8X24:
        return AC4_MTL_DEPTH32_FLOAT_STENCIL8;
    case AC4_FMT_RGB10A2_TYPELESS: case AC4_FMT_RGB10A2_UNORM:
        return AC4_MTL_RGB10A2_UNORM;
    case AC4_FMT_RGB10A2_UINT: return AC4_MTL_RGB10A2_UINT;
    case AC4_FMT_RG11B10_FLOAT: return AC4_MTL_RG11B10_FLOAT;
    case AC4_FMT_RGBA8_TYPELESS: case AC4_FMT_RGBA8_UNORM:
        return AC4_MTL_RGBA8_UNORM;
    case AC4_FMT_RGBA8_UNORM_SRGB: return AC4_MTL_RGBA8_UNORM_SRGB;
    case AC4_FMT_RGBA8_UINT: return AC4_MTL_RGBA8_UINT;
    case AC4_FMT_RGBA8_SNORM: return AC4_MTL_RGBA8_SNORM;
    case AC4_FMT_RGBA8_SINT: return AC4_MTL_RGBA8_SINT;
    case AC4_FMT_RG16_TYPELESS: case AC4_FMT_RG16_FLOAT:
        return AC4_MTL_RG16_FLOAT;
    case AC4_FMT_RG16_UNORM: return AC4_MTL_RG16_UNORM;
    case AC4_FMT_RG16_UINT: return AC4_MTL_RG16_UINT;
    case AC4_FMT_RG16_SNORM: return AC4_MTL_RG16_SNORM;
    case AC4_FMT_RG16_SINT: return AC4_MTL_RG16_SINT;
    case AC4_FMT_R32_TYPELESS: case AC4_FMT_D32_FLOAT:
        return AC4_MTL_DEPTH32_FLOAT;
    case AC4_FMT_R32_FLOAT: return AC4_MTL_R32_FLOAT;
    case AC4_FMT_R32_UINT: return AC4_MTL_R32_UINT;
    case AC4_FMT_R32_SINT: return AC4_MTL_R32_SINT;
    case AC4_FMT_R24G8_TYPELESS: case AC4_FMT_D24_UNORM_S8:
    case AC4_FMT_R24_UNORM_X8: case AC4_FMT_X24_G8:
        return AC4_MTL_DEPTH24_STENCIL8;
    case AC4_FMT_RG8_TYPELESS: case AC4_FMT_RG8_UNORM:
        return AC4_MTL_RG8_UNORM;
    case AC4_FMT_RG8_UINT: return AC4_MTL_RG8_UINT;
    case AC4_FMT_RG8_SNORM: return AC4_MTL_RG8_SNORM;
    case AC4_FMT_RG8_SINT: return AC4_MTL_RG8_SINT;
    case AC4_FMT_R16_TYPELESS: case AC4_FMT_D16_UNORM:
        return AC4_MTL_DEPTH16_UNORM;
    case AC4_FMT_R16_FLOAT: return AC4_MTL_R16_FLOAT;
    case AC4_FMT_R16_UNORM: return AC4_MTL_R16_UNORM;
    case AC4_FMT_R16_UINT: return AC4_MTL_R16_UINT;
    case AC4_FMT_R16_SNORM: return AC4_MTL_R16_SNORM;
    case AC4_FMT_R16_SINT: return AC4_MTL_R16_SINT;
    case AC4_FMT_R8_TYPELESS: case AC4_FMT_R8_UNORM:
        return AC4_MTL_R8_UNORM;
    case AC4_FMT_R8_UINT: return AC4_MTL_R8_UINT;
    case AC4_FMT_R8_SNORM: return AC4_MTL_R8_SNORM;
    case AC4_FMT_R8_SINT: return AC4_MTL_R8_SINT;
    case AC4_FMT_A8_UNORM: return AC4_MTL_A8_UNORM;
    case AC4_FMT_RGB9E5: return AC4_MTL_RGB9E5_FLOAT;
    case AC4_FMT_BGRA8_TYPELESS: case AC4_FMT_BGRA8_UNORM:
    case AC4_FMT_BGRX8_TYPELESS: case AC4_FMT_BGRX8_UNORM:
        return AC4_MTL_BGRA8_UNORM;
    /* Round8: DXGI 88=B8G8R8X8_UNORM, 91=BGRA8 sRGB, 93=BGRX8
     * sRGB. Header had sRGB=88, so BGRX textures got sRGB
     * conversion and real sRGB BGRA fell to placeholder. */
    case AC4_FMT_BGRA8_UNORM_SRGB: case AC4_FMT_BGRX8_UNORM_SRGB:
        return AC4_MTL_BGRA8_UNORM_SRGB;
    case AC4_FMT_B5G6R5_UNORM: return AC4_MTL_B5G6R5_UNORM;
    case AC4_FMT_B5G5R5A1_UNORM: return AC4_MTL_B5G5R5A1_UNORM;
    case AC4_FMT_BC1_TYPELESS: case AC4_FMT_BC1_UNORM:
    case AC4_FMT_BC1_UNORM_SRGB: case AC4_FMT_BC2_TYPELESS:
    case AC4_FMT_BC2_UNORM: case AC4_FMT_BC2_UNORM_SRGB:
    case AC4_FMT_BC3_TYPELESS:
    case AC4_FMT_BC3_UNORM: case AC4_FMT_BC3_UNORM_SRGB:
    case AC4_FMT_BC4_TYPELESS: case AC4_FMT_BC4_UNORM:
    case AC4_FMT_BC4_SNORM: case AC4_FMT_BC5_TYPELESS:
    case AC4_FMT_BC5_UNORM: case AC4_FMT_BC5_SNORM:
    case AC4_FMT_BC6H_TYPELESS: case AC4_FMT_BC6H_UF16:
    case AC4_FMT_BC6H_SF16: case AC4_FMT_BC7_TYPELESS:
    case AC4_FMT_BC7_UNORM: case AC4_FMT_BC7_UNORM_SRGB:
        /* Pre-converted data ships ASTC; live BC upload =
         * placeholder. Round18: sRGB BC placeholder is the
         * ASTC sRGB format (was linear LDR: sampled values
         * missed the sRGB decode); BC2 sRGB (75) was
         * unmapped entirely. BC7 4x4, others 6x6. */
        if(astc) *astc=1;
        { uint32_t base=(ac4_metal_bc_family(f)==7)
                        ? AC4_MTL_ASTC_4x4 : AC4_MTL_ASTC_6x6;
          return ac4_metal_dxgi_is_srgb(f)
                 ? ac4_metal_astc_srgb_of(base) : base; }
    default: return AC4_MTL_INVALID;
    }
}


uint32_t ac4_metal_astc_format_for_block(uint32_t bw, uint32_t bh){
    /* LDR ids verified phase 39 (see metal_backend.h). */
    if(bw==4&&bh==4) return AC4_MTL_ASTC_4x4;
    if(bw==5&&bh==5) return AC4_MTL_ASTC_5x5;
    if(bw==6&&bh==6) return AC4_MTL_ASTC_6x6;
    if(bw==8&&bh==8) return AC4_MTL_ASTC_8x8;
    return 0; /* unwired block: never guess an id */
}
int ac4_metal_astc_block_for_format(uint32_t fmt,
                                    uint32_t *bw, uint32_t *bh){
    uint32_t b=0;
    switch(fmt){
    case AC4_MTL_ASTC_4x4: case AC4_MTL_ASTC_4x4_SRGB: b=4; break;
    case AC4_MTL_ASTC_5x5: case AC4_MTL_ASTC_5x5_SRGB: b=5; break;
    case AC4_MTL_ASTC_6x6: case AC4_MTL_ASTC_6x6_SRGB: b=6; break;
    case AC4_MTL_ASTC_8x8: case AC4_MTL_ASTC_8x8_SRGB: b=8; break;
    default: return 0;
    }
    if(bw) *bw=b;
    if(bh) *bh=b;
    return 1;
}
int ac4_metal_astc_validate_subs(uint32_t fmt, uint32_t w, uint32_t h,
                                 uint32_t mips, uint32_t slices,
                                 const Ac4TexSubInit *subs,
                                 uint32_t nsubs, uint64_t *bytes_out){
    uint32_t bw=0, bh=0;
    if(bytes_out) *bytes_out=0;
    if(!ac4_metal_astc_block_for_format(fmt,&bw,&bh)) return 0;
    /* Phase137: mips/slices/w/h are raw guest desc values
     * (create passes mip_levels/array_size unclamped, the
     * MTL clamps happen later). nsubs==mips*slices in
     * uint32 wraps (mips=2^31+1, slices=2, nsubs=2 passed,
     * then the loop read subs far out of bounds), w>>m is
     * shift UB at m>=32, and row wraps for w near 2^32 so
     * a tiny sub validated against a huge texture. 64-bit
     * product/row + mip_dim: in-range exact prior. */
    if(!w||!h||!mips||!slices||!subs||
       (uint64_t)nsubs!=(uint64_t)mips*slices) return 0;
    uint64_t total=0;
    for(uint32_t s=0;s<slices;s++)
      for(uint32_t m=0;m<mips;m++){
        const Ac4TexSubInit *sub=&subs[(size_t)s*mips+m];
        uint32_t mw=ac4_metal_mip_dim(w,m);
        uint32_t mh=ac4_metal_mip_dim(h,m);
        uint64_t row=((uint64_t)mw+bw-1)/bw*16;
        uint64_t rows=((uint64_t)mh+bh-1)/bh;
        uint64_t bytes=row*rows;
        if(!sub->data||sub->bytes!=bytes||sub->row_pitch!=row||
           (sub->slice_pitch&&sub->slice_pitch!=bytes))
            return 0;
        total+=bytes;
      }
    if(bytes_out) *bytes_out=total;
    return 1;
}

int ac4_metal_astc_resolve_view_format(uint32_t view_dxgi,
    uint32_t override_mtl, int view_kind,
    int resource_astc_uploaded, uint32_t resource_mtl,
    uint32_t resource_dxgi, uint32_t *resolved_out){
    /* Exact prior format: guest DXGI BC-mapped (placeholder label
     * for BC), 0 = inherit resource format at bind/key time. */
    uint32_t prior=view_dxgi?ac4_metal_format_map(view_dxgi,NULL):0;
    if(resolved_out) *resolved_out=prior;
    if(!override_mtl)
        return resource_astc_uploaded?AC4_VIEW_FMT_FALLBACK
                                     :AC4_VIEW_FMT_PRIOR;
    /* Override supplied: only a real phase-39 upload may carry it.
     * A BC placeholder texture also has an ASTC MTL id (6x6), so
     * the uploaded flag -- never the format alone -- is the gate.
     * Round18: resource/view may be any BC1/2/3 variant of one
     * family (typeless/UNORM/sRGB); the override must be the
     * resource MTL format or its linear/sRGB counterpart, and
     * the resolved format carries the view's colour space
     * (sRGB SRV of a linear BC resource resolves to the ASTC
     * sRGB view of the same blocks: hardware sRGB decode,
     * encoding was linear-weighted but values are the BC
     * values). sRGB is SRV-only (BC RTV/UAV/DSV illegal). */
    { int rfam=ac4_metal_bc_family(resource_dxgi);
      int vfam=view_dxgi?ac4_metal_bc_family(view_dxgi):rfam;
      int want_srgb=view_dxgi?ac4_metal_dxgi_is_srgb(view_dxgi)
                             :ac4_metal_dxgi_is_srgb(resource_dxgi);
      uint32_t lin=ac4_metal_astc_linear_of(override_mtl);
      if(view_kind<0||view_kind>3||!resource_astc_uploaded||
         !ac4_metal_astc_is_any(override_mtl)||
         rfam<1||rfam>3||vfam!=rfam||
         (override_mtl!=resource_mtl&&
          lin!=ac4_metal_astc_linear_of(resource_mtl))||
         (want_srgb&&view_kind!=0))
        return AC4_VIEW_FMT_REJECT;
      if(resolved_out) *resolved_out=want_srgb
          ?ac4_metal_astc_srgb_of(lin):lin;
      return AC4_VIEW_FMT_OVERRIDE; }
}
