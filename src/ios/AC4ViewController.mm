/* Metal view + first-launch bake overlay + settings + touch layout.
 * Layout skeleton (phase 28): left stick, right look-drag area,
 * buttons mapped to DIK/mouse via AC4Input. Positions are fractions
 * of the safe area so iPhone/iPad share one layout. */
#import "AC4ViewController.h"
#import "AC4Settings.h"
#import "AC4Input.h"
#import "AC4Perf.h"
#import "AC4Game.h"
#import "AC4Log.h"
#import <QuartzCore/CAMetalLayer.h>
#include "../metal/metal_backend.h"

@interface AC4MetalView : UIView @end
@implementation AC4MetalView
+ (Class)layerClass{return CAMetalLayer.class;}
@end

@interface AC4ViewController () <UIGestureRecognizerDelegate>
@end
@implementation AC4ViewController{
    UIProgressView *_bakeBar; UILabel *_bakeLabel,*_perfLabel;
    UIView *_touchLayer,*_stickView; UIButton *_gear;
    NSTimer *_perfTimer; CGPoint _lookLast; BOOL _looking;
    dispatch_source_t _pressureSource;
    int _lifecycleEvents,_thermalEvents,_memWarnings; /* round9 */
}
- (void)loadView{self.view=[AC4MetalView new];}
- (CAMetalLayer *)metalLayer{return (CAMetalLayer *)self.view.layer;}
- (void)viewDidLoad{[super viewDidLoad];
    /* Phase 60: black bars, not navy (Hamza 0.58 photo 2 was
     * the navy view showing around the green rect). Swapchain
     * is 1920x1080 pinned by present; resize-aspect letterboxes
     * it correctly on wider phones instead of stretch/crop. */
    self.view.backgroundColor=UIColor.blackColor;
    CAMetalLayer *layer=self.metalLayer;
    layer.pixelFormat=MTLPixelFormatBGRA8Unorm;
    layer.opaque=YES;
    layer.contentsGravity=kCAGravityResizeAspect;
    layer.framebufferOnly=NO; /* backend blits swapchain into drawable */
    /* Phase 60 lifecycle: stop GPU submission in background
     * (0.58 log repeated BackgroundExecutionNotPermitted). */
    NSNotificationCenter *nc=NSNotificationCenter.defaultCenter;
    [nc addObserver:self selector:@selector(appResignActive)
        name:UIApplicationWillResignActiveNotification object:nil];
    [nc addObserver:self selector:@selector(appBecomeActive)
        name:UIApplicationDidBecomeActiveNotification object:nil];
    [nc addObserver:self selector:@selector(appEnterBackground)
        name:UIApplicationDidEnterBackgroundNotification object:nil];
    [nc addObserver:self selector:@selector(appEnterForeground)
        name:UIApplicationWillEnterForegroundNotification object:nil];
    /* Round9 thermal: counted/logged, no behaviour change (no
     * proven thermal throttle to apply; verdict carries state). */
    [nc addObserver:self selector:@selector(thermalChanged)
        name:NSProcessInfoThermalStateDidChangeNotification object:nil];
    [self applyDrawableSize];
    ac4_metal_set_drawable_source((__bridge void *)layer);
    [AC4Input.shared startControllerMonitoring];
    [self buildBakeOverlay];[self buildTouchLayer];[self buildChrome];
    AC4Game.shared.bakeProgress=^(float f,NSString *stage){
        dispatch_async(dispatch_get_main_queue(),^{
            /* Round10 progress truth: f<0 = stage label only
             * (recipes prebuild has no honest percent); same-stage
             * progress never goes backwards (worker callbacks race
             * into the main queue). */
            static NSString *lastStage=nil; static float lastF=0;
            static int lastPct=-1; /* round27 coalesce */
            if(f<0){self->_bakeLabel.text=stage;
                self->_bakeBar.alpha=0;self->_bakeLabel.alpha=1;
                lastStage=stage;lastF=0;lastPct=-1;return;}
            float ff=f; /* round11 CI fix: f is block-captured */
            if([stage isEqualToString:lastStage]&&ff<lastF&&ff<1.0f)
                ff=lastF;
            /* Round27: shader build fires progress every 16 of
             * 14194 (~887 main-queue blocks); the label only shows
             * whole percent, so same stage+percent is a no-op UI
             * update. Stage change / 100% always go through. */
            int pct=(int)(ff*100.0f);
            if(ff<1.0f&&pct==lastPct&&[stage isEqualToString:lastStage])
                return;
            lastStage=stage;lastF=ff;lastPct=(ff>=1.0f)?-1:pct;
            self->_bakeBar.progress=ff;
            self->_bakeLabel.text=[NSString stringWithFormat:@"%@ %.0f%%",stage,ff*100];
            if(ff>=1.0f){self->_bakeBar.progress=1.0f;lastF=0;
                /* Phase 62: building done -> line hides before
                 * guest first frame; never over disclaimer/menu. */
                self->_bakeBar.alpha=0;self->_bakeLabel.alpha=0;}
            else{self->_bakeBar.alpha=1;self->_bakeLabel.alpha=1;}
            });};
    /* Phase 58 crash guard: memory warning + dispatch-source
     * pressure evict Metal caches before jetsam; guest resources
     * stay alive. RAM was climbing ~55MB/2s in 0.56 streaming. */
    _pressureSource=dispatch_source_create(
        DISPATCH_SOURCE_TYPE_MEMORYPRESSURE,0,
        DISPATCH_MEMORYPRESSURE_WARN|DISPATCH_MEMORYPRESSURE_CRITICAL,
        dispatch_get_global_queue(QOS_CLASS_UTILITY,0));
    dispatch_source_set_event_handler(_pressureSource,^{
        unsigned long flags=dispatch_source_get_data(self->_pressureSource);
        int level=(flags&DISPATCH_MEMORYPRESSURE_CRITICAL)?2:1;
        ac4_metal_memory_pressure(level);});
    dispatch_resume(_pressureSource);
    [AC4Game.shared start];
    _perfTimer=[NSTimer scheduledTimerWithTimeInterval:1.0 target:self
        selector:@selector(perfTick) userInfo:nil repeats:YES];
    _perfTimer.tolerance=0.25; /* round27: coalesce wakeups */
}
- (void)appResignActive{ac4_metal_set_background(1);
    /* Round9 (bazomba resume lesson): Control Center / call /
     * background must not leave held keys/sticks/triggers stuck
     * in the guest on resume. */
    [AC4Input.shared clearTransient];_lifecycleEvents++;
    AC4Log(@"AC4 lifecycle willResignActive events=%d clears=%d",
           _lifecycleEvents,AC4Input.shared.clearCount);}
