#import "AC4Input.h"
#import "AC4Log.h"
#import <GameController/GameController.h>
#include "input_state.h"
#include <string.h>
#include <stdlib.h> /* phase118 getenv story seed */
#include <math.h>
/* Phase 29: all state lives in the portable input_state bridge that
 * bootshims GetDeviceState/XInputGetState read; this class is only the
 * touch/GCController writer. Stick->WASD/mouse shaping kept so menus
 * respond, and pad axes/buttons also feed the XInput shape.
 * Round9: touch (source 0) and GC/keyboard/mouse (source 1) state
 * are kept separate and merged in input_state. Before, GC writes
 * overwrote touch pad state wholesale, a GC disconnect killed the
 * touch pad, GC B bypassed Uplay cancel suppression, touch LT/RT
 * never reached the XInput triggers (_lt/_rt were never set), and
 * a controller connected before monitoring never got a handler. */
static int16_t axis16(float v){ if(v>1)v=1; if(v<-1)v=-1;
    return (int16_t)(v*32767.0f); }
/* Round9 stick deadzone (GC drift / touch centre jitter): 8%
 * rescaled, so full deflection still reaches 1.0. WASD/d-pad
 * thresholds below are unchanged. */
static float dz(float v){ float a=fabsf(v);
    if(a<0.08f)return 0;
    float s=(a-0.08f)/0.92f; if(s>1)s=1;
    return v<0?-s:s; }
@implementation AC4Input{ float _lx,_ly,_rx,_ry; BOOL _controllerConnected;
    uint16_t _padButtons; uint8_t _lt,_rt;
    float _glx,_gly,_grx,_gry,_gLastRx,_gLastRy;
    uint16_t _gButtons; uint8_t _glt,_grt;
    int _confirmCount; NSTimeInterval _cancelSuppressUntil,_lastConfirm;
    NSTimeInterval _bootTime; int _suppressLogCount; int _clearCount;
    BOOL _autoActive,_autoPulse; int _autoPulses; }
+ (instancetype)shared{static AC4Input*s;static dispatch_once_t o;
    dispatch_once(&o,^{s=[AC4Input new];});return s;}
- (BOOL)controllerConnected{return _controllerConnected;}
- (int)suppressedCount{return _suppressLogCount;}
- (int)confirmCount{return _confirmCount;}
- (int)clearCount{return _clearCount;}
- (uint8_t)touchLeftTrigger{return _lt;}
- (uint8_t)touchRightTrigger{return _rt;}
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
     * confirms; B/Esc work normally after that.
     * Round9: "boot" is guest entry (noteGuestEntry), not
     * viewDidLoad -- first-launch shader building can run for
     * minutes and ate the whole 30s window before the guest
     * ever polled input. */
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
    [self setKey:dik down:down source:AC4_PAD_SRC_TOUCH];}
- (void)noteManualInput{
    if(_autoActive&&!_autoPulse){_autoActive=NO;
        AC4Log(@"AC4 autostart: manual input, cancelled after %d pulses (normal menu fallback)",_autoPulses);}}
- (void)setKey:(uint8_t)dik down:(BOOL)down source:(int)source{
    if(down)[self noteManualInput];
    if(down&&(dik==AC4_DIK_SPACE||dik==AC4_DIK_RETURN))[self noteConfirm];
    if(down&&(dik==AC4_DIK_ESC||dik==AC4_DIK_BACK)&&[self cancelSuppressed]){
        [self noteSuppressed:[NSString stringWithFormat:
            @"cancel key 0x%02x",dik]];
        return;}
    ac4_input_set_key_source(source,dik,down);}
- (void)addMouseDeltaX:(int32_t)dx y:(int32_t)dy{
    ac4_input_add_mouse_delta(dx,dy,0);}
- (void)setMouseButton:(NSInteger)i down:(BOOL)d{
    [self setMouseButton:i down:d source:AC4_PAD_SRC_TOUCH];}
- (void)setMouseButton:(NSInteger)i down:(BOOL)d source:(int)source{
    if(d&&[self cancelSuppressed]){
        [self noteSuppressed:@"mouse click"];return;}
    ac4_input_set_mouse_button_source(source,(int)i,d);}
