#pragma once

#import <Foundation/Foundation.h>

#include <string>
#include <string_view>

namespace haylen::platform::apple {

// Turns the text of the engine and of the app into strings of Foundation.
class Strings final {
  public:
    // Foundation answers nil for bytes that are not UTF-8, which ends the app once a dictionary or an announcement holds it, so they become U+FFFD as they do for every system, which keeps the offsets of a selection in code points.
    [[nodiscard]] static NSString* toNSString(std::string_view text);

    // A string of Foundation may hold half of a surrogate pair, such as one that a person types by its code or pastes, for which it gives no UTF-8 at all, so that half becomes U+FFFD. No string is an empty text.
    [[nodiscard]] static std::string toUtf8(NSString* text);
};

} // namespace haylen::platform::apple
