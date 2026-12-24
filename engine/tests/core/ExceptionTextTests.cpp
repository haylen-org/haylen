#include <gtest/gtest.h>

#include <filesystem>
#include <memory>
#include <new>
#include <optional>
#include <stdexcept>
#include <string>
#include <system_error>

#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Json.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::core {

// A person reads a sentence for every failure, also for the exceptions of the standard library, whose own texts are names of types.
class ExceptionTextTest : public ::testing::Test {};

TEST_F(ExceptionTextTest, SaysWhatTheStandardLibraryOnlyNames) {
    EXPECT_EQ(ExceptionText::describe(std::bad_alloc(), "The song \"theme.ogg\" did not load."), "The song \"theme.ogg\" did not load. " + std::string(ExceptionText::kNoMemory));
    EXPECT_EQ(ExceptionText::describe(std::runtime_error("The file ended early."), "The song did not load."), "The file ended early.");
    EXPECT_NE(ExceptionText::describe(std::bad_optional_access()).find("internal error"), std::string::npos);

    const std::filesystem::filesystem_error refused("rename", "saves/one.json", std::make_error_code(std::errc::permission_denied));
    const std::string text = ExceptionText::describe(refused);
    EXPECT_NE(text.find("saves/one.json"), std::string::npos) << text;
    EXPECT_EQ(text.find("filesystem error"), std::string::npos) << text;
}

// An asset whose decoder finds no memory names its file and what to do.
TEST_F(ExceptionTextTest, AnAssetWithoutMemoryNamesItsFile) {
    test::EngineFixture fixture{{{"content/huge.data", "x"}}};
    assets::Manager& assets = fixture.engine().getAssets();
    // clang-format off
    static_cast<void>(assets.addType<std::shared_ptr<int>, int, int>({
        .name = "huge",
        .normalize = [](const Json&) { return Json::object(); },
        .decode = [](assets::Manager::Request&) -> int { throw std::bad_alloc(); },
        .finalize = [](int value, const assets::Manager::Request&) { return std::make_shared<int>(value); },
    }, {}));
    // clang-format on

    try {
        static_cast<void>(assets.load<std::shared_ptr<int>>("huge", "huge.data"));
        FAIL() << "A decoder without memory made an asset.";
    } catch (const assets::LoadError& failure) {
        EXPECT_EQ(std::string(failure.what()), "The asset \"huge.data\" did not load. " + std::string(ExceptionText::kNoMemory));
    }
}

} // namespace haylen::core
