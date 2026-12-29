#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <functional>
#include <memory>
#include <span>
#include <string_view>
#include <vector>

#include "2d/graphics/GpuVertex2D.hpp"
#include "gpu/NullDevice.hpp"
#include "haylen/2d/graphics/DrawOrder2D.hpp"
#include "haylen/2d/graphics/MeshVertex2D.hpp"
#include "haylen/2d/graphics/Path2D.hpp"
#include "haylen/2d/graphics/PolygonShape2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/BlendMode.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/RoundedPolygon2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "support/EngineFixture.hpp"
#include "support/FrameRenderer.hpp"

namespace haylen::graphics2d {

// Draws every shape that the renderer turns into triangles and reads the colors of the vertices that reached the GPU.
class EdgeColor2DTest : public ::testing::Test {
  protected:
    struct Drawn {
        std::string_view name;
        std::function<void(Renderer2D&, const DrawOrder2D&)> draw;
    };

    [[nodiscard]] std::vector<Drawn> listShapes() const {
        // clang-format off
        return {
            {"mesh", [this](Renderer2D& renderer, const DrawOrder2D& order) {
                std::vector<MeshVertex2D> vertices;
                for (const math::Vec2 point : square) {
                    vertices.push_back({.position = point, .color = color});
                }

                renderer.drawMesh({}, vertices, triangles, {.order = order});
            }},
            {"polygon", [this](Renderer2D& renderer, const DrawOrder2D& order) { renderer.drawPolygon(square, color, order); }},
            {"line", [this](Renderer2D& renderer, const DrawOrder2D& order) { renderer.drawStroke(square, {.width = 6.0F, .color = color}, order); }},
            {"thin line", [this](Renderer2D& renderer, const DrawOrder2D& order) { renderer.drawStroke(square, {.width = 0.4F, .color = color}, order); }},
            {"path", [this](Renderer2D& renderer, const DrawOrder2D& order) { renderer.fillPath(path, {.color = color}, {.order = order}); }},
            {"line of a path", [this](Renderer2D& renderer, const DrawOrder2D& order) { renderer.strokePath(path, {.width = 4.0F, .color = color}, {.order = order}); }},
            {"rounded polygon", [this](Renderer2D& renderer, const DrawOrder2D& order) { renderer.drawShape({.bounds = {10.0F, 10.0F, 50.0F, 50.0F}, .polygon = star, .color = color}, order); }},
            {"rounded polygon with a thin border", [this](Renderer2D& renderer, const DrawOrder2D& order) { renderer.drawShape({.bounds = {10.0F, 10.0F, 50.0F, 50.0F}, .polygon = star, .color = math::Color::transparent(), .borderWidth = 0.4F, .borderColor = color}, order); }},
        };
        // clang-format on
    }

    // Returns the packed colors of the vertices of a frame that draws the shape alone.
    [[nodiscard]] std::vector<std::uint32_t> readColors(const Drawn& shape, graphics::BlendMode::Type blend) {
        // clang-format off
        const Renderer2D::Stats stats = test::FrameRenderer::renderOnce(fixture, [&shape, blend](core::Engine& engine) {
            Renderer2D& renderer = engine.getService<Renderer2D>();
            renderer.beginScreen();
            shape.draw(renderer, {.blend = blend});
        });
        // clang-format on
        std::vector<std::uint32_t> colors;
        for (const gpu::NullDevice::WrittenBuffer& written : fixture.device().getGpu().getLastBufferWrites()) {
            if (written.bytes.size() != stats.vertices * sizeof(GpuVertex2D)) {
                continue;
            }

            for (std::size_t first = 0; first < written.bytes.size(); first += sizeof(GpuVertex2D)) {
                GpuVertex2D vertex{};
                std::memcpy(&vertex, written.bytes.data() + first, sizeof(GpuVertex2D));
                colors.push_back(vertex.color);
            }

            break;
        }

        return colors;
    }

    [[nodiscard]] static float getChannel(std::uint32_t packed, std::uint32_t channel) noexcept {
        return static_cast<float>((packed >> (channel * 8U)) & 0xFFU);
    }

    test::EngineFixture fixture;
    const math::Color color{0.5F, 0.25F, 0.125F, 0.5F};
    const std::array<math::Vec2, 4> square{{{10.0F, 10.0F}, {60.0F, 10.0F}, {60.0F, 50.0F}, {10.0F, 50.0F}}};
    const std::array<std::uint32_t, 6> triangles{0, 1, 2, 0, 2, 3};
    const std::shared_ptr<PolygonShape2D> star = std::make_shared<PolygonShape2D>(math::RoundedPolygon2D({.kind = math::RoundedPolygon2D::Kind::Star, .points = 5, .innerRadius = 0.5F}));
    Path2D path;
};

// The blend `Premultiplied` adds the color of a pixel whatever its alpha, so the light of every edge falls with its alpha and ends at none. A straight blend weighs the color by its alpha, so the edge keeps the color that it fades from.
TEST_F(EdgeColor2DTest, TheEdgesOfEveryShapeFadeAsTheirBlendTakesTheColors) {
    path.moveTo({10.0F, 10.0F});
    path.quadraticTo({60.0F, 0.0F}, {60.0F, 50.0F});
    path.close();
    fixture.device().getGpu().setRecordingWrites(true);
    const std::uint32_t whole = color.toRgba8();
    for (const Drawn& shape : listShapes()) {
        const std::vector<std::uint32_t> premultiplied = readColors(shape, graphics::BlendMode::Type::Premultiplied);
        ASSERT_FALSE(premultiplied.empty()) << shape.name;
        EXPECT_TRUE(std::ranges::any_of(premultiplied, [](std::uint32_t packed) { return packed == 0; })) << shape.name;
        for (const std::uint32_t packed : premultiplied) {
            const float share = getChannel(packed, 3) / getChannel(whole, 3);
            for (std::uint32_t channel = 0; channel < 3; ++channel) {
                EXPECT_NEAR(getChannel(packed, channel), getChannel(whole, channel) * share, 1.0F) << shape.name;
            }
        }

        for (const std::uint32_t packed : readColors(shape, graphics::BlendMode::Type::Alpha)) {
            EXPECT_EQ(packed & 0x00FFFFFFU, whole & 0x00FFFFFFU) << shape.name;
        }
    }

    EXPECT_EQ(fixture.engine().getError(), nullptr);
}

} // namespace haylen::graphics2d
