#include <gtest/gtest.h>

#include <string>
#include <string_view>
#include <utility>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/input/GamepadLabels.hpp"
#include "haylen/input/GlyphSetProvider.hpp"
#include "haylen/input/GlyphSets.hpp"
#include "haylen/input/GlyphSetsClient.hpp"
#include "haylen/input/Input.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::input {

// The sets of glyphs that plugins and the app add, which prompts ask for the pictures of the controls from the set added last to the first.
class GlyphSetsTest : public ::testing::Test {
  protected:
    // A set of the face buttons of gamepads, with a picture for each layout of labels, which answers nothing for other controls.
    class Pads final : public GlyphSetProvider {
      public:
        std::string_view find(const GlyphSetClient::Request& request) override {
            if (!request.binding.starts_with("button:")) {
                return {};
            }

            path = "glyphs/" + std::string(core::EnumNames<GamepadLabels>::name(request.labels)) + "/" + std::string(request.binding.substr(7)) + "-" + std::to_string(request.gamepad) + ".png";
            return path;
        }

        std::string path;
    };

    void SetUp() override {
        engine = &fixture.engine();
        sets = GlyphSetsClient(engine->findObject(core::Names::intern(GlyphSetsClient::kName)));
        lifetimes = core::LifetimesClient(engine->findObject(core::Names::intern(core::LifetimesClient::kName)));
        owner = lifetimes.create({.parent = 0, .next = nullptr});
    }

    void TearDown() override {
        lifetimes.end(owner);
    }

    [[nodiscard]] std::string find(std::string_view binding) const {
        return engine->getService<Input>().getGlyphSets().find({.binding = binding, .gamepad = 2, .labels = GamepadLabels::Shapes, .gamepadName = "Pad"});
    }

    Pads pads;
    test::EngineFixture fixture;
    core::Engine* engine = nullptr;
    GlyphSetsClient sets;
    core::LifetimesClient lifetimes;
    HaylenOwner owner{};
    core::LifetimeSource app;
};

// The set added last answers first, a control that no set knows has no glyph, and a set that left answers no more.
TEST_F(GlyphSetsTest, AsksTheSetAddedLastFirst) {
    const HaylenHandle handle = sets.add(pads.getClient(), owner);
    EXPECT_EQ(find("button:south"), "glyphs/shapes/south-2.png");
    EXPECT_EQ(find("key:space"), "");

    // clang-format off
    static_cast<void>(engine->getService<Input>().getGlyphSets().add([](const GlyphSets::Request& request) {
        return request.binding == "button:south" ? std::string("art/jump.png") : std::string();
    }, app.getLifetime()));
    // clang-format on
    EXPECT_EQ(find("button:south"), "art/jump.png");
    EXPECT_EQ(find("button:east"), "glyphs/shapes/east-2.png");

    app.end();
    EXPECT_EQ(find("button:south"), "glyphs/shapes/south-2.png");

    sets.remove(handle);
    EXPECT_EQ(find("button:south"), "");
    try {
        sets.remove(handle);
        ADD_FAILURE() << "A set that left was removed again.";
    } catch (const core::ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_STALE);
    }
}

// A plugin that draws prompts of its own reads the picture that the app added, with the labels of the gamepad that the prompt names.
TEST_F(GlyphSetsTest, FindsThePictureOfAControlForThePromptOfAPlugin) {
    static_cast<void>(sets.add(pads.getClient(), owner));
    EXPECT_EQ(sets.findGlyph("button:south", 2), "glyphs/unknown/south-2.png");
    EXPECT_EQ(sets.findGlyph("key:space", 1), "");
    for (const auto& [binding, gamepad] : {std::pair{"button:jump", 1U}, std::pair{"button:south", 0U}}) {
        try {
            static_cast<void>(sets.findGlyph(binding, gamepad));
            ADD_FAILURE() << "The prompt for " << binding << " of gamepad " << gamepad << " found a glyph.";
        } catch (const core::ContractError& error) {
            EXPECT_EQ(error.getResult(), HAYLEN_RESULT_INVALID);
        }
    }
}

} // namespace haylen::input
