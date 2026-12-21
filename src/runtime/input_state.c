/* AC4 input bridge implementation (phase 29). See input_state.h. */
#include "input_state.h"
#include <pthread.h>
#include <string.h>

static pthread_mutex_t lock = PTHREAD_MUTEX_INITIALIZER;
static uint8_t keys[2][256];
static int32_t mdx, mdy, mdz;
static uint8_t mbtn[2][8];
/* Round9: two pad sources (0 touch/legacy, 1 GCController) merged
 * into the single XInput shape the guest polls. */
typedef struct { int connected; uint16_t buttons; uint8_t lt, rt;
                 int16_t lx, ly, rx, ry; } PadSrc;
static PadSrc pad_src[2];
static int pad_connected;
static uint16_t pad_buttons;
static uint8_t pad_lt, pad_rt;
static int16_t pad_lx, pad_ly, pad_rx, pad_ry;
static uint32_t pad_packet;
static uint64_t n_kb, n_mouse, n_nonzero;
static uint64_t n_pad, n_pad_nonzero, n_clears, n_mouse_clamps;

static int16_t axis_pick(int16_t a, int16_t b){
    int32_t aa = a < 0 ? -(int32_t)a : a;
    int32_t bb = b < 0 ? -(int32_t)b : b;
    return bb > aa ? b : a; }
/* Recompute merged state; packet moves only on a real change
 * (XInput dwPacketNumber semantics: identical re-pushes from
 * valueChanged storms must not look like new input). Lock held. */
static void pad_merge_locked(void){
    int conn = pad_src[0].connected || pad_src[1].connected;
    uint16_t btn = 0; uint8_t lt = 0, rt = 0;
    int16_t lx = 0, ly = 0, rx = 0, ry = 0;
    for (int i = 0; i < 2; i++) if (pad_src[i].connected) {
        btn |= pad_src[i].buttons;
        if (pad_src[i].lt > lt) lt = pad_src[i].lt;
        if (pad_src[i].rt > rt) rt = pad_src[i].rt;
        lx = axis_pick(lx, pad_src[i].lx);
        ly = axis_pick(ly, pad_src[i].ly);
        rx = axis_pick(rx, pad_src[i].rx);
        ry = axis_pick(ry, pad_src[i].ry); }
    if (conn != pad_connected || btn != pad_buttons ||
        lt != pad_lt || rt != pad_rt || lx != pad_lx ||
        ly != pad_ly || rx != pad_rx || ry != pad_ry) {
        pad_connected = conn; pad_buttons = btn;
        pad_lt = lt; pad_rt = rt;
        pad_lx = lx; pad_ly = ly; pad_rx = rx; pad_ry = ry;
        pad_packet++; } }
static void pad_src_clear_locked(int i){
    int conn = pad_src[i].connected;
    memset(&pad_src[i], 0, sizeof pad_src[i]);
    pad_src[i].connected = conn; }

void ac4_input_set_key_source(int source, uint8_t dik, int down){
    if (source < 0 || source > 1) return;
    pthread_mutex_lock(&lock); keys[source][dik] = down ? 0x80 : 0;
    pthread_mutex_unlock(&lock); }
void ac4_input_set_key(uint8_t dik, int down){
    ac4_input_set_key_source(0, dik, down); }
void ac4_input_clear_key_source(int source){
    if (source < 0 || source > 1) return;
    pthread_mutex_lock(&lock);
    memset(keys[source], 0, 256); memset(mbtn[source], 0, 8);
    pthread_mutex_unlock(&lock); }
void ac4_input_add_mouse_delta(int32_t dx, int32_t dy, int32_t dz){
    /* Round9: clamp accumulation. Deltas gathered while the guest
     * is not polling (shader building, menus) were consumed as one
     * giant camera spin at first poll. 4096/axis is far beyond a
     * real per-poll delta. */
    pthread_mutex_lock(&lock);
    int64_t x = (int64_t)mdx + dx, y = (int64_t)mdy + dy,
            z = (int64_t)mdz + dz;
    if (x > 4096 || x < -4096 || y > 4096 || y < -4096 ||
        z > 4096 || z < -4096) n_mouse_clamps++;
    mdx = x > 4096 ? 4096 : x < -4096 ? -4096 : (int32_t)x;
    mdy = y > 4096 ? 4096 : y < -4096 ? -4096 : (int32_t)y;
    mdz = z > 4096 ? 4096 : z < -4096 ? -4096 : (int32_t)z;
    pthread_mutex_unlock(&lock); }
void ac4_input_set_mouse_button_source(int source, int idx, int down){
    if (source < 0 || source > 1 || idx < 0 || idx >= 8) return;
    pthread_mutex_lock(&lock); mbtn[source][idx] = down ? 0x80 : 0;
    pthread_mutex_unlock(&lock); }
void ac4_input_set_mouse_button(int idx, int down){
    ac4_input_set_mouse_button_source(0, idx, down); }
int ac4_input_mouse_button_down(int idx){
    if (idx < 0 || idx >= 8) return 0;
    pthread_mutex_lock(&lock);
    int d = (mbtn[0][idx] | mbtn[1][idx]) != 0;
    pthread_mutex_unlock(&lock); return d; }
