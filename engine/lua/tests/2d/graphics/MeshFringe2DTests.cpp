#include <gtest/gtest.h>

#include <cstdint>
#include <vector>

#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/core/Engine.hpp"
#include "support/FrameRenderer.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics2d {

// A mesh drawn by the renderer fades its outline unless the draw keeps its edges hard, and drawing it again allocates nothing.
TEST(MeshFringe2DTest, DrawsMeshesWithFadedOutlines) {
    test::LuaFixture fixture;
    const std::vector<haylen::graphics2d::MeshVertex2D> quad{{.position = {0.0F, 0.0F}}, {.position = {10.0F, 0.0F}}, {.position = {10.0F, 10.0F}}, {.position = {0.0F, 10.0F}}};
    const std::vector<std::uint32_t> triangles{0, 1, 2, 0, 2, 3};
    // clang-format off
    const auto render = [&](bool fadeEdges) {
        return test::FrameRenderer::renderOnce(fixture, [&](haylen::core::Engine& engine) {
            haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
            renderer.beginWorld(haylen::graphics2d::Camera2D{});
            renderer.drawMesh({}, quad, triangles, {.fadeEdges = fadeEdges});
        }).vertices;
    };
    // clang-format on
    EXPECT_EQ(render(true), 12U);
    EXPECT_EQ(render(false), 4U);

    // Lua turns the fade off with the option `fadeEdges` of a draw of triangles and of a kept mesh.
    // clang-format off
    fixture.runLua(R"(
        graphics2d = require('haylen.graphics2d')
        local vertices = {{x = 0, y = 0}, {x = 10, y = 0}, {x = 10, y = 10}, {x = 0, y = 10}}
        local kept = graphics2d.newMesh(nil, vertices, {1, 2, 3, 1, 3, 4})
        require('haylen.scene').push({render = function()
            graphics2d.beginWorld(graphics2d.newCamera())
            graphics2d.drawMesh(nil, vertices, {1, 2, 3, 1, 3, 4}, {fadeEdges = false, layer = 1})
            kept:draw(20, 0, {fadeEdges = false})
            kept:draw(40, 0)
        end})
    )");
    // clang-format on
    fixture.frames(1);
    EXPECT_EQ(fixture.lua("return graphics2d.stats().vertices"), "20");
}

} // namespace haylen::lua::graphics2d
