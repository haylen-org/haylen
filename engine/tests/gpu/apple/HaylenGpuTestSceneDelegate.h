#pragma once

#import <UIKit/UIKit.h>

NS_ASSUME_NONNULL_BEGIN

// The delegate of the scene of the GPU test app, which shows an empty window, starts its program once the scene is active and shows its results there when the app was launched to show them.
@interface HaylenGpuTestSceneDelegate : UIResponder <UIWindowSceneDelegate>

@property(nonatomic, strong, nullable) UIWindow* window;
@property(nonatomic) BOOL started;

@end

NS_ASSUME_NONNULL_END
