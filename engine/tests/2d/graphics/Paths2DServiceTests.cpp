#include <gtest/gtest.h>

#include <array>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <memory>
#include <string>
#include <vector>

#include "PlatesPlugin.h"
#include "haylen/2d/graphics/Canvases2DClient.hpp"
#include "haylen/2d/graphics/DrawLists2DClient.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/Paths2DClient.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/PolygonShapes2DClient.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Stroke2D.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Math.hpp"
#include "haylen/math/Polygon2D.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Transform2D.hpp"
#include "support/AllocationTracker.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

// Plugins of every language keep paths through `haylen.graphics2d.Paths2D` and fill and stroke them through `haylen.graphics2d.DrawLists2D`, such as the plate of a plugin of C, which draws as the same path of C++ does and builds its triangles only when it changes.
class Paths2DServiceTest : public ::testing::Test {
  protected:
    void SetUp() override {
        fixture.frames(1);
        platesObject = fixture.engine().findObject(core::Names::intern(TEST_PLATES_SERVICE));
    }

    [[nodiscard]] const TestPlatesTable& getPlates() const {
        return *static_cast<const TestPlatesTable*>(platesObject.table);
    }

    [[nodiscard]] Renderer2D::Stats drawPlate() {
        // clang-format off
        return test::FrameRenderer::renderOnce(fixture, [this](core::Engine&) {
            drawn = getPlates().draw(platesObject.self, &failure);
        });
        // clang-format on
    }

    // The path that the plate of C describes.
    [[nodiscard]] static Path2D makePlate(float hole) {
        Path2D plate;
        plate.moveTo({0.0F, 0.0F});
        plate.lineTo({100.0F, 0.0F});
        plate.cubicTo({140.0F, 20.0F}, {140.0F, 60.0F}, {100.0F, 80.0F});
        plate.quadraticTo({50.0F, 100.0F}, {0.0F, 80.0F});
        plate.close();
        plate.arc({55.0F, 40.0F}, hole, 0.0F, math::Math::kTau);
        plate.close();
        return plate;
    }

    static void keep(void* user, HaylenString message, HaylenString) {
        static_cast<std::string*>(user)->assign(message.data, message.size);
    }

    test::EngineFixture fixture{{}, nullptr, {.appPlugins = {{.id = "c-plates", .entry = &haylen_plugin_c_plates}}}};
    HaylenObject platesObject{};
    std::string message;
    HaylenError failure{.user = &message, .write = &keep};
    HaylenResult drawn = HAYLEN_RESULT_FAILED;
    Paths2DClient paths = fixture.engine().getClient<Paths2DClient>();
    DrawLists2DClient lists = fixture.engine().getClient<DrawLists2DClient>();
};

