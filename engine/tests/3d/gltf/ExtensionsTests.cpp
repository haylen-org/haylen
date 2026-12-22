#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/gltf/Extensions.hpp"
#include "haylen/3d/gltf/Reader.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::gltf {

class ExtensionsTest : public ::testing::Test {
  protected:
    using Names = std::vector<std::string>;

    // The triangle with a node that carries the extension, which the file requires.
    [[nodiscard]] static std::vector<std::uint8_t> requiring(const std::string& extension) {
        test::GltfFiles::File file = test::GltfFiles::triangle();
        file.document["extensionsUsed"] = {extension};
        file.document["extensionsRequired"] = {extension};
        file.document["nodes"][0]["extensions"] = {{extension, {{"speed", 3}}}};
        return test::GltfFiles::glb(file);
    }
};

TEST_F(ExtensionsTest, ReadsAFileThatRequiresAnAddedExtension) {
    Extensions extensions;
    const std::vector<std::uint8_t> bytes = requiring("VENDOR_thing");
    EXPECT_THROW(static_cast<void>(Reader::read(bytes, "models/triangle.glb", {}, *extensions.getNames())), ReadError);

    core::Connection connection = extensions.add("VENDOR_thing");
    const std::shared_ptr<const Names> names = extensions.getNames();
    EXPECT_EQ(*names, Names{"VENDOR_thing"});
    const Document document = Reader::read(bytes, "models/triangle.glb", {}, *names);
    EXPECT_EQ(document.nodes[0].extensions.at("VENDOR_thing").at("speed"), 3);

    // A blocked or disconnected extension no longer lets the file read.
    connection.setBlocked(true);
    EXPECT_TRUE(extensions.getNames()->empty());
    connection.setBlocked(false);
    EXPECT_EQ(*extensions.getNames(), Names{"VENDOR_thing"});
    connection.disconnect();
    EXPECT_TRUE(extensions.getNames()->empty());
    EXPECT_THROW(static_cast<void>(Reader::read(bytes, "models/triangle.glb", {}, *extensions.getNames())), ReadError);
}

TEST_F(ExtensionsTest, KeepsTheListUntilANameComesOrGoes) {
    Extensions extensions;
    core::LifetimeSource owner;
    static_cast<void>(extensions.add("VENDOR_b", owner.getLifetime()));
    static_cast<void>(extensions.add("VENDOR_a"));
    const std::shared_ptr<const Names> names = extensions.getNames();
    EXPECT_EQ(*names, (Names{"VENDOR_a", "VENDOR_b"}));
    EXPECT_EQ(extensions.getNames(), names);

    // The end of the owner takes its extension out, while a list already handed out stays the same.
    owner.end();
    EXPECT_EQ(*extensions.getNames(), Names{"VENDOR_a"});
    EXPECT_EQ(*names, (Names{"VENDOR_a", "VENDOR_b"}));
}

TEST_F(ExtensionsTest, RefusesNamesItCannotAdd) {
    Extensions extensions;
    static_cast<void>(extensions.add("VENDOR_thing"));
    EXPECT_THROW(static_cast<void>(extensions.add("")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(extensions.add("EXT_texture_webp")), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(extensions.add("VENDOR_thing")), std::invalid_argument);

    try {
        static_cast<void>(extensions.add("EXT_texture_avif"));
        FAIL() << "The AVIF extension was added.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The glTF extension \"EXT_texture_avif\" holds images in the AVIF format, which Haylen does not read. Export the textures of the model as PNG, JPEG or WebP images.");
    }
}

TEST_F(ExtensionsTest, ConnectionsOutliveTheExtensions) {
    core::Connection connection;
    {
        Extensions extensions;
        connection = extensions.add("VENDOR_thing");
        EXPECT_TRUE(connection.isConnected());
    }

    EXPECT_FALSE(connection.isConnected());
    connection.disconnect();
}

} // namespace haylen::gltf
