#include <gtest/gtest.h>

#include <chrono>
#include <cstddef>
#include <cstdint>
#include <memory>
#include <string>
#include <string_view>
#include <utility>

#include "gpu/NullDevice.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/Stages.hpp"
#include "haylen/net/WebSocket.hpp"
#include "haylen/plugins/NetPlugin.hpp"
#include "net/WebSocketFixture.hpp"
#include "support/EngineFixture.hpp"
#include "support/TestApplication.hpp"

namespace haylen::net {

// An app that redraws on change keeps updating while a WebSocket has bytes that wait to be written, so an upload that sends no faster than the connection carries finishes without another change, and the app rests once nothing waits.
class NetRedrawTest : public WebSocketFixture {
  protected:
    static constexpr std::size_t kChunkSize = 1024 * 1024;
    static constexpr int kChunks = 16;

    // Sends the chunks of an upload from the update of the app, the next one whenever fewer bytes than two chunks wait to be written.
    class Upload final : public core::Plugin {
      public:
        explicit Upload(std::string address) : url(std::move(address)) {}

        void define(core::PluginDefinition& definition) override {
            definition.setId("test.upload");
            definition.setName("Upload");
            definition.hook<&Upload::update>(core::Stages::kUpdate);
        }
        void start(core::Engine& engine) override {
            socket = engine.getService<plugins::NetPlugin>().connectWebSocket(url);
        }
        void update(core::Engine&, const StageContext&) {
            if (socket->getState() != WebSocket::State::Open || sent == kChunks || socket->getBufferedAmount() >= 2 * kChunkSize) {
                return;
            }

            socket->send(chunk);
            ++sent;
        }

      private:
        std::string url;
        std::string chunk = std::string(kChunkSize, 'u');
        std::shared_ptr<WebSocket> socket;
        int sent = 0;
    };

    // Runs frames and returns how many of them the device committed.
    [[nodiscard]] std::uint64_t drawn(int count) {
        const std::uint64_t before = app.device().getGpu().getCommittedFrames();
        app.frames(count);
        return app.device().getGpu().getCommittedFrames() - before;
    }

    EchoServer server;
    // clang-format off
    test::EngineFixture app{{{"haylen.json", R"({"name": "Test App", "identifier": "com.haylen.app.tests", "window": {"redraw": "onChange"}})"}}, std::make_unique<test::TestApplication>(nullptr, [this](core::PluginSet& set) {
        set.add(std::make_unique<Upload>(server.getUrl("/sink")));
    })};
    // clang-format on
};

TEST_F(NetRedrawTest, FinishesAnUploadWithoutAnotherChange) {
    ASSERT_TRUE(app.frameUntil([this] { return server.getReceivedBytes() == kChunkSize * kChunks; }, std::chrono::seconds(30)));

    // The last bytes leave the count at the next pump, and then nothing waits, so the frames rest.
    app.frames(10);
    EXPECT_EQ(drawn(30), 0U);
}

} // namespace haylen::net