TEST_F(Paths2DServiceTest, APluginDrawsAPathAsTheRendererDoes) {
    ASSERT_EQ(getPlates().make(platesObject.self, 0, 20.0F, &failure), HAYLEN_RESULT_OK) << message;
    const Renderer2D::Stats sent = drawPlate();
    ASSERT_EQ(drawn, HAYLEN_RESULT_OK) << message;

    const Path2D plate = makePlate(20.0F);
    // clang-format off
    const Renderer2D::Stats direct = test::FrameRenderer::renderOnce(fixture, [&plate](core::Engine& engine) {
        constexpr std::array<float, 2> kDashes{8.0F, 4.0F};
        const math::Transform2D place = math::Transform2D::translation({40.0F, 30.0F});
        Renderer2D& renderer = engine.getService<Renderer2D>();
        renderer.beginScreen();
        renderer.fillPath(plate, {.color = {0.4F, 0.5F, 0.6F, 1.0F}, .rule = math::Polygon2D::FillRule::EvenOdd}, {.transform = place});
        renderer.strokePath(plate, {.width = 3.0F, .join = Stroke2D::Join::Round, .cap = Stroke2D::Cap::Round, .dashes = kDashes}, {.transform = place});
    });
    // clang-format on
    EXPECT_GT(sent.vertices, 0U);
    EXPECT_EQ(sent.vertices, direct.vertices);
    EXPECT_EQ(sent.indices, direct.indices);
    EXPECT_EQ(sent.drawCalls, direct.drawCalls);

    HaylenRect bounds{};
    ASSERT_EQ(getPlates().measure(platesObject.self, &bounds, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(core::ContractValues::fromC(bounds), plate.getBounds());

    std::size_t outlines = 0;
    std::size_t points = 0;
    ASSERT_EQ(getPlates().count(platesObject.self, 0.5F, &outlines, &points, &failure), HAYLEN_RESULT_OK) << message;
    Path2D::Outlines lines;
    plate.flatten(0.5F, lines);
    EXPECT_EQ(outlines, 2U);
    EXPECT_EQ(points, lines.points.size());
}

// The first frame builds the fill and the stroke. The frames after it build and allocate nothing, also once the plugin gave the same commands again, and a hole of another size builds both once more in the list that was recorded before.
TEST_F(Paths2DServiceTest, AnUnchangedPathBuildsItsTrianglesOnce) {
    ASSERT_EQ(getPlates().make(platesObject.self, 0, 20.0F, &failure), HAYLEN_RESULT_OK) << message;
    EXPECT_EQ(drawPlate().pathBuilds, 2U);

    const Renderer2D& renderer = fixture.engine().getService<Renderer2D>();
    fixture.frames(3);
    EXPECT_EQ(renderer.getStats().pathBuilds, 0U);
    const std::size_t vertices = renderer.getStats().vertices;
    {
        const test::AllocationTracker tracker;
        fixture.frames(1);
        ASSERT_EQ(getPlates().cut(platesObject.self, 20.0F, &failure), HAYLEN_RESULT_OK) << message;
        fixture.frames(1);
        EXPECT_EQ(tracker.getTotal(), 0U);
    }

    EXPECT_EQ(renderer.getStats().pathBuilds, 0U);
    EXPECT_EQ(renderer.getStats().vertices, vertices);

    ASSERT_EQ(getPlates().cut(platesObject.self, 5.0F, &failure), HAYLEN_RESULT_OK) << message;
    fixture.frames(1);
    EXPECT_EQ(renderer.getStats().pathBuilds, 2U);
    EXPECT_NE(renderer.getStats().vertices, vertices);
    fixture.frames(1);
    EXPECT_EQ(renderer.getStats().pathBuilds, 0U);
    EXPECT_EQ(drawn, HAYLEN_RESULT_OK) << message;
}

// A path ends with its owner, while a list of another owner that recorded it goes on drawing it.
TEST_F(Paths2DServiceTest, APathEndsWithItsOwnerAndStaysInTheListsThatHoldIt) {
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenOwner owner = lifetimes.create({});
    ASSERT_EQ(getPlates().make(platesObject.self, owner, 20.0F, &failure), HAYLEN_RESULT_OK) << message;
    const HaylenHandle plate = getPlates().take(platesObject.self);
    const HaylenHandle list = lists.create(0, {.capacity = 1});
    lists.addPathFill(list, plate, {.color = math::Color::white(), .scale = {1.0F, 1.0F}});
    lifetimes.end(owner);

    EXPECT_EQ(getPlates().cut(platesObject.self, 10.0F, &failure), HAYLEN_RESULT_STALE);
    try {
        lists.addPathFill(list, plate, {.color = math::Color::white(), .scale = {1.0F, 1.0F}});
        FAIL() << "A list took a path whose owner ended.";
    } catch (const core::ContractError& refused) {
        EXPECT_EQ(refused.getResult(), HAYLEN_RESULT_STALE);
    }

    const auto canvases = fixture.engine().getClient<Canvases2DClient>();
    // clang-format off
    const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&canvases, list](core::Engine&) {
        canvases.beginScreen({});
        canvases.draw(list);
    });
    // clang-format on
    EXPECT_GT(stats.vertices, 0U);
    lists.release(list);
}

