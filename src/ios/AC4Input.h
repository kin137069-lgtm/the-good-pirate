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
       AC4_DIK_RETURN=0x1C,AC4_DIK_TAB=0x0F,AC4_DIK_M=0x32,AC4_DIK_F=0x21 };
@interface AC4Input : NSObject
+ (instancetype)shared;
- (void)setKey:(uint8_t)dik down:(BOOL)down;
- (void)addMouseDeltaX:(int32_t)dx y:(int32_t)dy;
- (void)setMouseButton:(NSInteger)idx down:(BOOL)down;
- (void)setLeftStickX:(float)x y:(float)y;   /* -1..1, y up positive */
- (void)setRightStickX:(float)x y:(float)y;
/* Snapshot in guest formats; mouse deltas are consumed (zeroed). */
- (void)fillKeyboardState:(uint8_t[_Nonnull 256])out;
- (void)fillMouseState:(uint8_t[_Nonnull 20])out; /* lX,lY,lZ,buttons[8] */
- (void)startControllerMonitoring; /* GCController connect/disconnect */
@property (nonatomic, readonly) BOOL controllerConnected;
@end
NS_ASSUME_NONNULL_END
