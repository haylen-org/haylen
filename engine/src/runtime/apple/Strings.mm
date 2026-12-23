#import "runtime/apple/Strings.hpp"

#include "haylen/core/Utf8.hpp"

namespace haylen::platform::apple {

NSString* Strings::toNSString(std::string_view text) {
    const std::string valid = core::Utf8::toValid(text);
    return [[NSString alloc] initWithBytes:valid.data() length:valid.size() encoding:NSUTF8StringEncoding];
}

std::string Strings::toUtf8(NSString* text) {
    NSData* const whole = [text dataUsingEncoding:NSUTF8StringEncoding];
    if (whole != nil) {
        return {static_cast<const char*>(whole.bytes), whole.length};
    }

    std::string output;
    const NSUInteger length = text.length;
    for (NSUInteger index = 0; index < length; ++index) {
        const unichar unit = [text characterAtIndex:index];
        const unichar next = index + 1 < length ? [text characterAtIndex:index + 1] : 0;
        if (CFStringIsSurrogateHighCharacter(unit) && CFStringIsSurrogateLowCharacter(next)) {
            core::Utf8::append(output, CFStringGetLongCharacterForSurrogatePair(unit, next));
            ++index;
        } else {
            const bool half = CFStringIsSurrogateHighCharacter(unit) || CFStringIsSurrogateLowCharacter(unit);
            core::Utf8::append(output, half ? core::Utf8::kReplacementCharacter : static_cast<char32_t>(unit));
        }
    }

    return output;
}

} // namespace haylen::platform::apple