- (void)pushPad{ac4_input_set_pad_source(AC4_PAD_SRC_TOUCH,
    _padButtons,_lt,_rt,axis16(_lx),axis16(_ly),axis16(_rx),axis16(_ry));}
- (void)pushGCPad{ac4_input_set_pad_source(AC4_PAD_SRC_GC,
    _gButtons,_glt,_grt,axis16(_glx),axis16(_gly),
    axis16(_grx),axis16(_gry));}
- (void)setPadButton:(uint16_t)bit down:(BOOL)down{
    if(down)[self noteManualInput];
    if(down&&bit==AC4_PAD_A&&!(_padButtons&AC4_PAD_A))[self noteConfirm];
    if(down&&bit==AC4_PAD_B&&[self cancelSuppressed]){
        [self noteSuppressed:@"pad B"];return;}
    if(down)_padButtons|=bit;else _padButtons&=~bit;[self pushPad];}
- (void)setTriggerLeft:(uint8_t)lt right:(uint8_t)rt{
    /* Round9: touch LT/RT buttons only drove mouse buttons;
     * XInput triggers stayed 0 forever. */
    _lt=lt;_rt=rt;[self pushPad];}
- (void)clearTransient{
    /* Lifecycle/focus loss (Control Center, background, hiding
     * touch controls mid-hold): no stuck WASD/A/triggers on
     * resume. Connected mask survives in input_state. */
    _lx=_ly=_rx=_ry=0;_padButtons=0;_lt=_rt=0;
    _glx=_gly=_grx=_gry=_gLastRx=_gLastRy=0;
    _gButtons=0;_glt=_grt=0;_clearCount++;
    ac4_input_clear_transient();[self pushPad];[self pushGCPad];}
- (void)noteGuestEntry{
    /* Round9 launch flow: input gathered during shader building
     * (held buttons, look drag) must not land in the guest, and
     * the Uplay suppression clock starts here. */
    [self clearTransient];
    _bootTime=[NSDate date].timeIntervalSince1970;
    AC4Log(@"AC4 input: guest entry, transient cleared, "
           @"cancel suppressed 30s");
    /* Phase109 test-fast (Hamza): direct to the game cutscene
     * scene, skip menu time. Proven route only: the same
     * confirm (pad A + Space + Return) Hamza presses through
     * title press-any-key -> Animus menu -> start/continue ->
     * dialogs (host phase39/40 d-pad/A menu, device every
     * test). Pulse confirm every 3s from guest+18s, max 14
     * pulses / 60s window (phase110: Video53 pulses1-5
     * wasted on disclaimer/logo, manual cancel at +32s), then stop so scene/cutscene input
     * is never auto-pressed. Any manual input cancels at once
     * and the normal menu works exactly as before (fallback).
     * Not a video skip: guest logic runs the real scene. */
    /* Phase118: story seed present -> autostart stops at the
     * Animus menu. Blind 14-pulse route proved new-game:
     * pulses past title chose it and guest writes overwrote
     * the seed. Cap pulses title-only (6: disclaimer/logo
     * ate pulses 1-5 in Video53, first effective pulse is
     * title press-any-key); Hamza then picks Continue
     * manually. No seed = exact prior 14-pulse route.
     * Manual cancel unchanged either way. */
    BOOL storySeed=getenv("AC4_STORY_SEED")!=NULL;
    int autoCap=storySeed?6:14;
    AC4Log(@"AC4 autostart118: story_seed=%d pulse_cap=%d%@",
           storySeed,autoCap,
           storySeed?@" (title only, stop at Animus menu)":@"");
    _autoActive=YES;_autoPulses=0;
    for(int i=0;i<autoCap;i++){
        dispatch_after(dispatch_time(DISPATCH_TIME_NOW,
            (int64_t)((18.0+i*3.0)*NSEC_PER_SEC)),
            dispatch_get_main_queue(),^{
            if(!self->_autoActive)return;
            self->_autoPulse=YES;self->_autoPulses++;
            [self setPadButton:AC4_PAD_A down:YES];
            [self setKey:AC4_DIK_SPACE down:YES];
            [self setKey:AC4_DIK_RETURN down:YES];
            AC4Log(@"AC4 autostart: confirm pulse %d/%d",
                   self->_autoPulses,autoCap);
            dispatch_after(dispatch_time(DISPATCH_TIME_NOW,
                (int64_t)(0.3*NSEC_PER_SEC)),
                dispatch_get_main_queue(),^{
                self->_autoPulse=YES;
                [self setPadButton:AC4_PAD_A down:NO];
                [self setKey:AC4_DIK_SPACE down:NO];
                [self setKey:AC4_DIK_RETURN down:NO];
                self->_autoPulse=NO;
                if(self->_autoPulses>=autoCap&&self->_autoActive){
                    self->_autoActive=NO;
                    AC4Log(@"AC4 autostart: window done, manual control");}});
        });}}