TEST_F(Paths2DServiceTest, TracesTheShapesOfPlugins) {
    const auto polygons = fixture.engine().getClient<PolygonShapes2DClient>();
    const HaylenHandle star = polygons.create(0, {.kind = PolygonShapes2DClient::Kind::Star, .points = 5, .innerRadius = 0.5F, .innerRounding = -1.0F});
    const HaylenHandle path = paths.create(0, {});
    const math::Rect2D area{10.0F, 20.0F, 60.0F, 60.0F};
    paths.trace(path, star, area);

    Path2D direct;
    PolygonShape2D(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Star, .points = 5, .innerRadius = 0.5F})).trace(area, direct);
    EXPECT_FALSE(paths.getBounds(path).isEmpty());
    EXPECT_EQ(paths.getBounds(path), direct.getBounds());
}

// Commands that make no path fail with the reason, and a path that refused them keeps its outlines.
TEST_F(Paths2DServiceTest, RefusesCommandsThatMakeNoPath) {
    using Verb = Paths2DClient::Verb;
    struct Refused {
        std::vector<std::uint32_t> verbs;
        std::vector<HaylenVec2> points;
        HaylenResult result;
    };

    // clang-format off
    const auto toVerbs = [](const std::vector<Verb>& verbs) {
        std::vector<std::uint32_t> numbers;
        for (const Verb verb : verbs) {
            numbers.push_back(static_cast<std::uint32_t>(verb));
        }

        return numbers;
    };
    // clang-format on
    const std::vector<Refused> cases{
        {toVerbs({Verb::Line}), {{1.0F, 1.0F}}, HAYLEN_RESULT_INVALID}, {toVerbs({Verb::Close}), {}, HAYLEN_RESULT_INVALID}, {toVerbs({Verb::Move, Verb::Cubic}), {{0.0F, 0.0F}, {1.0F, 1.0F}}, HAYLEN_RESULT_INVALID}, {toVerbs({Verb::Move}), {{0.0F, 0.0F}, {1.0F, 1.0F}}, HAYLEN_RESULT_INVALID}, {toVerbs({Verb::Arc}), {}, HAYLEN_RESULT_INVALID}, {toVerbs({Verb::Move}), {{std::numeric_limits<float>::infinity(), 0.0F}}, HAYLEN_RESULT_INVALID}, {{40U}, {}, HAYLEN_RESULT_UNSUPPORTED},
    };

    const std::vector<std::uint32_t> verbs = toVerbs({Verb::Move, Verb::Line});
    const std::array<HaylenVec2, 2> points{{{2.0F, 3.0F}, {12.0F, 23.0F}}};
    const HaylenHandle path = paths.create(0, {.verbs = verbs, .points = points});
    for (const Refused& refused : cases) {
        try {
            paths.setCommands(path, {.verbs = refused.verbs, .points = refused.points});
            FAIL() << "A path took commands that make none.";
        } catch (const core::ContractError& error) {
            EXPECT_EQ(error.getResult(), refused.result) << error.what();
        }
    }

    EXPECT_EQ(paths.getBounds(path), math::Rect2D(2.0F, 3.0F, 10.0F, 20.0F));

    // A stroke that no line can have fails as the list records it, before a frame draws it.
    const HaylenHandle list = lists.create(0, {});
    const std::array<float, 2> nothing{0.0F, 0.0F};
    EXPECT_THROW(lists.addPathStroke(list, path, {.width = -1.0F, .scale = {1.0F, 1.0F}}), core::ContractError);
    EXPECT_THROW(lists.addPathStroke(list, path, {.width = 1.0F, .dashes = nothing, .scale = {1.0F, 1.0F}}), core::ContractError);
    lists.release(list);
}

} // namespace haylen::graphics2d
