#import "AC4Input.h"
#import "AC4Log.h"
#import <GameController/GameController.h>
#include "input_state.h"
#include <string.h>
/* Phase 29: all state lives in the portable input_state bridge that
 * bootshims GetDeviceState/XInputGetState read; this class is only the
 * touch/GCController writer. Stick->WASD/mouse shaping kept so menus
 * respond, and pad axes/buttons also feed the XInput shape. */
static int16_t axis16(float v){ if(v>1)v=1; if(v<-1)v=-1;
    return (int16_t)(v*32767.0f); }
@implementation AC4Input{ float _lx,_ly,_rx,_ry; BOOL _controllerConnected;
    uint16_t _padButtons; uint8_t _lt,_rt;
    int _confirmCount; NSTimeInterval _cancelSuppressUntil,_lastConfirm;
    NSTimeInterval _bootTime; int _suppressLogCount; }
+ (instancetype)shared{static AC4Input*s;static dispatch_once_t o;
    dispatch_once(&o,^{s=[AC4Input new];});return s;}
- (BOOL)controllerConnected{return _controllerConnected;}
/* Phase 72 Uplay auto-skip: the YES/NO dialog ("By canceling
 * these steps... disconnected from Ubisoft Servers") is the
 * guest's cancel-confirm for its Uplay connecting steps, which
 * run right after the title press-any-key confirm. The offline
 * shims already answer success (Startup 0 = success per caller
 * 0x507fa0 disasm; Update 1; GetNextEvent no event, only type
 * 0xc353 handled at 0x520684), so the steps complete on their
 * own if no cancel input lands during them. Suppress cancel
 * inputs (B/Esc/Backspace/mouse-click) for 12s after each of
 * the first two confirms (logo skip + press-any-key); after
 * that B/Esc work normally for menu back. A still confirms
 * YES if a dialog ever appears. */
- (BOOL)cancelSuppressed{
    /* Phase 74: dialog still appeared in Video_33 with no cancel
     * input logged after confirm #2 -- the guest connecting steps
     * run longer than the old 12s/first-2-confirms window and a
     * late tap lands as cancel. Suppress cancel for the first
     * 30s after boot and 20s after each of the first four
     * confirms; B/Esc work normally after that. */
    NSTimeInterval now=[NSDate date].timeIntervalSince1970;
    return now<_cancelSuppressUntil||
           (_bootTime>0&&now-_bootTime<30.0);}
- (void)noteSuppressed:(NSString *)what{
    if(++_suppressLogCount<=3||_suppressLogCount%20==0)
        AC4Log(@"AC4 uplay auto-skip: %@ suppressed x%d",what,
               _suppressLogCount);}
- (void)noteConfirm{
    NSTimeInterval now=[NSDate date].timeIntervalSince1970;
    if(now-_lastConfirm<1.0)return; /* one press = Space+Enter+A */
    _lastConfirm=now;
    if(++_confirmCount<=4){
        _cancelSuppressUntil=[NSDate date].timeIntervalSince1970+20.0;
        AC4Log(@"AC4 uplay auto-skip: cancel suppressed 20s after confirm #%d",
               _confirmCount);}}
- (void)setKey:(uint8_t)dik down:(BOOL)down{
    if(down&&(dik==AC4_DIK_SPACE||dik==AC4_DIK_RETURN))[self noteConfirm];
    if(down&&(dik==AC4_DIK_ESC||dik==AC4_DIK_BACK)&&[self cancelSuppressed]){
        [self noteSuppressed:[NSString stringWithFormat:
            @"cancel key 0x%02x",dik]];
        return;}
    ac4_input_set_key(dik,down);}
- (void)addMouseDeltaX:(int32_t)dx y:(int32_t)dy{
    ac4_input_add_mouse_delta(dx,dy,0);}
- (void)setMouseButton:(NSInteger)i down:(BOOL)d{
    if(d&&[self cancelSuppressed]){
        [self noteSuppressed:@"mouse click"];return;}
    ac4_input_set_mouse_button((int)i,d);}
- (void)pushPad{ac4_input_set_pad(_padButtons,_lt,_rt,
    axis16(_lx),axis16(_ly),axis16(_rx),axis16(_ry));}
- (void)pushAxes{[self pushPad];}
- (void)setPadButton:(uint16_t)bit down:(BOOL)down{
    if(down&&bit==AC4_PAD_A&&!(_padButtons&AC4_PAD_A))[self noteConfirm];
    if(down&&bit==AC4_PAD_B&&[self cancelSuppressed]){
        [self noteSuppressed:@"pad B"];return;}
    if(down)_padButtons|=bit;else _padButtons&=~bit;[self pushPad];}
