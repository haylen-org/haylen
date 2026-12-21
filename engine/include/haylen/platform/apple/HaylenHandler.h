#pragma once

#import <Foundation/Foundation.h>

#import "VarnDataView.h"

NS_ASSUME_NONNULL_BEGIN

// Answers a call of the app once. The result is any JSON value, with NSData values anywhere inside that cross as byte buffers and VarnDataView values that cross as data views, and a failed call passes a message or a dictionary with message, code and data.
typedef void (^NS_SWIFT_SENDABLE HaylenReply)(BOOL ok, id _Nullable result);

// Runs on the main queue when the app cancels a call or its timeout passes, so the handler can stop working on it.
typedef void (^NS_SWIFT_UI_ACTOR HaylenCancel)(void);

// Answers the calls of one method on the main queue with the parameters of the app, where bytes arrive as NSData values and data views as VarnDataView values that share the memory of the app, and replies once, at once or later from any thread. It returns the block that stops the work of the call when the app gives it up, or `nil` for work that cannot stop.
typedef HaylenCancel _Nullable (^NS_SWIFT_UI_ACTOR HaylenHandler)(id params, HaylenReply reply);

NS_ASSUME_NONNULL_END
