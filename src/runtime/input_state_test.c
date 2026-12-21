/* Host test for phase 29 input bridge shapes. */
#include "input_state.h"
#include <assert.h>
#include <stdio.h>
#include <string.h>
int main(void){
    uint8_t kb[256], ms[20], xi[16];
    ac4_input_reset();
    ac4_input_fill_keyboard(kb); ac4_input_fill_mouse(ms);
    for(int i=0;i<256;i++) assert(kb[i]==0);
    for(int i=0;i<20;i++) assert(ms[i]==0);
    assert(ac4_input_fill_xinput(xi)==0); /* disconnected default */
    ac4_input_set_key(0x11,1); /* DIK_W */
    ac4_input_set_key(0x1c,1); /* DIK_RETURN */
    ac4_input_add_mouse_delta(12,-7,3);
    ac4_input_set_mouse_button(0,1); ac4_input_set_mouse_button(9,1);
    ac4_input_fill_keyboard(kb);
    assert(kb[0x11]==0x80&&kb[0x1c]==0x80&&kb[0x1e]==0);
    assert(ac4_input_key_down(0x11)&&!ac4_input_key_down(0x1e));
    ac4_input_fill_mouse(ms);
    int32_t x,y,z; memcpy(&x,ms,4); memcpy(&y,ms+4,4); memcpy(&z,ms+8,4);
    assert(x==12&&y==-7&&z==3&&ms[12]==0x80&&ms[13]==0);
    ac4_input_fill_mouse(ms); /* deltas consumed, button held */
    memcpy(&x,ms,4); assert(x==0&&ms[12]==0x80);
    ac4_input_set_pad_connected(1);
    ac4_input_set_pad(0x1000,10,200,1000,-2000,3000,-4000);
    assert(ac4_input_fill_xinput(xi)==1);
    uint16_t b; int16_t lx,ly; memcpy(&b,xi+4,2);
    memcpy(&lx,xi+8,2); memcpy(&ly,xi+10,2);
    assert(b==0x1000&&xi[6]==10&&xi[7]==200&&lx==1000&&ly==-2000);
    ac4_input_set_pad_connected(0);
    assert(ac4_input_fill_xinput(xi)==0);
    uint64_t k,m,nz; ac4_input_stats(&k,&m,&nz);
    assert(k>=2&&m>=3&&nz>=2);
    /* Round9 source merge: touch A + GC B/triggers merge; GC
     * disconnect must not kill the touch pad (phase72). */
    ac4_input_reset();
    ac4_input_set_pad_connected(1); /* touch source */
    ac4_input_set_pad(0x1000,255,0,1000,0,0,0);
    ac4_input_set_pad_connected_source(AC4_PAD_SRC_GC,1);
    ac4_input_set_pad_source(AC4_PAD_SRC_GC,0x2000,0,200,-5000,0,7000,0);
    assert(ac4_input_fill_xinput(xi)==1);
    memcpy(&b,xi+4,2); memcpy(&lx,xi+8,2);
    int16_t rx; memcpy(&rx,xi+12,2);
    assert(b==0x3000&&xi[6]==255&&xi[7]==200&&lx==-5000&&rx==7000);
    uint32_t pkt1,pkt2; memcpy(&pkt1,xi,4);
    ac4_input_set_pad(0x1000,255,0,1000,0,0,0); /* identical re-push */
    assert(ac4_input_fill_xinput(xi)==1); memcpy(&pkt2,xi,4);
    assert(pkt2==pkt1); /* packet only on real change */
    ac4_input_set_pad_connected_source(AC4_PAD_SRC_GC,0);
    assert(ac4_input_fill_xinput(xi)==1); /* touch survives */
    memcpy(&b,xi+4,2); assert(b==0x1000&&xi[7]==0);
    /* clear_transient: state zeroed, connected mask kept. */
    ac4_input_set_key(0x11,1); ac4_input_set_mouse_button(0,1);
    ac4_input_add_mouse_delta(99999,-99999,0); /* clamp bound */
    ac4_input_fill_mouse(ms); memcpy(&x,ms,4); memcpy(&y,ms+4,4);
    assert(x==4096&&y==-4096&&ac4_input_mouse_button_down(0));
    ac4_input_clear_transient();
    ac4_input_fill_keyboard(kb); assert(kb[0x11]==0);
    assert(!ac4_input_mouse_button_down(0));
    assert(ac4_input_fill_xinput(xi)==1);
    memcpy(&b,xi+4,2); assert(b==0&&xi[6]==0);
    Ac4InputStats is; ac4_input_stats2(&is);
    assert(is.pad_fills>=4&&is.pad_nonzero>=3&&is.clears>=1&&
           is.mouse_clamps>=1&&is.pad_connected==1);
    /* Round9 key sources: GC Space-up must not clear touch A. */
    ac4_input_set_key(0x39,1);
    ac4_input_set_key_source(1,0x39,0);
    ac4_input_fill_keyboard(kb); assert(kb[0x39]==0x80);
    ac4_input_set_key_source(1,0x12,1); ac4_input_set_key(0x39,0);
    ac4_input_fill_keyboard(kb);
    assert(kb[0x39]==0&&kb[0x12]==0x80&&ac4_input_key_down(0x12));
    ac4_input_clear_key_source(1);
    ac4_input_fill_keyboard(kb); assert(kb[0x12]==0);
    ac4_input_reset(); ac4_input_fill_keyboard(kb); assert(kb[0x11]==0);
    assert(ac4_input_fill_xinput(xi)==0);
    printf("input_state_test PASS kb=%llu mouse=%llu nonzero=%llu\n",
        (unsigned long long)k,(unsigned long long)m,
        (unsigned long long)nz);
    return 0; }
