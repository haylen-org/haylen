#pragma once

#import <Foundation/Foundation.h>

NS_ASSUME_NONNULL_BEGIN

// Hears an event of the engine on the main queue with its registered fields, as the table that scripts receive holds them, such as `message`, `file` and `line` of `appErrorRaised`.
typedef void (^NS_SWIFT_UI_ACTOR HaylenListener)(NSDictionary<NSString*, id>* fields);

NS_ASSUME_NONNULL_END
