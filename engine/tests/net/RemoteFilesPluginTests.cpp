#include <gtest/gtest.h>

#include <cstdint>
#include <string>
#include <vector>

#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadState.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Texture.hpp"
#include "haylen/net/RemoteFilesPlugin.hpp"
#include "support/ContentServer.hpp"
#include "support/EngineFixture.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"

namespace haylen::net {

// The file systems of `http` and `https` let an asset load by the address of a server, off the frame thread, which never waits for the network.
class RemoteFilesPluginTest : public ::testing::Test {
  protected:
    RemoteFilesPluginTest() {
        const std::vector<std::uint8_t> image = test::TestFiles::pngImage(64, 32, 0xFFFFFFFFU);
        served.write("images/photo.png", std::string(image.begin(), image.end()));
    }

    [[nodiscard]] std::string url() const {
        return server.getUrl() + "images/photo.png";
    }

    test::TemporaryDirectory served;
    test::ContentServer server{served.getPath()};
    test::EngineFixture fixture;
};

TEST_F(RemoteFilesPluginTest, LoadsAnAssetByTheAddressOfAServer) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    const assets::Handle<graphics::Texture> photo = engine.getAssets().loadAsync<graphics::Texture>("texture", url());
    ASSERT_TRUE(fixture.frameUntil([&photo] { return photo.getState() != assets::LoadState::Loading; }));
    ASSERT_EQ(photo.getError(), nullptr) << photo.getError()->what();
    EXPECT_EQ(photo.get().getWidth(), 64);
    EXPECT_FALSE(server.getExchanges().empty());
}

TEST_F(RemoteFilesPluginTest, RefusesALoadThatWouldWaitOnTheFrameThread) {
    fixture.frames(1);
    core::Engine& engine = fixture.engine();
    EXPECT_THROW(static_cast<void>(engine.getAssets().load<graphics::Texture>("texture", url())), std::exception);
    EXPECT_NE(engine.findService<RemoteFilesPlugin>(), nullptr);
}

} // namespace haylen::net