void ac4_input_set_pad_connected_source(int source, int connected){
    if (source < 0 || source > 1) return;
    pthread_mutex_lock(&lock);
    pad_src[source].connected = connected ? 1 : 0;
    if (!connected) pad_src_clear_locked(source);
    pad_merge_locked(); pthread_mutex_unlock(&lock); }
void ac4_input_set_pad_connected(int connected){
    ac4_input_set_pad_connected_source(AC4_PAD_SRC_TOUCH, connected); }
void ac4_input_set_pad_source(int source, uint16_t buttons,
                              uint8_t lt, uint8_t rt,
                              int16_t lx, int16_t ly,
                              int16_t rx, int16_t ry){
    if (source < 0 || source > 1) return;
    pthread_mutex_lock(&lock);
    pad_src[source].buttons = buttons;
    pad_src[source].lt = lt; pad_src[source].rt = rt;
    pad_src[source].lx = lx; pad_src[source].ly = ly;
    pad_src[source].rx = rx; pad_src[source].ry = ry;
    pad_merge_locked(); pthread_mutex_unlock(&lock); }
void ac4_input_set_pad(uint16_t buttons, uint8_t lt, uint8_t rt,
                       int16_t lx, int16_t ly, int16_t rx, int16_t ry){
    ac4_input_set_pad_source(AC4_PAD_SRC_TOUCH, buttons, lt, rt,
                             lx, ly, rx, ry); }
void ac4_input_set_pad_axes(int16_t lx, int16_t ly, int16_t rx, int16_t ry){
    pthread_mutex_lock(&lock);
    pad_src[AC4_PAD_SRC_TOUCH].lx = lx;
    pad_src[AC4_PAD_SRC_TOUCH].ly = ly;
    pad_src[AC4_PAD_SRC_TOUCH].rx = rx;
    pad_src[AC4_PAD_SRC_TOUCH].ry = ry;
    pad_merge_locked(); pthread_mutex_unlock(&lock); }
void ac4_input_clear_transient(void){
    pthread_mutex_lock(&lock);
    memset(keys, 0, sizeof keys); mdx = mdy = mdz = 0;
    memset(mbtn, 0, sizeof mbtn);
    pad_src_clear_locked(0); pad_src_clear_locked(1);
    n_clears++; pad_merge_locked(); pthread_mutex_unlock(&lock); }

void ac4_input_fill_keyboard(uint8_t out[256]){
    pthread_mutex_lock(&lock); n_kb++;
    int any = 0;
    for (int i = 0; i < 256; i++) {
        out[i] = keys[0][i] | keys[1][i]; any |= out[i]; }
    if (any) n_nonzero++;
    pthread_mutex_unlock(&lock); }
void ac4_input_fill_mouse(uint8_t out[20]){
    pthread_mutex_lock(&lock); memset(out, 0, 20);
    memcpy(out, &mdx, 4); memcpy(out + 4, &mdy, 4); memcpy(out + 8, &mdz, 4);
    for (int i = 0; i < 8; i++) out[12 + i] = mbtn[0][i] | mbtn[1][i];
    if (mdx || mdy || mdz) n_nonzero++;
    else for (int i = 0; i < 8; i++) if (out[12 + i]) { n_nonzero++; break; }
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
    n_pad++;
    if (pad_buttons || pad_lt || pad_rt ||
        pad_lx || pad_ly || pad_rx || pad_ry) n_pad_nonzero++;
    pthread_mutex_unlock(&lock); return 1; }
int ac4_input_key_down(uint8_t dik){
    pthread_mutex_lock(&lock); int d = (keys[0][dik] | keys[1][dik]) != 0;
    pthread_mutex_unlock(&lock); return d; }
void ac4_input_reset(void){
    pthread_mutex_lock(&lock);
    memset(keys, 0, sizeof keys); mdx = mdy = mdz = 0;
    memset(mbtn, 0, sizeof mbtn);
    memset(pad_src, 0, sizeof pad_src);
    pad_merge_locked(); pthread_mutex_unlock(&lock); }
void ac4_input_stats(uint64_t *kb, uint64_t *mouse, uint64_t *nonzero){
    pthread_mutex_lock(&lock);
    if (kb) *kb = n_kb;
    if (mouse) *mouse = n_mouse;
    if (nonzero) *nonzero = n_nonzero;
    pthread_mutex_unlock(&lock); }
void ac4_input_stats2(Ac4InputStats *out){
    if (!out) return;
    pthread_mutex_lock(&lock);
    memset(out, 0, sizeof *out);
    out->kb_fills = n_kb; out->mouse_fills = n_mouse;
    out->nonzero_fills = n_nonzero;
    out->pad_fills = n_pad; out->pad_nonzero = n_pad_nonzero;
    out->clears = n_clears; out->mouse_clamps = n_mouse_clamps;
    out->pad_connected = pad_connected;
    out->pad_buttons = pad_buttons;
    out->pad_lt = pad_lt; out->pad_rt = pad_rt;
    pthread_mutex_unlock(&lock); }