- (void)setLeftStickX:(float)x y:(float)y{_lx=x;_ly=y;[self pushAxes];
    /* Stick also drives WASD so menus/game respond before pad wiring. */
    [self setKey:AC4_DIK_W down:y>0.4f];[self setKey:AC4_DIK_S down:y<-0.4f];
    [self setKey:AC4_DIK_A down:x<-0.4f];[self setKey:AC4_DIK_D down:x>0.4f];
    /* Phase 72: stick flick also drives d-pad + arrows so title/
     * main-menu selection moves even if the guest is in pad mode
     * (host phase40: d-pad/A/B navigate, proven). */
    [self setPadButton:AC4_PAD_UP down:y>0.55f];
    [self setPadButton:AC4_PAD_DOWN down:y<-0.55f];
    [self setPadButton:AC4_PAD_LEFT down:x<-0.55f];
    [self setPadButton:AC4_PAD_RIGHT down:x>0.55f];
    [self setKey:AC4_DIK_UP down:y>0.55f];
    [self setKey:AC4_DIK_DOWN down:y<-0.55f];
    [self setKey:AC4_DIK_LEFT down:x<-0.55f];
    [self setKey:AC4_DIK_RIGHT down:x>0.55f];}
- (void)setRightStickX:(float)x y:(float)y{_rx=x;_ry=y;[self pushAxes];
    [self addMouseDeltaX:(int32_t)(x*24) y:(int32_t)(-y*24)];}
- (void)fillKeyboardState:(uint8_t[256])out{ac4_input_fill_keyboard(out);}
- (void)fillMouseState:(uint8_t[20])out{ac4_input_fill_mouse(out);}
- (void)startControllerMonitoring{
    NSNotificationCenter*nc=NSNotificationCenter.defaultCenter;
    [nc addObserverForName:GCControllerDidConnectNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*n){
        GCController*c=n.object;self->_controllerConnected=YES;
        ac4_input_set_pad_connected(1);
        AC4Log(@"AC4 controller connected: %@",c.vendorName);
        GCExtendedGamepad*g=c.extendedGamepad;if(!g)return;
        g.valueChangedHandler=^(GCExtendedGamepad*pad,GCControllerElement*e){
            AC4Input*in=AC4Input.shared;
            [in setLeftStickX:pad.leftThumbstick.xAxis.value
                            y:pad.leftThumbstick.yAxis.value];
            [in setRightStickX:pad.rightThumbstick.xAxis.value
                             y:pad.rightThumbstick.yAxis.value];
            [in setKey:AC4_DIK_SPACE down:pad.buttonA.pressed];
            [in setKey:AC4_DIK_E down:pad.buttonX.pressed];
            [in setKey:AC4_DIK_Q down:pad.buttonY.pressed];
            [in setKey:AC4_DIK_LCTRL down:pad.buttonB.pressed];
            [in setKey:AC4_DIK_LSHIFT down:pad.leftTrigger.pressed];
            [in setMouseButton:0 down:pad.rightTrigger.pressed];
            [in setKey:AC4_DIK_RETURN down:pad.buttonMenu.pressed];
            [in setKey:AC4_DIK_TAB down:pad.buttonOptions.pressed];
            /* XInput shape (buttons/triggers; axes pushed above). */
            uint16_t b=0;
            if(pad.buttonA.pressed)b|=0x1000; if(pad.buttonB.pressed)b|=0x2000;
            if(pad.buttonX.pressed)b|=0x4000; if(pad.buttonY.pressed)b|=0x8000;
            if(pad.leftShoulder.pressed)b|=0x0100;
            if(pad.rightShoulder.pressed)b|=0x0200;
            if(pad.buttonOptions.pressed)b|=0x0020;
            if(pad.buttonMenu.pressed)b|=0x0010;
            if(pad.dpad.up.pressed)b|=0x0001; if(pad.dpad.down.pressed)b|=0x0002;
            if(pad.dpad.left.pressed)b|=0x0004; if(pad.dpad.right.pressed)b|=0x0008;
            if(pad.leftThumbstickButton.pressed)b|=0x0040;
            if(pad.rightThumbstickButton.pressed)b|=0x0080;
            ac4_input_set_pad(b,(uint8_t)(pad.leftTrigger.value*255),
                (uint8_t)(pad.rightTrigger.value*255),
                axis16(pad.leftThumbstick.xAxis.value),
                axis16(pad.leftThumbstick.yAxis.value),
                axis16(pad.rightThumbstick.xAxis.value),
                axis16(pad.rightThumbstick.yAxis.value));};}];
    [nc addObserverForName:GCControllerDidDisconnectNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*n){
        self->_controllerConnected=GCController.controllers.count>0;
        ac4_input_set_pad_connected(self->_controllerConnected);}];
    _controllerConnected=GCController.controllers.count>0;
    /* Phase 72: touch pad connected from boot, so the guest's
     * XInput menu path (A confirm / B back / d-pad, host-proven
     * phase39/40) is live without a physical controller. Before,
     * pad_connected was GC-only and touch A=Space/B=Ctrl/no-Esc
     * could not confirm or back out of the Uplay YES/NO dialog. */
    _bootTime=[NSDate date].timeIntervalSince1970;
    ac4_input_set_pad_connected(1);[self pushPad];}
@end
