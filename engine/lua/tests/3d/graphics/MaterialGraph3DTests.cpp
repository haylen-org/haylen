#include <gtest/gtest.h>

#include <mutex>
#include <optional>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/platform/DevelopmentSession.hpp"
#include "support/LoopbackServer.hpp"
#include "support/LoopbackWebSocket.hpp"
#include "support/LuaFixture.hpp"

namespace haylen::lua::graphics3d {

// The material graphs that scripts build and save through the development server, which a server of the test plays.
class MaterialGraph3DTest : public ::testing::Test {
  protected:
    using Opcode = test::LoopbackWebSocket::Opcode;

    // Answers every save of an app: a source named "broken" does not compile, one named "locked" is not written and any other one is saved.
    void serve(test::LoopbackPeer& peer) {
        test::LoopbackWebSocket socket(peer);
        const std::optional<test::LoopbackWebSocket::Request> request = socket.readRequest();
        if (!request || !socket.accept(*request)) {
            return;
        }

        while (const std::optional<test::LoopbackWebSocket::Frame> frame = socket.receive()) {
            if (frame->opcode == Opcode::Close) {
                return;
            }

            haylen::core::Json message = haylen::core::Json::parse(frame->payload);
            if (message.at("type") != "saveSource") {
                continue;
            }

            haylen::core::Json answer{{"type", "sourceSaved"}, {"id", message.at("id")}};
            const std::string path = message.at("path");
            if (path.ends_with("broken.materialgraph")) {
                answer["failure"] = {{"path", path}, {"line", 7}, {"message", "The node \"glow\" has the unknown type \"glow\"."}};
            } else if (path.ends_with("locked.materialgraph")) {
                answer["refused"] = "The disk is full.";
            }

            {
                const std::scoped_lock lock(mutex);
                saved.push_back(std::move(message));
            }

            socket.send(Opcode::Text, answer.dump());
        }
    }

    // Builds the graph `graph` of a surface tinted by a parameter and the function `save`, which writes how the save under a path ends into `ended`.
    static void build(test::LuaFixture& fixture) {
        // clang-format off
        fixture.runLua(R"(
            local async = require('async')
            graphics3d = require('haylen.graphics3d')
            graph = graphics3d.newMaterialGraph()
            graph:addParameter('tint', {type = 'vec3', color = true, range = {0, 1}})
            half = graph:addNode('multiply', {inputs = {a = {parameter = 'tint'}, b = 0.5}})
            graph:addNode('surface', {id = 'out', inputs = {baseColor = {node = half}, emission = {0.1, 0, 0}}})
            graph:setInput('out', 'roughness', 0.4)
            graph:setInput('out', 'emission', nil)
            function save(path)
                ended = nil
                async.spawn(function()
                    local done, message, failure = graph:saveAsync(path):await()
                    ended = done and 'saved' or string.format('%s %s %s', failure.code, failure.data and failure.data.line or '-', message)
                end)
            end
        )");
        // clang-format on
    }

    std::mutex mutex;
    std::vector<haylen::core::Json> saved;
    test::LoopbackServer server{[this](test::LoopbackPeer& peer) { serve(peer); }};
};

TEST_F(MaterialGraph3DTest, SavesTheGraphOfAScriptThroughTheDevelopmentServer) {
    test::LuaFixture fixture({}, nullptr, {.developmentServer = server.getUrl("ws", "/haylen/development?token=test")});
    build(fixture);
    EXPECT_EQ(fixture.lua("return #graph:problems() .. ' ' .. graph:document().nodes[half].type"), "0 multiply");
    EXPECT_EQ(fixture.lua("return graph.features"), "nil");
    fixture.runLua("graph.features = {'shadows', 'skinning'}");
    EXPECT_EQ(fixture.lua("return table.concat(graphics3d.newMaterialGraph(graph.text).features, ' ')"), "shadows skinning");
    EXPECT_EQ(fixture.lua("return graphics3d.newMaterialGraph(graph.text).text == graph.text"), "true");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.engine().getDevelopmentSession()->isConnected(); }));

    const std::vector<std::pair<std::string, std::string>> cases{
        {"shaders/lava.materialgraph", "saved"},
        {"shaders/broken.materialgraph", R"(shaderFailed 7 The node "glow" has the unknown type "glow".)"},
        {"shaders/locked.materialgraph", "failed - The disk is full."},
    };
    for (const auto& [path, ended] : cases) {
        fixture.runLua("save('" + path + "')");
        ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return ended ~= nil") == "true"; })) << path;
        EXPECT_EQ(fixture.lua("return ended"), ended);
    }

    const std::string text = fixture.lua("return graph.text");
    const std::scoped_lock lock(mutex);
    ASSERT_EQ(saved.size(), cases.size());
    EXPECT_EQ(saved.front().at("path"), "content/shaders/lava.materialgraph");
    EXPECT_EQ(saved.front().at("text"), text);
}

TEST_F(MaterialGraph3DTest, RefusesToSaveInAnAppThatRunsWithoutTheDevelopmentServer) {
    test::LuaFixture fixture;
    build(fixture);
    fixture.runLua("save('shaders/lava.materialgraph')");
    ASSERT_TRUE(fixture.frameUntil([&] { return fixture.lua("return ended ~= nil") == "true"; }));
    EXPECT_EQ(fixture.lua("return ended"), R"(unsupported - A material graph saves only while the app runs in development with its server. Run the app with "haylen app run".)");
}

} // namespace haylen::lua::graphics3d
