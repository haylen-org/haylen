#include <gtest/gtest.h>

#include <optional>
#include <stdexcept>
#include <string>
#include <vector>

#include "platform/apple/ApplePluginList.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::platform {

class ApplePluginListTest : public ::testing::Test {
  protected:
    // Reads a list that holds the text and returns the sentence that refuses it.
    [[nodiscard]] std::string refuse(const std::string& text) const {
        folder.write("haylen-plugins.json", text);
        try {
            static_cast<void>(ApplePluginList::read(folder.getPath()));
        } catch (const std::runtime_error& error) {
            return error.what();
        }

        ADD_FAILURE() << "The list was read.";
        return {};
    }

    test::TemporaryDirectory folder;
};

TEST_F(ApplePluginListTest, ReadsThePluginsInTheOrderOfTheList) {
    // clang-format off
    folder.write("haylen-plugins.json", R"({
        "plugins": [
            {"id": "camera", "version": "1.2.0", "parameters": {"quality": "high"}, "class": "CameraPlugin", "scenes": []},
            {"id": "car", "version": "0.3.0", "parameters": {}, "scenes": [{"role": "CPTemplateApplicationSceneSessionRoleApplication", "delegateClass": "CarSceneDelegate", "sceneClass": "CPTemplateApplicationScene"}]}
        ]
    })");
    // clang-format on

    const std::vector<ApplePluginList::Plugin> plugins = ApplePluginList::read(folder.getPath());

    ASSERT_EQ(plugins.size(), 2u);
    EXPECT_EQ(plugins[0].id, "camera");
    EXPECT_EQ(plugins[0].className, std::optional<std::string>("CameraPlugin"));
    EXPECT_TRUE(plugins[0].scenes.empty());
    EXPECT_EQ(plugins[0].parameters.at("quality"), "high");
    EXPECT_EQ(plugins[1].id, "car");
    EXPECT_EQ(plugins[1].className, std::nullopt);
    ASSERT_EQ(plugins[1].scenes.size(), 1u);
    EXPECT_EQ(plugins[1].scenes[0].role, "CPTemplateApplicationSceneSessionRoleApplication");
    EXPECT_EQ(plugins[1].scenes[0].delegateClass, "CarSceneDelegate");
    EXPECT_EQ(plugins[1].scenes[0].sceneClass, "CPTemplateApplicationScene");
    EXPECT_TRUE(plugins[1].parameters.empty());
}

TEST_F(ApplePluginListTest, ReadsNoPluginsWhereTheFolderHoldsNoList) {
    EXPECT_TRUE(ApplePluginList::read(folder.getPath()).empty());
}

TEST_F(ApplePluginListTest, NamesTheListAndTheCommandThatBuildsItAgainWhenItIsDamaged) {
    const std::string missingScenes = refuse(R"({"plugins": [{"id": "camera", "version": "1.2.0", "parameters": {}, "class": "CameraPlugin"}]})");
    const std::string brokenSyntax = refuse(R"({"plugins": [)");
    const std::string parametersAsText = refuse(R"({"plugins": [{"id": "camera", "version": "1.2.0", "parameters": "high", "scenes": []}]})");

    for (const std::string& sentence : {missingScenes, brokenSyntax, parametersAsText}) {
        EXPECT_NE(sentence.find("\"haylen-plugins.json\""), std::string::npos) << sentence;
        EXPECT_TRUE(sentence.ends_with(" Build the app again with \"haylen app build\".")) << sentence;
    }

    EXPECT_NE(missingScenes.find("\"scenes\""), std::string::npos) << missingScenes;
}

} // namespace haylen::platform