- (void)appBecomeActive{ac4_metal_set_background(0);
    _lifecycleEvents++;
    /* Round9 drawable-loss recovery: re-assert drawable size
     * after foreground (present also re-asserts vs swap tex). */
    [self applyDrawableSize];
    AC4Log(@"AC4 lifecycle didBecomeActive events=%d thermal=%ld",
           _lifecycleEvents,
           (long)NSProcessInfo.processInfo.thermalState);}
- (void)appEnterBackground{ac4_metal_set_background(1);
    [AC4Input.shared clearTransient];_lifecycleEvents++;
    AC4Log(@"AC4 lifecycle didEnterBackground events=%d",
           _lifecycleEvents);}
- (void)appEnterForeground{_lifecycleEvents++;
    AC4Log(@"AC4 lifecycle willEnterForeground events=%d",
           _lifecycleEvents);}
- (void)thermalChanged{_thermalEvents++;
    AC4Log(@"AC4 lifecycle thermal=%ld events=%d",
           (long)NSProcessInfo.processInfo.thermalState,
           _thermalEvents);}
- (void)applyDrawableSize{
    CGFloat scale=UIScreen.mainScreen.nativeScale;
    CGSize s=self.view.bounds.size;
    CGFloat rs=AC4Settings.shared.renderScalePct/100.0;
    /* Round27: viewDidLayoutSubviews fires for alert/safe-area
     * changes too; re-setting an unchanged drawableSize makes
     * CAMetalLayer drop its drawable pool. Present already guards
     * its re-assert the same way (metal_backend_apple). */
    CGSize want=CGSizeMake(MAX(320,s.width*scale*rs),
                           MAX(240,s.height*scale*rs));
    if(self.metalLayer.contentsScale!=scale)
        self.metalLayer.contentsScale=scale;
    if(!CGSizeEqualToSize(self.metalLayer.drawableSize,want))
        self.metalLayer.drawableSize=want;}
- (void)viewDidLayoutSubviews{[super viewDidLayoutSubviews];
    [self applyDrawableSize];[self layoutTouch];}
- (void)didReceiveMemoryWarning{[super didReceiveMemoryWarning];
    _memWarnings++;
    AC4Log(@"AC4 lifecycle memoryWarning x%d",_memWarnings);
    ac4_metal_memory_pressure(1);}
