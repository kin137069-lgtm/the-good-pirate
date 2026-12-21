/* AC4 input bridge (phase 28): touch + GameController state in the
 * exact shapes the guest polls (DirectInput keyboard 256B DIK codes,
 * DIMOUSESTATE 20B). bootshims GetDeviceState/XInputGetState read it via the
 * portable input_state bridge (phase 29 wiring). */
#import <Foundation/Foundation.h>
#include <stdint.h>
NS_ASSUME_NONNULL_BEGIN
/* DIK codes used by the touch layout */
enum { AC4_DIK_ESC=0x01,AC4_DIK_1=0x02,AC4_DIK_W=0x11,AC4_DIK_A=0x1E,
       AC4_DIK_S=0x1F,AC4_DIK_D=0x20,AC4_DIK_E=0x12,AC4_DIK_Q=0x10,
       AC4_DIK_SPACE=0x39,AC4_DIK_LSHIFT=0x2A,AC4_DIK_LCTRL=0x1D,
       AC4_DIK_RETURN=0x1C,AC4_DIK_TAB=0x0F,AC4_DIK_M=0x32,AC4_DIK_F=0x21,
       /* Phase 72 menu keys (DefaultBindings.map: RightStick =
        * arrows 200/208/203/205, HUDMenu_BackESC=1, Back=14). */
       AC4_DIK_UP=0xC8,AC4_DIK_DOWN=0xD0,AC4_DIK_LEFT=0xCB,
       AC4_DIK_RIGHT=0xCD,AC4_DIK_BACK=0x0E };
/* XINPUT_GAMEPAD_* bits for the touch pad (phase 72). */
enum { AC4_PAD_UP=0x0001,AC4_PAD_DOWN=0x0002,AC4_PAD_LEFT=0x0004,
       AC4_PAD_RIGHT=0x0008,AC4_PAD_START=0x0010,AC4_PAD_BACK=0x0020,
       AC4_PAD_LB=0x0100,AC4_PAD_RB=0x0200,AC4_PAD_A=0x1000,
       AC4_PAD_B=0x2000,AC4_PAD_X=0x4000,AC4_PAD_Y=0x8000 };
@interface AC4Input : NSObject
+ (instancetype)shared;
- (void)setKey:(uint8_t)dik down:(BOOL)down;
- (void)addMouseDeltaX:(int32_t)dx y:(int32_t)dy;
- (void)setMouseButton:(NSInteger)idx down:(BOOL)down;
- (void)setPadButton:(uint16_t)bit down:(BOOL)down; /* touch pad */
- (void)setTriggerLeft:(uint8_t)value right:(uint8_t)value2;
- (void)clearTransient;   /* lifecycle/focus loss, pad stays connected */
- (void)noteGuestEntry;   /* round9: Uplay window from guest entry */
@property (nonatomic, readonly) int suppressedCount;
@property (nonatomic, readonly) int confirmCount;
@property (nonatomic, readonly) int clearCount;
@property (nonatomic, readonly) uint8_t touchLeftTrigger;
@property (nonatomic, readonly) uint8_t touchRightTrigger;
- (void)setLeftStickX:(float)x y:(float)y;   /* -1..1, y up positive */
- (void)setRightStickX:(float)x y:(float)y;
- (void)setRightStickTouchX:(float)x y:(float)y; /* axes only, no mouse */
/* Snapshot in guest formats; mouse deltas are consumed (zeroed). */
- (void)fillKeyboardState:(uint8_t[_Nonnull 256])out;
- (void)fillMouseState:(uint8_t[_Nonnull 20])out; /* lX,lY,lZ,buttons[8] */
- (void)startControllerMonitoring; /* GCController connect/disconnect */
@property (nonatomic, readonly) BOOL controllerConnected;
@end
NS_ASSUME_NONNULL_END
