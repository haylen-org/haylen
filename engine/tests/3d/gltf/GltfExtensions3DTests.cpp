#include <gtest/gtest.h>

#include <cstdint>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/3d/gltf/ExtensionSet3D.hpp"
#include "haylen/3d/gltf/GltfExtensions3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "support/GltfFiles.hpp"

namespace haylen::gltf {

class GltfExtensions3DTest : public ::testing::Test {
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

    [[nodiscard]] static Names names(const ExtensionSet3D& set) {
        Names result;
        for (const ExtensionSet3D::Entry& entry : set.getEntries()) {
            result.push_back(entry.name);
        }

        return result;
    }
};

TEST_F(GltfExtensions3DTest, ReadsAFileThatRequiresAnAddedExtension) {
    GltfExtensions3D extensions;
    const std::vector<std::uint8_t> bytes = requiring("VENDOR_thing");
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(bytes, "models/triangle.glb", {}, extensions.getSet())), GltfReadError3D);

    core::Connection connection = extensions.add("VENDOR_thing");
    const std::shared_ptr<const ExtensionSet3D> set = extensions.getSet();
    EXPECT_EQ(names(*set), Names{"VENDOR_thing"});
    const GltfDocument3D document = GltfReader3D::read(bytes, "models/triangle.glb", {}, set);
    EXPECT_EQ(document.nodes[0].extensions.at("VENDOR_thing").at("speed"), 3);

    // A blocked or disconnected extension no longer lets the file read.
    connection.setBlocked(true);
    EXPECT_TRUE(extensions.getSet()->getEntries().empty());
    connection.setBlocked(false);
    EXPECT_EQ(names(*extensions.getSet()), Names{"VENDOR_thing"});
    connection.disconnect();
    EXPECT_TRUE(extensions.getSet()->getEntries().empty());
    EXPECT_THROW(static_cast<void>(GltfReader3D::read(bytes, "models/triangle.glb", {}, extensions.getSet())), GltfReadError3D);
}

TEST_F(GltfExtensions3DTest, KeepsTheListUntilANameComesOrGoes) {
    GltfExtensions3D extensions;
    core::LifetimeSource owner;
    static_cast<void>(extensions.add("VENDOR_b", owner.getLifetime()));
    static_cast<void>(extensions.add("VENDOR_a"));
    const std::shared_ptr<const ExtensionSet3D> set = extensions.getSet();
    EXPECT_EQ(names(*set), (Names{"VENDOR_a", "VENDOR_b"}));
    EXPECT_EQ(extensions.getSet(), set);

    // The end of the owner takes its extension out, while a list already handed out stays the same.
    owner.end();
    EXPECT_EQ(names(*extensions.getSet()), Names{"VENDOR_a"});
    EXPECT_EQ(names(*set), (Names{"VENDOR_a", "VENDOR_b"}));
}

TEST_F(GltfExtensions3DTest, RefusesNamesItCannotAdd) {
    GltfExtensions3D extensions;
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

TEST_F(GltfExtensions3DTest, ConnectionsOutliveTheExtensions) {
    core::Connection connection;
    {
        GltfExtensions3D extensions;
        connection = extensions.add("VENDOR_thing");
        EXPECT_TRUE(connection.isConnected());
    }

    EXPECT_FALSE(connection.isConnected());
    connection.disconnect();
}

} // namespace haylen::gltf