- (BOOL)prefersStatusBarHidden{return YES;}
- (UIInterfaceOrientationMask)supportedInterfaceOrientations{
    return UIInterfaceOrientationMaskLandscape;}
- (void)perfTick{BOOL showPerf=AC4Settings.shared.showPerfOverlay;
    _perfLabel.hidden=!showPerf;
    /* Round27: building the perf line (stats+footprint+avail+
     * pipelines, ~40 fields) every second even when hidden was
     * pure main-thread waste; heartbeat below still runs. */
    if(showPerf)_perfLabel.text=AC4Perf.shared.line;
    static Ac4MetalStats st;ac4_metal_stats(&st); /* 1.30 launch-crash fix: 396048 B stats struct must not sit on main-thread stack (see AC4Perf line) */
    /* Phase 60 heartbeat: last-known state survives a kill with
     * no signal (0.58 stopped after Present #329, no crash
     * line); next launch reports this stage. */
    { char hb[320];
      /* Phase 63: heartbeat carries RAM/avail + live pipelines so
       * a silent kill at a transition reports memory state, not
       * just presents (0.61 died ram401 gpu92 cb err0). */
      snprintf(hb,sizeof hb,
        "heartbeat presents=%llu draws=%llu indexed=%llu bg=%llu/%llu cb=%llu err=%llu tout=%llu gpu=%lluMB ram=%lluMB avail=%lluMB pipe=%u",
        (unsigned long long)st.presents,(unsigned long long)st.draws,
        (unsigned long long)st.draw_indexed,
        (unsigned long long)st.background_presents,
        (unsigned long long)st.background_discards,
        (unsigned long long)st.cb_inflight,
        (unsigned long long)st.cb_errors,
        (unsigned long long)st.cb_timeouts,
        (unsigned long long)st.gpu_alloc_mb,
        (unsigned long long)(AC4Perf.physFootprintBytes>>20),
        (unsigned long long)(AC4Perf.availableMemoryBytes>>20),
        ac4_metal_live_pipelines());
      AC4StageHeartbeat(hb); }
    /* Phase 62: real pixels (Bink Draw(6), indexed still 0) hide
     * the line; it only shows while building (progress<1). */
    if((st.draws>0||_bakeBar.progress>=1.0f)&&_bakeLabel.alpha>0)
        [UIView animateWithDuration:0.4 animations:^{
            self->_bakeBar.alpha=0;self->_bakeLabel.alpha=0;}];
    /* Round27: z-order is fixed once in buildChrome; the old
     * per-second bringSubviewToFront x3 only invalidated layout. */}
