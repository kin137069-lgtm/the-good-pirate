/* AC4 input bridge (phase 29): portable C state shared by the iOS
 * shell (AC4Input touch + GCController writers) and the guest shims
 * (bootshims DirectInput GetDeviceState / XInputGetState /
 * GetAsyncKeyState readers). Shapes are exactly what the guest polls:
 * keyboard 256B DIK codes (0x80 = down), DIMOUSESTATE 20B
 * (lX,lY,lZ int32 + rgbButtons[8]), XINPUT_STATE 16B.
 * Thread-safe: shell writes on UI/controller queues, guest reads on
 * its input thread. Default state is all-zero / pad disconnected, so
 * host harness census is unchanged until real input arrives. */
#ifndef AC4_INPUT_STATE_H
#define AC4_INPUT_STATE_H
#include <stdint.h>
#ifdef __cplusplus
extern "C" {
#endif

void ac4_input_set_key(uint8_t dik, int down);
void ac4_input_add_mouse_delta(int32_t dx, int32_t dy, int32_t dz);
void ac4_input_set_mouse_button(int idx, int down); /* 0..7 */
/* Gamepad (XInput shape). Buttons are XINPUT_GAMEPAD_* bits. */
void ac4_input_set_pad_connected(int connected);
void ac4_input_set_pad(uint16_t buttons, uint8_t lt, uint8_t rt,
                       int16_t lx, int16_t ly, int16_t rx, int16_t ry);
void ac4_input_set_pad_axes(int16_t lx, int16_t ly, int16_t rx, int16_t ry);
/* Round9 source-merged pad: source 0 = touch (always connected on
 * iOS, phase72) / legacy host injection, source 1 = GCController.
 * Merged = OR buttons, max triggers, larger-magnitude axis wins.
 * Before, GC writes overwrote touch state wholesale and a GC
 * disconnect disconnected the touch pad too. Legacy set_pad /
 * set_pad_connected above are source 0 exactly. */
enum { AC4_PAD_SRC_TOUCH = 0, AC4_PAD_SRC_GC = 1 };
void ac4_input_set_pad_connected_source(int source, int connected);
void ac4_input_set_pad_source(int source, uint16_t buttons,
                              uint8_t lt, uint8_t rt,
                              int16_t lx, int16_t ly,
                              int16_t rx, int16_t ry);
/* Lifecycle/focus loss: zero keys/mouse/pad state but keep the
 * connected mask (touch pad must survive Control Center). */
void ac4_input_clear_transient(void);
/* Round9 key/mouse-button sources (0 touch/legacy, 1 GC/keyboard/
 * mouse): merged OR, so a GC event setting Space up cannot clear
 * a touch-held A (and vice versa). Legacy setters are source 0. */
void ac4_input_set_key_source(int source, uint8_t dik, int down);
void ac4_input_set_mouse_button_source(int source, int idx, int down);
void ac4_input_clear_key_source(int source);
int ac4_input_mouse_button_down(int idx);

/* Guest-format snapshots. Mouse deltas are consumed (zeroed). */
void ac4_input_fill_keyboard(uint8_t out[256]);
void ac4_input_fill_mouse(uint8_t out[20]);
/* Returns 1 and fills 16B XINPUT_STATE if a pad is connected, else 0. */
int  ac4_input_fill_xinput(uint8_t out[16]);
int  ac4_input_key_down(uint8_t dik);
void ac4_input_reset(void);
/* Proof counters: fills served + nonzero snapshots. */
void ac4_input_stats(uint64_t *kb_fills, uint64_t *mouse_fills,
                     uint64_t *nonzero_fills);
/* Round9 verdict counters: pad fills/nonzero (control verdict was
 * kb/mouse only, pad-only input read POLLING), transient clears,
 * mouse-delta clamps (bake-time drag accumulation bound). */
typedef struct {
    uint64_t kb_fills, mouse_fills, nonzero_fills;
    uint64_t pad_fills, pad_nonzero, clears, mouse_clamps;
    int pad_connected; uint16_t pad_buttons;
    uint8_t pad_lt, pad_rt;
} Ac4InputStats;
void ac4_input_stats2(Ac4InputStats *out);

#ifdef __cplusplus
}
#endif
#endif
