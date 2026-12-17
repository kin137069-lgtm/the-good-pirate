/* DXGI->Metal format map: own TU so Apple app links it with
 * metal_backend_apple.mm without duplicate recording-backend symbols. */
#include "metal_backend.h"
#include <stddef.h>
uint32_t ac4_metal_format_map(uint32_t f, int *astc){
    if(astc) *astc=0;
    switch(f){
    case AC4_FMT_RGBA8_UNORM: return AC4_MTL_RGBA8_UNORM;
    case AC4_FMT_RGBA8_UNORM_SRGB: return AC4_MTL_RGBA8_UNORM_SRGB;
    case AC4_FMT_BGRA8_UNORM: return AC4_MTL_BGRA8_UNORM;
    case AC4_FMT_BGRA8_UNORM_SRGB: return AC4_MTL_BGRA8_UNORM_SRGB;
    case AC4_FMT_RGBA16_FLOAT: return AC4_MTL_RGBA16_FLOAT;
    case AC4_FMT_RGBA32_FLOAT: return AC4_MTL_RGBA32_FLOAT;
    case AC4_FMT_R8_UNORM: return AC4_MTL_R8_UNORM;
    case AC4_FMT_R16_FLOAT: return AC4_MTL_R16_FLOAT;
    case AC4_FMT_R16_UNORM: return AC4_MTL_R16_UNORM;
    case AC4_FMT_RG8_UNORM: return AC4_MTL_RG8_UNORM;
    case AC4_FMT_RG16_FLOAT: return AC4_MTL_RG16_FLOAT;
    case AC4_FMT_R32_FLOAT: return AC4_MTL_R32_FLOAT;
    case AC4_FMT_R32_UINT: return AC4_MTL_R32_UINT;
    case AC4_FMT_R32_SINT: return AC4_MTL_R32_SINT;
    case AC4_FMT_D32_FLOAT: return AC4_MTL_DEPTH32_FLOAT;
    case AC4_FMT_D24_UNORM_S8: case AC4_FMT_R24_UNORM_X8:
        return AC4_MTL_DEPTH24_STENCIL8;
    case AC4_FMT_BC1_UNORM: case AC4_FMT_BC1_UNORM_SRGB:
    case AC4_FMT_BC2_UNORM: case AC4_FMT_BC3_UNORM:
    case AC4_FMT_BC3_UNORM_SRGB: case AC4_FMT_BC4_UNORM:
    case AC4_FMT_BC5_UNORM: case AC4_FMT_BC6H_UF16:
    case AC4_FMT_BC7_UNORM: case AC4_FMT_BC7_UNORM_SRGB:
        /* Pre-converted data ships ASTC; live BC upload = placeholder. */
        if(astc) *astc=1;
        return (f==AC4_FMT_BC7_UNORM||f==AC4_FMT_BC7_UNORM_SRGB)
               ? AC4_MTL_ASTC_4x4 : AC4_MTL_ASTC_6x6;
    default: return AC4_MTL_INVALID;
    }
}


uint32_t ac4_metal_astc_format_for_block(uint32_t bw, uint32_t bh){
    if(bw==4&&bh==4) return AC4_MTL_ASTC_4x4;
    if(bw==6&&bh==6) return AC4_MTL_ASTC_6x6;
    if(bw==8&&bh==8) return AC4_MTL_ASTC_8x8;
    return 0; /* 5x5 etc: verify MTLPixelFormat id on Mac/CI first */
}
