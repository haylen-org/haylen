#import "gpu/apple/HaylenGpuTestSceneDelegate.h"

#include "gpu/apple/GpuTestApp.hpp"

@implementation HaylenGpuTestSceneDelegate

// The program takes no input for minutes, so the app keeps the idle timer from starting the screen saver of tvOS or locking an iPhone, which would send the app to the background.
- (void)scene:(UIScene*)scene willConnectToSession:(UISceneSession*)session options:(UISceneConnectionOptions*)connectionOptions {
    UIApplication.sharedApplication.idleTimerDisabled = YES;
    self.window = [[UIWindow alloc] initWithWindowScene:(UIWindowScene*)scene];
    self.window.rootViewController = [[UIViewController alloc] init];
    [self.window makeKeyAndVisible];
}

// The program starts on the next turn of the main loop, after the system has shown the scene, and keeps the main thread until it returns, so it runs once even when the scene becomes active again.
- (void)sceneDidBecomeActive:(UIScene*)scene {
    if (self.started) {
        return;
    }

    self.started = YES;
    dispatch_async(dispatch_get_main_queue(), ^{
      const haylen::test::GpuTestApp::Results results = haylen::test::GpuTestApp::runProgram();
      [self showStatus:results.status text:[NSString stringWithUTF8String:results.text.c_str()]];
    });
}

// The labels carry the status and the text of the results as their accessibility labels, under the identifiers that the runner finds them by.
- (void)showStatus:(int)status text:(NSString*)text {
    UILabel* statusLabel = [[UILabel alloc] initWithFrame:CGRectMake(20, 60, 300, 40)];
    statusLabel.text = [NSString stringWithFormat:@"%d", status];
    statusLabel.accessibilityIdentifier = @"status";
    statusLabel.isAccessibilityElement = YES;

    UILabel* textLabel = [[UILabel alloc] initWithFrame:CGRectMake(20, 110, 300, 400)];
    textLabel.text = text;
    textLabel.numberOfLines = 0;
    textLabel.accessibilityIdentifier = @"results";
    textLabel.isAccessibilityElement = YES;

    [self.window.rootViewController.view addSubview:statusLabel];
    [self.window.rootViewController.view addSubview:textLabel];
}

@end
