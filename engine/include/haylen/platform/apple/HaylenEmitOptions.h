#pragma once

#import <Foundation/Foundation.h>

// How an event of a plugin reaches the app. A retained event waits for the first listener of its name, such as the link that opened the app, which arrives before the app listens. The batched events of a name that arrive in one frame reach the app as one list in order, such as the readings of a sensor.
typedef NS_OPTIONS(NSUInteger, HaylenEmitOptions) {
    HaylenEmitOptionRetain = 1 << 0,
    HaylenEmitOptionBatched = 1 << 1,
} NS_SWIFT_NAME(HaylenEmitOptions);
