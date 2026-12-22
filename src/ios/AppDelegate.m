#import "AppDelegate.h"
#import "AC4ViewController.h"
#import "AC4Log.h"
@implementation AppDelegate
- (BOOL)application:(UIApplication *)app
    didFinishLaunchingWithOptions:(NSDictionary *)opts{
    AC4LogStart(); /* Documents/ac4.log mirror, before anything else */
    self.window=[[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
    self.window.backgroundColor=UIColor.blackColor; /* round27: no flash before first frame */
    self.window.rootViewController=[AC4ViewController new];
    [self.window makeKeyAndVisible];
    return YES;}
- (UIInterfaceOrientationMask)application:(UIApplication *)app
    supportedInterfaceOrientationsForWindow:(UIWindow *)w{
    return UIInterfaceOrientationMaskLandscape;}
@end
