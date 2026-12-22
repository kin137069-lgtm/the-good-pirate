/* Traced D3D11/DXGI COM (phase 6): every method logs
 * "[d3d] Iface::Method this=.. args=.." and returns plausible
 * success/objects with CORRECT stdcall arg cleanup per method.
 * This census defines the real native-Metal layer surface.
 * NOT rendering: no pixels are produced. */
#ifndef AC4_D3D11TRACE_H
#define AC4_D3D11TRACE_H
#include "cpu.h"
enum { AC4_IF_FACTORY=0,AC4_IF_ADAPTER,AC4_IF_OUTPUT,AC4_IF_SWAPCHAIN,
       AC4_IF_DEVICE,AC4_IF_CONTEXT };
uint32_t ac4_d3d_new(Cpu*c,int iface);          /* guest COM object */
uint32_t ac4_d3d_device(Cpu*c);                 /* singleton device */
uint32_t ac4_d3d_context(Cpu*c);                /* singleton context */
uint32_t ac4_d3d_factory(Cpu*c);                /* singleton factory (round21) */
void ac4_d3d_set_creation_flags(uint32_t f);
void ac4_d3d_census_dump(void);                 /* counts to stderr */
/* Phase 38 shared scene state (state-driven menu confirm). */
typedef struct { unsigned present,last_di,menu_streak,scene_streak,
    tex,vs0_updates; float eye[3]; int eye_valid; } Ac4State38;
void ac4_state38(Ac4State38*out);
#endif
