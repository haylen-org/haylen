#include <gtest/gtest.h>

#include <optional>

#include "haylen/core/Engine.hpp"
#include "haylen/text/TrueTypeFont.hpp"
#include "runtime/SystemFontReader.hpp"
#include "runtime/windows/Fonts.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform::windows {

// Every Windows system ships faces for Chinese in the fonts folder, which the fallback of DirectWrite names by file and index.
TEST(WindowsFontsTest, FindsTheFileOfTheFaceOfAChineseCharacter) {
    const std::optional<SystemFont> found = Fonts::find(U'中');
    ASSERT_TRUE(found.has_value());
    EXPECT_TRUE(std::filesystem::exists(found->file));

    test::EngineFixture fixture;
    text::TrueTypeFont font(fixture.engine().getGraphics(), SystemFontReader::read(*found), {.face = found->face});
    EXPECT_TRUE(font.hasGlyph(U'中'));
}

} // namespace haylen::platform::windows
