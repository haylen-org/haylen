#import "runtime/apple/Strings.hpp"

#include <string>

#include "haylen/core/Utf8.hpp"

namespace haylen::platform::apple {

NSString* Strings::toNSString(std::string_view text) {
    const std::string valid = core::Utf8::toValid(text);
    return [[NSString alloc] initWithBytes:valid.data() length:valid.size() encoding:NSUTF8StringEncoding];
}

} // namespace haylen::platform::apple
