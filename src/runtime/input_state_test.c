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
    ac4_input_reset(); ac4_input_fill_keyboard(kb); assert(kb[0x11]==0);
    printf("input_state_test PASS kb=%llu mouse=%llu nonzero=%llu\n",
        (unsigned long long)k,(unsigned long long)m,
        (unsigned long long)nz);
    return 0; }