/* ---- bake overlay ---- */
- (void)buildBakeOverlay{
    _bakeLabel=[UILabel new];_bakeLabel.textColor=UIColor.whiteColor;
    _bakeLabel.textAlignment=NSTextAlignmentCenter;
    _bakeLabel.text=@"Building shaders…";_bakeLabel.translatesAutoresizingMaskIntoConstraints=NO;
    _bakeBar=[UIProgressView new];_bakeBar.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:_bakeLabel];[self.view addSubview:_bakeBar];
    [NSLayoutConstraint activateConstraints:@[
        [_bakeBar.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [_bakeBar.centerYAnchor constraintEqualToAnchor:self.view.centerYAnchor],
        [_bakeBar.widthAnchor constraintEqualToAnchor:self.view.widthAnchor multiplier:0.6],
        [_bakeLabel.centerXAnchor constraintEqualToAnchor:self.view.centerXAnchor],
        [_bakeLabel.leadingAnchor constraintGreaterThanOrEqualToAnchor:self.view.leadingAnchor constant:16],
        [_bakeLabel.trailingAnchor constraintLessThanOrEqualToAnchor:self.view.trailingAnchor constant:-16],
        [_bakeLabel.bottomAnchor constraintEqualToAnchor:_bakeBar.topAnchor constant:-12]]];
}
/* ---- chrome: perf + settings button ---- */
- (void)buildChrome{
    _perfLabel=[UILabel new];_perfLabel.textColor=UIColor.greenColor;
    _perfLabel.font=[UIFont monospacedSystemFontOfSize:11 weight:UIFontWeightRegular];
    _perfLabel.translatesAutoresizingMaskIntoConstraints=NO;
    [self.view addSubview:_perfLabel];
    UIButton *gear=_gear=[UIButton buttonWithType:UIButtonTypeSystem];
    [gear setTitle:@"⚙" forState:UIControlStateNormal];
    gear.titleLabel.font=[UIFont systemFontOfSize:24];
    gear.translatesAutoresizingMaskIntoConstraints=NO;
    [gear addTarget:self action:@selector(showSettings)
        forControlEvents:UIControlEventTouchUpInside];
    [self.view addSubview:gear];
    UILayoutGuide *g=self.view.safeAreaLayoutGuide;
    [NSLayoutConstraint activateConstraints:@[
        [_perfLabel.topAnchor constraintEqualToAnchor:g.topAnchor constant:4],
        [_perfLabel.leadingAnchor constraintEqualToAnchor:g.leadingAnchor constant:8],
        [gear.topAnchor constraintEqualToAnchor:g.topAnchor constant:2],
        [gear.trailingAnchor constraintEqualToAnchor:g.trailingAnchor constant:-8]]];
    /* Round27: bake overlay above touch layer, perf above bake,
     * fixed once (labels/progress are non-interactive, gear stays
     * tappable underneath at its corner). */
    [self.view bringSubviewToFront:_bakeBar];
    [self.view bringSubviewToFront:_bakeLabel];
    [self.view bringSubviewToFront:_perfLabel];
}
- (void)showSettings{
    AC4Settings *s=AC4Settings.shared;
    /* Round9 truthful settings: preset values (guest display
     * size, budgets, tex/fx) are consumed at boot only -- the
     * old handler re-exported env + resized the drawable as if
     * live, but bootshims caches display size, metal cfg is
     * init-time, and present re-asserts drawableSize from the
     * swapchain every frame. Say next-launch, persist only.
     * Medium/High are clamped to Low on <5GB (phase78); label
     * and disable them there instead of silently doing Low. */
    BOOL smallRAM=AC4Settings.physicalMemoryBytes<(5ULL<<30);
    UIAlertController *a=[UIAlertController
        alertControllerWithTitle:@"AC4 Settings"
        message:[s.summary stringByAppendingString:
            @"\nPreset changes apply next launch. FPS uncapped "
             @"(present-bound)."]
        preferredStyle:UIAlertControllerStyleActionSheet];
    NSArray *names=@[@"Auto (RAM)",@"Low — 2 GB cap",
        smallRAM?@"Medium (needs 6 GB+)":@"Medium",
        smallRAM?@"High (needs 8 GB+)":@"High"];
    for(NSInteger i=0;i<4;i++){
        UIAlertAction *act=[UIAlertAction actionWithTitle:names[i]
            style:UIAlertActionStyleDefault handler:^(UIAlertAction *x){
            [s applyPreset:(AC4Preset)i];
            AC4Log(@"AC4 settings: preset %ld saved, applies "
                   @"next launch",(long)i);}];
        if(smallRAM&&i>=2)act.enabled=NO;
        [a addAction:act];}
    [a addAction:[UIAlertAction actionWithTitle:
        s.touchControlsVisible?@"Hide touch controls":@"Show touch controls"
        style:UIAlertActionStyleDefault handler:^(UIAlertAction *x){
        s.touchControlsVisible=!s.touchControlsVisible;[s save];
        /* Round9: hiding mid-hold never fires btnUp. */
        if(!s.touchControlsVisible)[AC4Input.shared clearTransient];
        self->_touchLayer.hidden=!s.touchControlsVisible;}]];
    /* Round27: showPerfOverlay was persisted/defaulted but had no
     * UI anywhere, so the perf line could never be turned off.
     * Live toggle: perfTick re-reads it every second. */
    [a addAction:[UIAlertAction actionWithTitle:
        s.showPerfOverlay?@"Hide perf overlay":@"Show perf overlay"
        style:UIAlertActionStyleDefault handler:^(UIAlertAction *x){
        s.showPerfOverlay=!s.showPerfOverlay;[s save];
        self->_perfLabel.hidden=!s.showPerfOverlay;}]];
    [a addAction:[UIAlertAction actionWithTitle:@"Cancel"
        style:UIAlertActionStyleCancel handler:nil]];
    a.popoverPresentationController.sourceView=self.view;
    /* Round27: iPad action-sheet popover needs a real anchor rect,
     * not the zero rect at the origin. */
    a.popoverPresentationController.sourceRect=_gear.frame;
    [self presentViewController:a animated:YES completion:nil];
}
/* ---- touch layout skeleton ---- */
/* Phase 72 touch pad: every button drives BOTH the keyboard shape
 * (DefaultBindings.map DIK) and the XInput pad shape, so menu
 * confirm/back/d-pad reach the guest whichever input mode it is
 * in. A=Space+Enter+A (confirm/YES), B=Esc+Backspace+B (back/NO),
 * d-pad=arrows+WASD+d-pad, Start=Enter+Start, Back=Tab+Back.
 * Before: A=Space only, B=Ctrl, no Esc/arrows, pad disconnected
 * without a GCController -- the Uplay YES/NO dialog and main menu
 * were uncontrollable (Hamza 0.70). */
