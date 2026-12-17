#import "AppDelegate.h"
#import "AC4ViewController.h"
@implementation AppDelegate
- (BOOL)application:(UIApplication *)app
    didFinishLaunchingWithOptions:(NSDictionary *)opts{
    self.window=[[UIWindow alloc] initWithFrame:UIScreen.mainScreen.bounds];
    self.window.rootViewController=[AC4ViewController new];
    [self.window makeKeyAndVisible];
    return YES;}
- (UIInterfaceOrientationMask)application:(UIApplication *)app
    supportedInterfaceOrientationsForWindow:(UIWindow *)w{
    return UIInterfaceOrientationMaskLandscape;}
@end
