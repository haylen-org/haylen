#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cstddef>
#include <filesystem>
#include <format>
#include <fstream>
#include <iterator>
#include <map>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"
#include "support/LogListener.hpp"
#include "support/LuaFixture.hpp"
#include "support/TestPaths.hpp"

namespace haylen::lua {

// Plays every recipe of `docs/recipes`, whose page holds the whole `source/main.lua` of an app, and the first app of `docs/llms.txt` on the headless platform while a person presses keys and clicks around, so no page shows code that stops with an error.
class RecipeTest : public ::testing::Test {
  protected:
    // The guide for an AI and the pages of the recipes, without their index.
    [[nodiscard]] static std::vector<std::filesystem::path> getPages();

    // The Lua of the page, or nothing when the page holds none or more than one block of it.
    [[nodiscard]] static std::optional<std::string> readCode(const std::filesystem::path& page);

    // Plays the app until it quits, stops with an error or played every frame, and returns what went wrong, one line each.
    [[nodiscard]] static std::string play(const std::string& code);

    // Presses and releases one key after another and clicks at one place after another.
    static void press(test::LuaFixture& fixture, int frame);

  private:
    static constexpr int kFrames = 320;
    static constexpr int kPressFrames = 10;
    static constexpr std::array<std::string_view, 16> kKeys{"space", "right", "w", "up", "enter", "d", "left", "r", "s", "down", "a", "tab", "digit1", "p", "enter", "escape"};
};

std::vector<std::filesystem::path> RecipeTest::getPages() {
    std::vector<std::filesystem::path> pages{test::TestPaths::getDocs() / "llms.txt"};
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(test::TestPaths::getDocs() / "recipes")) {
        if (entry.path().extension() == ".md" && entry.path().filename() != "README.md") {
            pages.push_back(entry.path());
        }
    }

    std::ranges::sort(pages);
    return pages;
}

std::optional<std::string> RecipeTest::readCode(const std::filesystem::path& page) {
    static constexpr std::string_view kStart = "\n```lua\n";

    // A checkout of Windows may end its lines in two characters, which a stream of text reads as one.
    std::ifstream file(page);
    const std::string text{std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};

    const std::size_t start = text.find(kStart);
    if (start == std::string::npos || text.find(kStart, start + 1) != std::string::npos) {
        return std::nullopt;
    }

    const std::size_t first = start + kStart.size();
    const std::size_t end = text.find("\n```\n", first);
    return end == std::string::npos ? std::nullopt : std::optional(text.substr(first, end + 1 - first));
}

void RecipeTest::press(test::LuaFixture& fixture, int frame) {
    const int turn = frame / kPressFrames;
    const std::string_view key = kKeys[static_cast<std::size_t>(turn) % kKeys.size()];
    const int x = 200 + turn * 370 % 1500;
    const int y = 100 + turn * 530 % 900;
    if (frame % kPressFrames == 0) {
        fixture.runLua(std::format("require('haylen.input').emit({{{{type = 'keyDown', key = '{}'}}, {{type = 'mouseDown', button = 'left', x = {}, y = {}}}}})", key, x, y));
    } else if (frame % kPressFrames == kPressFrames - 2) {
        fixture.runLua(std::format("require('haylen.input').emit({{{{type = 'keyUp', key = '{}'}}, {{type = 'mouseUp', button = 'left', x = {}, y = {}}}}})", key, x + 4, y));
    }
}

std::string RecipeTest::play(const std::string& code) {
    std::string problems;
    // clang-format off
    test::LogListener listener([&problems](core::Log::Level level, std::string_view line) {
        if (level >= core::Log::Level::Warning) {
            problems += std::format("{}\n", line);
        }
    });
    // clang-format on

    test::LuaFixture fixture({{"source/main.lua", code}});
    if (code.find("haylen.graphics3d") != std::string::npos && fixture.engine().getError() == nullptr && !fixture.readPackages3D()) {
        problems += "The shader packages of 3D did not load.\n";
    }

    // A press of a button of the app may quit it, which ends the play.
    for (int frame = 0; frame < kFrames && !fixture.device().isClosed(); ++frame) {
        if (const core::AppError* error = fixture.engine().getError()) {
            problems += std::format("{}\n", error->getMessage());
            break;
        }

        press(fixture, frame);
        fixture.frames(1);
    }

    listener.stop();
    return problems;
}

TEST_F(RecipeTest, PlaysEveryRecipeOfTheDocsWithoutAnError) {
    const std::vector<std::filesystem::path> pages = getPages();
    ASSERT_GT(pages.size(), 1U);

    for (const std::filesystem::path& page : pages) {
        const std::string name = page.filename().generic_string();
        const std::optional<std::string> code = readCode(page);
        if (!code) {
            ADD_FAILURE() << std::format("The page \"{}\" needs exactly one block of Lua, the whole \"source/main.lua\".", name);
            continue;
        }

        const std::string problems = play(*code);
        EXPECT_TRUE(problems.empty()) << std::format("The app of the page \"{}\" does not play well:\n{}", name, problems);
    }
}

} // namespace haylen::lua