typedef struct { const char *title; uint8_t dik; uint8_t dik2;
                 NSInteger mb; uint16_t pad; CGFloat fx, fy, d;
                 int8_t trig; } TouchBtn; /* trig: -1 none 0 LT 1 RT */
static const TouchBtn kTouchBtns[] = {
    {"A",  AC4_DIK_SPACE, AC4_DIK_RETURN, -1, AC4_PAD_A,     0.88,0.78,64,-1},
    {"B",  AC4_DIK_ESC,   AC4_DIK_BACK,   -1, AC4_PAD_B,     0.94,0.64,64,-1},
    {"X",  AC4_DIK_E,     0,              -1, AC4_PAD_X,     0.82,0.64,64,-1},
    {"Y",  AC4_DIK_Q,     0,              -1, AC4_PAD_Y,     0.88,0.50,64,-1},
    {"RT", 0,             0,               0, 0,             0.94,0.30,52,1},
    {"LT", 0,             0,               1, 0,             0.06,0.30,52,0},
    {"LB", AC4_DIK_LSHIFT,0,              -1, AC4_PAD_LB,    0.14,0.30,52,-1},
    {"RB", AC4_DIK_F,     0,              -1, AC4_PAD_RB,    0.86,0.30,52,-1},
    {"≡", AC4_DIK_RETURN,0,          -1, AC4_PAD_START, 0.50,0.08,52,-1},
    {"▦", AC4_DIK_TAB,   0,          -1, AC4_PAD_BACK,  0.42,0.08,52,-1},
    {"M",  AC4_DIK_M,     0,              -1, 0,             0.58,0.08,52,-1},
    {"↑", AC4_DIK_UP,    AC4_DIK_W,  -1, AC4_PAD_UP,    0.13,0.42,52,-1},
    {"↓", AC4_DIK_DOWN,  AC4_DIK_S,  -1, AC4_PAD_DOWN,  0.13,0.58,52,-1},
    {"←", AC4_DIK_LEFT,  AC4_DIK_A,  -1, AC4_PAD_LEFT,  0.05,0.50,52,-1},
    {"→", AC4_DIK_RIGHT, AC4_DIK_D,  -1, AC4_PAD_RIGHT, 0.21,0.50,52,-1},
};
- (UIButton *)touchButton:(NSInteger)idx{
    const TouchBtn *t=&kTouchBtns[idx];
    UIButton *b=[UIButton buttonWithType:UIButtonTypeCustom];
    [b setTitle:[NSString stringWithUTF8String:t->title]
        forState:UIControlStateNormal];
    b.backgroundColor=[UIColor colorWithWhite:1 alpha:0.18];
    b.layer.cornerRadius=t->d/2;b.tag=1000+idx;
    [b addTarget:self action:@selector(btnDown:)
        forControlEvents:UIControlEventTouchDown];
    [b addTarget:self action:@selector(btnUp:)
        forControlEvents:UIControlEventTouchUpInside|UIControlEventTouchUpOutside|
                         UIControlEventTouchCancel];
    [_touchLayer addSubview:b];return b;}
- (void)btnSet:(UIButton *)b down:(BOOL)down{
    const TouchBtn *t=&kTouchBtns[b.tag-1000];
    if(t->mb>=0)[AC4Input.shared setMouseButton:t->mb down:down];
    if(t->trig==0)[AC4Input.shared setTriggerLeft:down?255:0
        right:AC4Input.shared.touchRightTrigger];
    if(t->trig==1)[AC4Input.shared setTriggerLeft:
        AC4Input.shared.touchLeftTrigger right:down?255:0];
    if(t->dik)[AC4Input.shared setKey:t->dik down:down];
    if(t->dik2)[AC4Input.shared setKey:t->dik2 down:down];
    if(t->pad)[AC4Input.shared setPadButton:t->pad down:down];}
