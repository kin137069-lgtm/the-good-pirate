/* AC4 input bridge implementation (phase 29). See input_state.h. */
#include "input_state.h"
#include <pthread.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t keys[256];
static int32_t mdx, mdy, mdz;
static uint8_t mbtn[8];
static int pad_connected;
static uint16_t pad_buttons;
static uint8_t pad_lt, pad_rt;
static int16_t pad_lx, pad_ly, pad_rx, pad_ry;
static uint32_t pad_packet;
static uint64_t n_kb, n_mouse, n_nonzero;

void ac4_input_set_key(uint8_t dik, int down){
    pthread_mutex_lock(&lock); keys[dik] = down ? 0x80 : 0;
    pthread_mutex_unlock(&lock); }
void ac4_input_add_mouse_delta(int32_t dx, int32_t dy, int32_t dz){
    pthread_mutex_lock(&lock); mdx += dx; mdy += dy; mdz += dz;
    pthread_mutex_unlock(&lock); }
void ac4_input_set_mouse_button(int idx, int down){
    if (idx < 0 || idx >= 8) return;
    pthread_mutex_lock(&lock); mbtn[idx] = down ? 0x80 : 0;
    pthread_mutex_unlock(&lock); }
void ac4_input_set_pad_connected(int connected){
    pthread_mutex_lock(&lock); pad_connected = connected ? 1 : 0;
    if (!pad_connected) { pad_buttons = 0; pad_lt = pad_rt = 0;
        pad_lx = pad_ly = pad_rx = pad_ry = 0; }
    pad_packet++; pthread_mutex_unlock(&lock); }
void ac4_input_set_pad(uint16_t buttons, uint8_t lt, uint8_t rt,
                       int16_t lx, int16_t ly, int16_t rx, int16_t ry){
    pthread_mutex_lock(&lock);
    pad_buttons = buttons; pad_lt = lt; pad_rt = rt;
    pad_lx = lx; pad_ly = ly; pad_rx = rx; pad_ry = ry; pad_packet++;
    pthread_mutex_unlock(&lock); }
void ac4_input_set_pad_axes(int16_t lx, int16_t ly, int16_t rx, int16_t ry){
    pthread_mutex_lock(&lock);
    pad_lx = lx; pad_ly = ly; pad_rx = rx; pad_ry = ry; pad_packet++;
    pthread_mutex_unlock(&lock); }

void ac4_input_fill_keyboard(uint8_t out[256]){
    pthread_mutex_lock(&lock); memcpy(out, keys, 256); n_kb++;
    for (int i = 0; i < 256; i++) if (keys[i]) { n_nonzero++; break; }
    pthread_mutex_unlock(&lock); }
void ac4_input_fill_mouse(uint8_t out[20]){
    pthread_mutex_lock(&lock); memset(out, 0, 20);
    memcpy(out, &mdx, 4); memcpy(out + 4, &mdy, 4); memcpy(out + 8, &mdz, 4);
    memcpy(out + 12, mbtn, 8);
    if (mdx || mdy || mdz) n_nonzero++;
    else for (int i = 0; i < 8; i++) if (mbtn[i]) { n_nonzero++; break; }
    mdx = mdy = mdz = 0; n_mouse++; pthread_mutex_unlock(&lock); }
int ac4_input_fill_xinput(uint8_t out[16]){
    pthread_mutex_lock(&lock);
    if (!pad_connected) { pthread_mutex_unlock(&lock); return 0; }
    memset(out, 0, 16);
    memcpy(out, &pad_packet, 4);            /* dwPacketNumber */
    memcpy(out + 4, &pad_buttons, 2);       /* Gamepad.wButtons */
    out[6] = pad_lt; out[7] = pad_rt;       /* bLeft/RightTrigger */
    memcpy(out + 8, &pad_lx, 2); memcpy(out + 10, &pad_ly, 2);
    memcpy(out + 12, &pad_rx, 2); memcpy(out + 14, &pad_ry, 2);
    pthread_mutex_unlock(&lock); return 1; }
int ac4_input_key_down(uint8_t dik){
    pthread_mutex_lock(&lock); int d = keys[dik] != 0;
    pthread_mutex_unlock(&lock); return d; }
void ac4_input_reset(void){
    pthread_mutex_lock(&lock);
    memset(keys, 0, sizeof keys); mdx = mdy = mdz = 0;
    memset(mbtn, 0, sizeof mbtn); pad_connected = 0; pad_buttons = 0;
    pad_lt = pad_rt = 0; pad_lx = pad_ly = pad_rx = pad_ry = 0;
    pthread_mutex_unlock(&lock); }
void ac4_input_stats(uint64_t *kb, uint64_t *mouse, uint64_t *nonzero){
    pthread_mutex_lock(&lock);
    if (kb) *kb = n_kb; if (mouse) *mouse = n_mouse;
    if (nonzero) *nonzero = n_nonzero;
    pthread_mutex_unlock(&lock); }
