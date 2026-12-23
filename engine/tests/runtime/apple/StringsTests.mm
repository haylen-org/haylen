#include <gtest/gtest.h>

#include <array>
#include <string_view>

#import "runtime/apple/Strings.hpp"

namespace haylen::platform::apple {

// Foundation answers nil for bytes that are not UTF-8, which ends the app once an announcement or a dictionary holds it.
TEST(AppleStringsTest, NeverAnswersNilForBytesThatAreNotUtf8) {
    NSString* text = Strings::toNSString(std::string_view("Go\xff on\xc3", 7));

    ASSERT_NE(text, nil);
    EXPECT_TRUE([text isEqualToString:@"Go� on�"]);
}

// The text keeps every character after a zero byte, which the conversions of C strings cut.
TEST(AppleStringsTest, KeepsTheCharactersAfterAZeroByte) {
    NSString* text = Strings::toNSString(std::string_view("a\0b", 3));

    EXPECT_EQ(text.length, 3u);
    EXPECT_EQ([text characterAtIndex:2], u'b');
}

// A person can type or paste half of a surrogate pair, for which Foundation gives no UTF-8 at all.
TEST(AppleStringsTest, KeepsTheTextAroundHalfOfASurrogatePair) {
    constexpr std::array<unichar, 5> kUnits{u'a', 0xD83D, u'b', 0xD83D, 0xDE00};
    NSString* text = [NSString stringWithCharacters:kUnits.data() length:kUnits.size()];

    EXPECT_EQ(Strings::toUtf8(text), "a\uFFFDb\U0001F600");
}

} // namespace haylen::platform::apple