- (void)setLeftStickX:(float)x y:(float)y{
    x=dz(x);y=dz(y);_lx=x;_ly=y;[self pushPad];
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
- (void)setRightStickX:(float)x y:(float)y{
    x=dz(x);y=dz(y);_rx=x;_ry=y;[self pushPad];
    [self addMouseDeltaX:(int32_t)(x*24) y:(int32_t)(-y*24)];}
- (void)setRightStickTouchX:(float)x y:(float)y{
    /* Round9 look-drag: pad axes only (VC already adds the mouse
     * delta); before, touch look never moved the XInput right
     * stick, so pad-mode camera was dead from touch. */
    _rx=dz(x);_ry=dz(y);[self pushPad];}
- (void)fillKeyboardState:(uint8_t[256])out{ac4_input_fill_keyboard(out);}
- (void)fillMouseState:(uint8_t[20])out{ac4_input_fill_mouse(out);}
/* ---- GCController (source 1) ---- */
- (void)installController:(GCController *)c{
    GCExtendedGamepad*g=c.extendedGamepad;if(!g)return;
    _controllerConnected=YES;
    ac4_input_set_pad_connected_source(AC4_PAD_SRC_GC,1);
    AC4Log(@"AC4 controller connected: %@",c.vendorName);
    g.valueChangedHandler=^(GCExtendedGamepad*pad,GCControllerElement*e){
        AC4Input*in=AC4Input.shared;
        float lx=dz(pad.leftThumbstick.xAxis.value);
        float ly=dz(pad.leftThumbstick.yAxis.value);
        float rx=dz(pad.rightThumbstick.xAxis.value);
        float ry=dz(pad.rightThumbstick.yAxis.value);
        in->_glx=lx;in->_gly=ly;in->_grx=rx;in->_gry=ry;
        /* WASD/arrows shaping on the GC key source. */
        [in setKey:AC4_DIK_W down:ly>0.4f source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_S down:ly<-0.4f source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_A down:lx<-0.4f source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_D down:lx>0.4f source:AC4_PAD_SRC_GC];
        /* Right-stick mouse delta only when the stick actually
         * moved: valueChanged fires for every element, so a
         * button press with the stick held used to jump the
         * camera by a full delta. */
        if(rx!=in->_gLastRx||ry!=in->_gLastRy){
            [in addMouseDeltaX:(int32_t)(rx*24) y:(int32_t)(-ry*24)];
            in->_gLastRx=rx;in->_gLastRy=ry;}
        BOOL bSuppressed=pad.buttonB.pressed&&[in cancelSuppressed];
        if(bSuppressed&&!(in->_gButtons&AC4_PAD_B))
            [in noteSuppressed:@"GC pad B"];
        if(pad.buttonA.pressed&&!(in->_gButtons&AC4_PAD_A))
            [in noteConfirm];
        [in setKey:AC4_DIK_SPACE down:pad.buttonA.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_E down:pad.buttonX.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_Q down:pad.buttonY.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_LCTRL down:pad.buttonB.pressed&&!bSuppressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_LSHIFT
            down:pad.leftTrigger.pressed||pad.leftShoulder.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_F down:pad.rightShoulder.pressed
            source:AC4_PAD_SRC_GC];
        [in setMouseButton:0 down:pad.rightTrigger.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_RETURN down:pad.buttonMenu.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_TAB down:pad.buttonOptions.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_UP down:pad.dpad.up.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_DOWN down:pad.dpad.down.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_LEFT down:pad.dpad.left.pressed
            source:AC4_PAD_SRC_GC];
        [in setKey:AC4_DIK_RIGHT down:pad.dpad.right.pressed
            source:AC4_PAD_SRC_GC];
        uint16_t b=0;
        if(pad.buttonA.pressed)b|=0x1000;
        if(pad.buttonB.pressed&&!bSuppressed)b|=0x2000;
        if(pad.buttonX.pressed)b|=0x4000; if(pad.buttonY.pressed)b|=0x8000;
        if(pad.leftShoulder.pressed)b|=0x0100;
        if(pad.rightShoulder.pressed)b|=0x0200;
        if(pad.buttonOptions.pressed)b|=0x0020;
        if(pad.buttonMenu.pressed)b|=0x0010;
        if(pad.dpad.up.pressed)b|=0x0001; if(pad.dpad.down.pressed)b|=0x0002;
        if(pad.dpad.left.pressed)b|=0x0004; if(pad.dpad.right.pressed)b|=0x0008;
        if(pad.leftThumbstickButton.pressed)b|=0x0040;
        if(pad.rightThumbstickButton.pressed)b|=0x0080;
        in->_gButtons=b;
        in->_glt=(uint8_t)(pad.leftTrigger.value*255);
        in->_grt=(uint8_t)(pad.rightTrigger.value*255);
        [in pushGCPad];};}
/* ---- GCKeyboard / GCMouse (source 1, round9) ---- */
- (void)installKeyboard:(GCKeyboard *)kb{
    GCKeyboardInput*in=kb.keyboardInput;if(!in)return;
    AC4Log(@"AC4 keyboard connected");
    in.keyChangedHandler=^(GCKeyboardInput*input,GCControllerButtonInput*key,
                           GCKeyCode keyCode,BOOL pressed){
        uint8_t dik=0;
        /* Round14 CI fix: GCKeyCode* are extern constants,
         * not integer constant expressions on Xcode 26.6
         * (run 50930962578), so switch cases do not compile.
         * If-else chain, exact same mapping/default return. */
        if(keyCode==GCKeyCodeEscape)dik=AC4_DIK_ESC;
        else if(keyCode==GCKeyCodeOne)dik=AC4_DIK_1;
        else if(keyCode==GCKeyCodeKeyW)dik=AC4_DIK_W;
        else if(keyCode==GCKeyCodeKeyA)dik=AC4_DIK_A;
        else if(keyCode==GCKeyCodeKeyS)dik=AC4_DIK_S;
        else if(keyCode==GCKeyCodeKeyD)dik=AC4_DIK_D;
        else if(keyCode==GCKeyCodeKeyE)dik=AC4_DIK_E;
        else if(keyCode==GCKeyCodeKeyQ)dik=AC4_DIK_Q;
        else if(keyCode==GCKeyCodeKeyF)dik=AC4_DIK_F;
        else if(keyCode==GCKeyCodeKeyM)dik=AC4_DIK_M;
        else if(keyCode==GCKeyCodeSpacebar)dik=AC4_DIK_SPACE;
        else if(keyCode==GCKeyCodeLeftShift||
                keyCode==GCKeyCodeRightShift)dik=AC4_DIK_LSHIFT;
        else if(keyCode==GCKeyCodeLeftControl||
                keyCode==GCKeyCodeRightControl)dik=AC4_DIK_LCTRL;
        else if(keyCode==GCKeyCodeReturnOrEnter)dik=AC4_DIK_RETURN;
        else if(keyCode==GCKeyCodeTab)dik=AC4_DIK_TAB;
        else if(keyCode==GCKeyCodeDeleteOrBackspace)dik=AC4_DIK_BACK;
        else if(keyCode==GCKeyCodeUpArrow)dik=AC4_DIK_UP;
        else if(keyCode==GCKeyCodeDownArrow)dik=AC4_DIK_DOWN;
        else if(keyCode==GCKeyCodeLeftArrow)dik=AC4_DIK_LEFT;
        else if(keyCode==GCKeyCodeRightArrow)dik=AC4_DIK_RIGHT;
        else return;
        [AC4Input.shared setKey:dik down:pressed
            source:AC4_PAD_SRC_GC];};}
- (void)installMouse:(GCMouse *)m{
    GCMouseInput*in=m.mouseInput;if(!in)return;
    AC4Log(@"AC4 mouse connected");
    in.mouseMovedHandler=^(GCMouseInput*input,float dx,float dy){
        [AC4Input.shared addMouseDeltaX:(int32_t)(dx*2)
            y:(int32_t)(-dy*2)];};
    in.leftButton.pressedChangedHandler=
        ^(GCControllerButtonInput*b,float v,BOOL pressed){
        [AC4Input.shared setMouseButton:0 down:pressed
            source:AC4_PAD_SRC_GC];};
    in.rightButton.pressedChangedHandler=
        ^(GCControllerButtonInput*b,float v,BOOL pressed){
        [AC4Input.shared setMouseButton:1 down:pressed
            source:AC4_PAD_SRC_GC];};
    if(in.middleButton)in.middleButton.pressedChangedHandler=
        ^(GCControllerButtonInput*b,float v,BOOL pressed){
        [AC4Input.shared setMouseButton:2 down:pressed
            source:AC4_PAD_SRC_GC];};}
- (void)startControllerMonitoring{
    NSNotificationCenter*nc=NSNotificationCenter.defaultCenter;
    [nc addObserverForName:GCControllerDidConnectNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*n){
        [self installController:(GCController *)n.object];}];
    [nc addObserverForName:GCControllerDidDisconnectNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*n){
        /* Round9: only the GC source disconnects; the touch pad
         * (phase72) stays connected. GC keys/buttons cleared so
         * nothing sticks. */
        self->_glx=self->_gly=self->_grx=self->_gry=0;
        self->_gLastRx=self->_gLastRy=0;
        self->_gButtons=0;self->_glt=self->_grt=0;
        ac4_input_clear_key_source(AC4_PAD_SRC_GC);
        ac4_input_set_pad_connected_source(AC4_PAD_SRC_GC,0);
        self->_controllerConnected=GCController.controllers.count>0;
        for(GCController*c in GCController.controllers)
            [self installController:c];
        AC4Log(@"AC4 controller disconnected, remaining=%lu",
               (unsigned long)GCController.controllers.count);}];
    [nc addObserverForName:GCKeyboardDidConnectNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*n){
        [self installKeyboard:(GCKeyboard *)n.object];}];
    [nc addObserverForName:GCKeyboardDidDisconnectNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*n){
        ac4_input_clear_key_source(AC4_PAD_SRC_GC);}];
    [nc addObserverForName:GCMouseDidConnectNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*n){
        [self installMouse:(GCMouse *)n.object];}];
    [nc addObserverForName:GCMouseDidDisconnectNotification object:nil
        queue:NSOperationQueue.mainQueue usingBlock:^(NSNotification*n){
        ac4_input_clear_key_source(AC4_PAD_SRC_GC);}];
    /* Round9: devices already connected at launch never fire a
     * connect notification; install handlers for them now. */
    for(GCController*c in GCController.controllers)
        [self installController:c];
    if(GCKeyboard.coalescedKeyboard)
        [self installKeyboard:GCKeyboard.coalescedKeyboard];
    if(GCMouse.current)[self installMouse:GCMouse.current];
    /* Phase 72: touch pad connected from boot, so the guest's
     * XInput menu path (A confirm / B back / d-pad, host-proven
     * phase39/40) is live without a physical controller. Before,
     * pad_connected was GC-only and touch A=Space/B=Ctrl/no-Esc
     * could not confirm or back out of the Uplay YES/NO dialog.
     * Round9: _bootTime (Uplay window) is set at guest entry,
     * not here; see noteGuestEntry. */
    ac4_input_set_pad_connected(1);[self pushPad];}
@end