- (void)btnDown:(UIButton *)b{[self btnSet:b down:YES];}
- (void)btnUp:(UIButton *)b{[self btnSet:b down:NO];}
- (void)buildTouchLayer{
    _touchLayer=[UIView new];_touchLayer.frame=self.view.bounds;
    _touchLayer.autoresizingMask=UIViewAutoresizingFlexibleWidth|UIViewAutoresizingFlexibleHeight;
    _touchLayer.hidden=!AC4Settings.shared.touchControlsVisible;
    [self.view addSubview:_touchLayer];
    /* Right-half look drag (below buttons in z-order). */
    UIPanGestureRecognizer *look=[[UIPanGestureRecognizer alloc]
        initWithTarget:self action:@selector(lookPan:)];
    look.maximumNumberOfTouches=1;
    /* Round9 multi-touch: look pan must not cancel button
     * touches (hold A + drag look) nor fight the stick pan. */
    look.cancelsTouchesInView=NO;look.delegate=self;
    [_touchLayer addGestureRecognizer:look];
    for(NSInteger i=0;i<(NSInteger)(sizeof(kTouchBtns)/sizeof(kTouchBtns[0]));i++)
        [self touchButton:i];
    [self layoutTouch];
}
- (void)layoutTouch{
    if(!_touchLayer)return;CGRect b=self.view.bounds;
    for(UIView *v in _touchLayer.subviews){
        if(![v isKindOfClass:UIButton.class])continue;
        const TouchBtn *t=&kTouchBtns[v.tag-1000];
        CGFloat d=t->d;
        v.frame=CGRectMake(b.size.width*t->fx-d/2,b.size.height*t->fy-d/2,d,d);
        ((UIButton *)v).layer.cornerRadius=d/2;}
    /* left stick zone ring (round27: cached, was viewWithTag search per layout) */
    UIView *stick=_stickView;
    if(!stick){stick=_stickView=[UIView new];stick.tag=999;
        stick.backgroundColor=[UIColor colorWithWhite:1 alpha:0.10];
        stick.layer.borderColor=[UIColor colorWithWhite:1 alpha:0.35].CGColor;
        stick.layer.borderWidth=2;[_touchLayer insertSubview:stick atIndex:0];
        UIPanGestureRecognizer *p=[[UIPanGestureRecognizer alloc]
            initWithTarget:self action:@selector(stickPan:)];
        p.cancelsTouchesInView=NO;p.delegate=self;
        [stick addGestureRecognizer:p];}
    CGFloat d=140;
    stick.frame=CGRectMake(b.size.width*0.13-d/2,b.size.height*0.72-d/2,d,d);
    stick.layer.cornerRadius=d/2;
}
- (BOOL)gestureRecognizer:(UIGestureRecognizer *)g
    shouldRecognizeSimultaneouslyWithGestureRecognizer:
    (UIGestureRecognizer *)other{return YES;}
- (void)stickPan:(UIPanGestureRecognizer *)p{
    UIView *v=p.view;CGPoint t=[p translationInView:v];
    CGFloat r=v.bounds.size.width/2;
    float x=MAX(-1,MIN(1,t.x/r)),y=MAX(-1,MIN(1,-t.y/r));
    if(p.state==UIGestureRecognizerStateEnded||
       p.state==UIGestureRecognizerStateCancelled||
       p.state==UIGestureRecognizerStateFailed)x=y=0;
    [AC4Input.shared setLeftStickX:x y:y];}
- (void)lookPan:(UIPanGestureRecognizer *)p{
    CGPoint loc=[p locationInView:_touchLayer];
    CGPoint t=[p translationInView:_touchLayer];
    /* Round9: always consume translation -- returning early in
     * the left zone let it accumulate and jump the camera when
     * the finger crossed 40%. */
    [p setTranslation:CGPointZero inView:_touchLayer];
    if(p.state==UIGestureRecognizerStateEnded||
       p.state==UIGestureRecognizerStateCancelled||
       p.state==UIGestureRecognizerStateFailed){
        [AC4Input.shared setRightStickTouchX:0 y:0];return;}
    if(loc.x<_touchLayer.bounds.size.width*0.4)return; /* left = stick */
    [AC4Input.shared addMouseDeltaX:(int32_t)t.x*2 y:(int32_t)t.y*2];
    /* Pad-mode camera: drag velocity as right-stick axes. */
    [AC4Input.shared setRightStickTouchX:
        MAX(-1,MIN(1,t.x/24.0)) y:MAX(-1,MIN(1,-t.y/24.0))];}
@end
