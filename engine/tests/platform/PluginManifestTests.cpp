#include <gtest/gtest.h>

#include <stdexcept>
#include <string>
#include <vector>

#include "haylen/io/MemoryPackage.hpp"
#include "platform/PluginManifest.hpp"
#include "support/TestFiles.hpp"

namespace haylen::platform {

TEST(PluginManifestTest, ReadsWhatTheRuntimeNeeds) {
    io::MemoryPackage package("manifest");
    // clang-format off
    package.setFile("plugins/camera/plugin.json", test::TestFiles::bytes(R"({
        "contract": 1, "id": "camera", "name": "Camera", "version": "1.2.0", "description": "Scans codes.",
        "platforms": ["ios", "catalyst", "tvos", "android"],
        "parts": {"lua": {}, "apple": {"platforms": ["ios", "catalyst"], "class": "CameraPlugin"}, "android": {"module": "android"}},
        "dependencies": {"permissions-kit": "1.0", "cloud": "2"},
        "permissions": ["camera"],
        "parameters": {"usage": {"type": "string", "default": "Scans codes.", "description": "The usage."}, "key": {"type": "string", "required": true, "description": "The key."}},
        "contributions": [{"type": "apple.framework", "platforms": ["ios", "catalyst"], "name": "AVFoundation.framework"}],
        "sections": {"camera": {"type": "object"}, "scanner": {"type": "object"}}
    })"));
    // clang-format on

    const PluginManifest manifest = PluginManifest::read(package, "camera");
    EXPECT_EQ(manifest.getVersion(), "1.2.0");
    EXPECT_EQ(manifest.getDependencies(), (std::vector<std::string>{"cloud", "permissions-kit"}));
    EXPECT_EQ(manifest.getDefaults(), core::Json::parse(R"({"usage": "Scans codes."})"));
    EXPECT_EQ(manifest.getSections(), (std::vector<std::string>{"camera", "scanner"}));
}

TEST(PluginManifestTest, RefusesWhatTheSchemaRefuses) {
    io::MemoryPackage package("broken");
    // clang-format off
    const auto failure = [&package](const std::string& manifest) {
        package.setFile("plugins/kit/plugin.json", test::TestFiles::bytes(manifest));
        try {
            static_cast<void>(PluginManifest::read(package, "kit"));
        } catch (const std::exception& error) {
            return std::string(error.what());
        }
        return std::string();
    };
    // clang-format on

    EXPECT_EQ(failure("["), "The file \"plugins/kit/plugin.json\" is not valid JSON, since it ends before its last value is complete.");
    EXPECT_EQ(failure("[]"), "The file \"plugins/kit/plugin.json\" of the package is not a JSON object.");
    EXPECT_EQ(failure(R"({"version": "1", "platforms": ["ios"]})"), "The file \"plugins/kit/plugin.json\" of the package has no \"contract\", the version of the plugin contract of Haylen that the plugin was written for, such as 1.");
    EXPECT_EQ(failure(R"({"contract": 0, "version": "1"})"), "The file \"plugins/kit/plugin.json\" of the package has no \"contract\", the version of the plugin contract of Haylen that the plugin was written for, such as 1.");
    EXPECT_EQ(failure(R"({"contract": 1, "platforms": ["ios"]})"), "The file \"plugins/kit/plugin.json\" of the package has no version.");
    EXPECT_EQ(failure(R"({"contract": 1, "version": "1", "dependencies": ["cloud"]})"), "The \"dependencies\" of \"plugins/kit/plugin.json\" in the package is not an object of plugin ids with the oldest version that the plugin works with, such as {\"cloud\": \"1.2\"}.");
    EXPECT_EQ(failure(R"({"contract": 1, "version": "1", "dependencies": {"cloud": 1}})"), "The dependency \"cloud\" of \"plugins/kit/plugin.json\" in the package has no version, such as \"1.2\".");
    EXPECT_EQ(failure(R"({"contract": 1, "version": "1", "parameters": {"usage": "text"}})"), "The parameter \"usage\" of \"plugins/kit/plugin.json\" in the package is not an object with its \"type\" and \"description\".");
    EXPECT_EQ(failure(R"({"contract": 1, "version": "1", "sections": ["kit"]})"), "The \"sections\" of \"plugins/kit/plugin.json\" in the package is not an object of the sections of \"haylen.json\" that the plugin reads, each with its JSON Schema.");
}

} // namespace haylen::platform
