#include <gtest/gtest.h>

#include <string>
#include <string_view>

#include "core/WideText.hpp"

namespace haylen::core {

// Text of every plane of Unicode goes to the UTF-16 of Windows and back unchanged, and an instance reuses its buffer.
TEST(WideTextTest, ConvertsTextBothWaysAndReusesItsBuffer) {
    const std::string text = "Ol\xC3\xA1, \xE4\xB8\x96\xE7\x95\x8C \xF0\x9F\x98\x80";
    const std::wstring wide = WideText::toWide(text);
    EXPECT_EQ(wide, std::wstring(L"Ol\u00E1, \u4E16\u754C \U0001F600"));
    EXPECT_EQ(WideText::toUtf8(wide), text);
    EXPECT_EQ(WideText::toWide(std::string_view("a\0b", 3)).size(), 3U);
    EXPECT_TRUE(WideText::toWide("").empty());

    WideText converter;
    EXPECT_EQ(std::wstring_view(converter.convert("longer text")), L"longer text");
    EXPECT_EQ(std::wstring_view(converter.convert("short")), L"short");
    EXPECT_EQ(std::wstring_view(converter.convert("")), L"");
}

} // namespace haylen::core
