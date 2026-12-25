#include <gtest/gtest.h>

#include <algorithm>
#include <cstdint>
#include <filesystem>
#include <format>
#include <iterator>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "content/ContentTool.hpp"
#include "content/crypto/Digest.hpp"
#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/core/Json.hpp"
#include "support/PrivateFiles.hpp"
#include "support/TemporaryDirectory.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::lua::content {

class ContentToolTest : public ::testing::Test {
  protected:
    ContentToolTest() {
        app.write("haylen.json", R"({"name": "Tool Test", "identifier": "com.haylen.app.tests", "version": "1.0.0"})");
        app.write("source/main.lua", "loaded = true");
        app.write("content/data/config.json", R"({"level": 3})");
    }

    // Runs a command line and returns its exit code, keeping what it printed.
    int run(std::vector<std::string> arguments) {
        output.str("");
        errors.str("");
        return tools::content::ContentTool(output, errors).run(arguments);
    }

    [[nodiscard]] std::string getPath(const std::string& name) const {
        return (work.getPath() / name).generic_string();
    }

    // Fills a folder as the SDK keeps the packages of 3D, with the particles, which have a variant for each of many features, and the smallest programs in the place of every other package, so a command goes through all of them in a moment.
    [[nodiscard]] std::string makeSmallSdk() const {
        const std::filesystem::path full = test::TestPaths::getShaders() / "haylen-shaders";
        const std::filesystem::path packages = work.getPath() / "sdk" / "haylen-shaders";
        std::filesystem::create_directories(packages);
        for (const auto& package : graphics3d::Features3D::kPackages) {
            const std::string_view source = package.name == "particle3d" ? package.name : "present3d";
            std::filesystem::copy_file(full / std::format("{}.shader", source), packages / std::format("{}.shader", package.name));
        }

        return getPath("sdk");
    }

    // The hexadecimal digits of every secret of the key folder, which no output may show.
    [[nodiscard]] std::vector<std::string> readSecrets() const {
        std::vector<std::string> secrets;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(getPath("keys"))) {
            if (entry.path().extension() == ".key") {
                const std::vector<std::uint8_t> bytes = test::TestFiles::read(entry.path());
                if (bytes.size() < haylen::content::Digest::kSize) {
                    throw std::runtime_error("The key file \"" + entry.path().string() + "\" is shorter than a key.");
                }

                secrets.push_back(haylen::content::Digest(std::span(bytes).first<haylen::content::Digest::kSize>()).toHex());
            }
        }

        return secrets;
    }

    void expectNoSecret() const {
        for (const std::string& secret : readSecrets()) {
            EXPECT_EQ(output.str().find(secret), std::string::npos);
            EXPECT_EQ(errors.str().find(secret), std::string::npos);
        }
    }

    test::TemporaryDirectory app;
    test::TemporaryDirectory work;
    std::ostringstream output;
    std::ostringstream errors;
};

TEST_F(ContentToolTest, BuildsInspectsAndPublishesReleases) {
    ASSERT_EQ(run({"keys", "create", getPath("keys"), "--identifier", "com.haylen.app.tests"}), 0) << errors.str();
    EXPECT_NE(output.str().find("Created the keys of \"com.haylen.app.tests\""), std::string::npos) << output.str();
    expectNoSecret();

    const std::vector<std::string> build = {"build", app.getPath().generic_string(), "--keys", getPath("keys"), "--profile", "desktop", "--build", "7", "--cache", getPath("cache")};
    std::vector<std::string> first = build;
    first.insert(first.end(), {"--output", getPath("first")});
    ASSERT_EQ(run(first), 0) << errors.str();
    EXPECT_NE(output.str().find("Built the release of \"com.haylen.app.tests\" for the profile \"desktop\""), std::string::npos) << output.str();

    app.write("content/data/config.json", R"({"level": 4})");
    std::vector<std::string> second = build;
    second.insert(second.end(), {"--output", getPath("second"), "--previous", getPath("first")});
    ASSERT_EQ(run(second), 0) << errors.str();

    ASSERT_EQ(run({"verify", getPath("second"), "--keys", getPath("keys")}), 0) << errors.str();
    EXPECT_NE(output.str().find("3 files"), std::string::npos) << output.str();
    ASSERT_EQ(run({"stage", getPath("second"), "--keys", getPath("keys"), "--output", getPath("shipped"), "--deferred", getPath("deferred")}), 0) << errors.str();
    EXPECT_NE(output.str().find("files ship with the app"), std::string::npos) << output.str();
    EXPECT_TRUE(std::filesystem::exists(work.getPath() / "shipped" / "content.hmanifest"));
    ASSERT_EQ(run({"inspect", getPath("second"), "--keys", getPath("keys")}), 0) << errors.str();
    EXPECT_NE(output.str().find("File \"content/data/config.json\" holds 12 bytes of data, required"), std::string::npos) << output.str();
    EXPECT_EQ(output.str().find("Chunk at 0"), std::string::npos) << "Only \"--chunks\" lists the chunks.";
    ASSERT_EQ(run({"inspect", getPath("second"), "--keys", getPath("keys"), "--chunks"}), 0) << errors.str();
    EXPECT_NE(output.str().find("File \"source/main.lua\" holds"), std::string::npos) << output.str();
    EXPECT_NE(output.str().find("bytes of Lua bytecode, required"), std::string::npos) << output.str();
    EXPECT_NE(output.str().find("Its Lua bytecode has the ABI \"lua-"), std::string::npos) << output.str();
    EXPECT_NE(output.str().find("Chunk at 0"), std::string::npos) << output.str();
    ASSERT_EQ(run({"diff", getPath("first"), getPath("second"), "--keys", getPath("keys")}), 0) << errors.str();
    EXPECT_NE(output.str().find("Changed \"content/data/config.json\""), std::string::npos) << output.str();

    ASSERT_EQ(run({"publish", app.getPath().generic_string(), "--keys", getPath("keys"), "--profile", "desktop", "--build", "7", "--channel", "stable", "--output", getPath("tree")}), 0) << errors.str();
    EXPECT_NE(output.str().find("Published generation 1 of the channel \"stable\""), std::string::npos) << output.str();
    ASSERT_EQ(run({"compact", getPath("tree"), "--keys", getPath("keys"), "--keep", "1"}), 0) << errors.str();
    ASSERT_EQ(run({"compact", getPath("tree"), "--keys", getPath("keys")}), 0) << errors.str();
    EXPECT_NE(output.str().find("within its last 2 generations"), std::string::npos) << output.str();
    ASSERT_EQ(run({"bootstrap", "--keys", getPath("keys"), "--profile", "desktop", "--build", "7", "--output", getPath("bootstrap/HaylenBootstrap.cpp")}), 0) << errors.str();
    EXPECT_NE(test::TestFiles::readText(work.getPath() / "bootstrap" / "HaylenBootstrap.cpp").find("haylen::content::Bootstrap::install"), std::string::npos);
    test::PrivateFiles::expectOwnerOnly(work.getPath() / "bootstrap" / "HaylenBootstrap.cpp");
    ASSERT_EQ(run({"keys", "rotate", getPath("keys")}), 0) << errors.str();
    ASSERT_EQ(run({"keys", "show", getPath("keys")}), 0) << errors.str();
    EXPECT_NE(output.str().find("which encrypts new content"), std::string::npos) << output.str();
    expectNoSecret();
}

TEST_F(ContentToolTest, ExplainsWhatACommandLacks) {
    EXPECT_EQ(run({}), 1);
    EXPECT_NE(errors.str().find("Error: Name a command"), std::string::npos) << errors.str();
    EXPECT_EQ(run({"unknown"}), 1);
    EXPECT_NE(errors.str().find("The command \"unknown\" is unknown."), std::string::npos) << errors.str();
    EXPECT_EQ(run({"verify", getPath("missing")}), 1);
    EXPECT_NE(errors.str().find("needs the option \"--keys\""), std::string::npos) << errors.str();
    EXPECT_EQ(run({"keys", "show", getPath("keys"), "--surprise", "1"}), 1);
    EXPECT_NE(errors.str().find("takes no option \"--surprise\""), std::string::npos) << errors.str();
    EXPECT_EQ(run({"keys"}), 1);
    EXPECT_EQ(errors.str(), "Error: The command needs the action, \"create\", \"rotate\" or \"show\".\n");
    EXPECT_EQ(run({"keys", "remove", getPath("keys")}), 1);
    EXPECT_EQ(errors.str(), "Error: The keys command takes \"create\", \"rotate\" or \"show\", not \"remove\".\n");
    EXPECT_EQ(run({"keys", "create", getPath("keys"), "--identifier", "com.haylen.app.tests", "--identifier", "com.haylen.app.other"}), 1);
    EXPECT_EQ(errors.str(), "Error: The option \"--identifier\" is given twice.\n");
    EXPECT_FALSE(std::filesystem::exists(getPath("keys")));

    ASSERT_EQ(run({"keys", "create", getPath("keys"), "--identifier", "com.haylen.app.other"}), 0) << errors.str();
    EXPECT_EQ(run({"keys", "show", getPath("keys"), "extra"}), 1);
    EXPECT_EQ(errors.str(), "Error: The command takes no argument \"extra\".\n");
    EXPECT_EQ(run({"keys", "show", getPath("keys"), "--chunks"}), 1);
    EXPECT_EQ(errors.str(), "Error: The command takes no option \"--chunks\", or it needs a value.\n");
    EXPECT_EQ(run({"build", app.getPath().generic_string(), "--keys", getPath("keys"), "--profile", "desktop", "--output", getPath("release")}), 1);
    EXPECT_EQ(errors.str(), "Error: The command needs the option \"--build\".\n");
    EXPECT_EQ(run({"build", app.getPath().generic_string(), "--keys", getPath("keys"), "--profile", "desktop", "--build", "7", "--output", getPath("release")}), 1);
    EXPECT_NE(errors.str().find("cannot build with the keys of \"com.haylen.app.other\""), std::string::npos) << errors.str();
    EXPECT_EQ(run({"build", app.getPath().generic_string(), "--keys", getPath("keys"), "--profile", "desktop", "--build", "seven", "--output", getPath("release")}), 1);
    EXPECT_NE(errors.str().find("takes a whole number"), std::string::npos) << errors.str();
    EXPECT_EQ(run({"publish", app.getPath().generic_string(), "--keys", getPath("keys"), "--profile", "desktop", "--build", "7", "--channel", "stable", "--output", getPath("tree")}), 1);
    EXPECT_EQ(errors.str(), "Error: The app cannot publish with the keys of \"com.haylen.app.other\".\n");
    EXPECT_FALSE(std::filesystem::exists(getPath("tree")));
}

TEST_F(ContentToolTest, EndsWithTheSentenceOfAPreviousReleaseThatOtherKeysSigned) {
    ASSERT_EQ(run({"keys", "create", getPath("old-keys"), "--identifier", "com.haylen.app.tests"}), 0) << errors.str();
    ASSERT_EQ(run({"keys", "create", getPath("keys"), "--identifier", "com.haylen.app.tests"}), 0) << errors.str();
    ASSERT_EQ(run({"build", app.getPath().generic_string(), "--keys", getPath("old-keys"), "--profile", "desktop", "--build", "7", "--output", getPath("first")}), 0) << errors.str();

    EXPECT_EQ(run({"build", app.getPath().generic_string(), "--keys", getPath("keys"), "--profile", "desktop", "--build", "7", "--output", getPath("second"), "--previous", getPath("first")}), 1);
    EXPECT_NE(errors.str().find("Error: The manifest is signed by the key \""), std::string::npos) << errors.str();
    EXPECT_NE(errors.str().find("which this app does not trust."), std::string::npos) << errors.str();
}

TEST_F(ContentToolTest, BuildsShardsOfTheSizeThatItsTargetNames) {
    constexpr std::size_t kFileSize = 256 * 1024;
    for (std::uint64_t index = 0; index < 4; ++index) {
        const std::vector<std::uint8_t> bytes = test::TestFiles::randomBytes(kFileSize, index + 1);
        app.write("content/world/part-" + std::to_string(index) + ".bin", std::string(bytes.begin(), bytes.end()));
    }

    ASSERT_EQ(run({"keys", "create", getPath("keys"), "--identifier", "com.haylen.app.tests"}), 0) << errors.str();
    // clang-format off
    const auto build = [this](const std::string& name, std::vector<std::string> extra) {
        std::vector<std::string> arguments = {"build", app.getPath().generic_string(), "--keys", getPath("keys"), "--profile", "android", "--build", "7", "--output", getPath(name)};
        arguments.insert(arguments.end(), extra.begin(), extra.end());
        return run(arguments);
    };
    const auto largestShard = [this](const std::string& name) {
        std::uintmax_t largest = 0;
        for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(getPath(name))) {
            largest = entry.path().extension() == ".hpak" ? std::max(largest, entry.file_size()) : largest;
        }

        return largest;
    };
    // clang-format on

    ASSERT_EQ(build("whole", {}), 0) << errors.str();
    EXPECT_GT(largestShard("whole"), 4 * kFileSize) << "The default target keeps the content in one shard.";
    ASSERT_EQ(build("split", {"--shard-target", std::to_string(kFileSize)}), 0) << errors.str();
    EXPECT_LE(largestShard("split"), kFileSize + kFileSize / 4) << "A shard passes its target by at most one record.";
    ASSERT_EQ(run({"verify", getPath("split"), "--keys", getPath("keys")}), 0) << errors.str();

    EXPECT_EQ(build("empty", {"--shard-target", "0"}), 1);
    EXPECT_EQ(errors.str(), "Error: The option \"--shard-target\" takes a size above zero bytes.\n");
}

TEST_F(ContentToolTest, MarksTheCodeOfTheCompilersOfLanguageRuntimes) {
    app.write("source/tiny/main.tinyc", "tinyc 1\nlog Hello\n");
    ASSERT_EQ(run({"keys", "create", getPath("keys"), "--identifier", "com.haylen.app.tests"}), 0) << errors.str();
    const std::vector<std::string> build = {"build", app.getPath().generic_string(), "--keys", getPath("keys"), "--profile", "desktop", "--build", "7", "--compiled-code"};

    std::vector<std::string> marked = build;
    marked.insert(marked.end(), {".tinyc,.wasm", "--output", getPath("marked")});
    ASSERT_EQ(run(marked), 0) << errors.str();
    ASSERT_EQ(run({"inspect", getPath("marked"), "--keys", getPath("keys")}), 0) << errors.str();
    EXPECT_NE(output.str().find("File \"source/tiny/main.tinyc\" holds 18 bytes of compiled code, required"), std::string::npos) << output.str();

    std::vector<std::string> lua = build;
    lua.insert(lua.end(), {".lua", "--output", getPath("lua")});
    EXPECT_EQ(run(lua), 1);
    EXPECT_NE(errors.str().find("other than \".lua\", not \".lua\""), std::string::npos) << errors.str();
}

TEST_F(ContentToolTest, MeasuresTheShaderPackagesOfAnAppOrWritesThemIntoAnOutput) {
    app.write("haylen.json", R"({"name": "Tool Test", "graphics3d": {"features": ["shadows"]}})");
    const std::vector<std::string> command = {"shaders", "--app", app.getPath().generic_string(), "--sdk", makeSmallSdk(), "--json"};

    ASSERT_EQ(run(command), 0) << errors.str();
    const haylen::core::Json measured = haylen::core::Json::parse(output.str());
    EXPECT_TRUE(measured.at("declared").get<bool>());
    EXPECT_LT(measured.at("bytes").get<std::uint64_t>(), measured.at("fullBytes").get<std::uint64_t>());

    // The particles keep the variants without the features that the app leaves out, and not the package as a whole or nothing of it.
    const haylen::core::Json& packages = measured.at("packages");
    const auto particles = std::ranges::find_if(packages, [](const haylen::core::Json& package) { return package.at("name") == "particle3d"; });
    ASSERT_NE(particles, packages.end());
    EXPECT_GT(particles->at("keptVariants").get<std::size_t>(), 0U);
    EXPECT_LT(particles->at("keptVariants").get<std::size_t>(), particles->at("variants").get<std::size_t>());
    EXPECT_FALSE(std::filesystem::exists(app.getPath() / "haylen-shaders"));
    EXPECT_EQ(std::distance(std::filesystem::directory_iterator(work.getPath()), std::filesystem::directory_iterator()), 1) << "Measuring wrote something beside the SDK.";

    std::vector<std::string> writing = command;
    writing.insert(writing.end() - 1, {"--output", getPath("product")});
    ASSERT_EQ(run(writing), 0) << errors.str();
    EXPECT_EQ(haylen::core::Json::parse(output.str()), measured);
    std::uint64_t written = 0;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(getPath("product/haylen-shaders"))) {
        written += entry.file_size();
    }

    EXPECT_EQ(written, measured.at("bytes").get<std::uint64_t>());
}

// The tooling makes the bytecode of a package ahead of time by what this command tells of it, so a package without variants of 3D reads as one mix and a file that is no package stops the build with its name.
TEST_F(ContentToolTest, TellsTheStagesAndTheMixesOfTheFeaturesOf3DOfThePackagesOfAFolder) {
    const std::filesystem::path shaders = test::TestPaths::getShaders();
    std::filesystem::create_directories(work.getPath() / "app" / "content");
    std::filesystem::copy_file(shaders / "haylen-shaders" / "particle3d.shader", work.getPath() / "app" / "content" / "sparks.shader");
    std::filesystem::copy_file(shaders / "haylen-shaders" / "atmosphere3d.shader", work.getPath() / "app" / "air.shader");

    ASSERT_EQ(run({"variants", getPath("app"), "--json"}), 0) << errors.str();
    const haylen::core::Json report = haylen::core::Json::parse(output.str());
    ASSERT_EQ(report.size(), 2U);
    EXPECT_EQ(report[0].at("path"), "air.shader");
    EXPECT_EQ(report[0].at("mixes"), 1);
    EXPECT_EQ(report[0].at("listed"), false);
    ASSERT_FALSE(report[0].at("stages").empty());
    for (const auto& [language, count] : report[0].at("stages").items()) {
        EXPECT_EQ(count, 4) << language;
        EXPECT_GT(report[1].at("stages").at(language), count) << language;
    }

    EXPECT_EQ(report[1].at("path"), "content/sparks.shader");
    EXPECT_GT(report[1].at("mixes").get<std::size_t>(), 1U);

    test::TestFiles::write(work.getPath() / "app" / "broken.shader", "no package");
    EXPECT_EQ(run({"variants", getPath("app"), "--json"}), 1);
    EXPECT_NE(errors.str().find("broken.shader"), std::string::npos) << errors.str();
}

// An app without the features of 3D in its `haylen.json` keeps every variant, so it carries each package of the SDK as the SDK keeps it, byte for byte.
TEST_F(ContentToolTest, CarriesThePackagesThatAnAppKeepsWholeAsTheSdkKeepsThem) {
    const std::filesystem::path sdk = makeSmallSdk();
    ASSERT_EQ(run({"shaders", "--app", app.getPath().generic_string(), "--sdk", sdk.generic_string(), "--output", getPath("product"), "--json"}), 0) << errors.str();

    int compared = 0;
    for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(sdk / "haylen-shaders")) {
        const std::filesystem::path carried = work.getPath() / "product" / "haylen-shaders" / entry.path().filename();
        EXPECT_TRUE(test::TestFiles::read(carried) == test::TestFiles::read(entry.path())) << entry.path().filename().string();
        ++compared;
    }

    EXPECT_GT(compared, 0);
}

// The features of the shaders of 3D that an app leaves out are those that no feature of its `haylen.json` keeps, whether one or several would keep them, none for an app without the key, and an app with an empty list draws nothing in 3D.
TEST_F(ContentToolTest, TellsTheFeaturesOfTheShadersOf3DThatAnAppLeavesOut) {
    // clang-format off
    const auto features = [&](const std::string& section) {
        app.write("haylen.json", R"({"name": "Tool Test")" + section + "}");
        EXPECT_EQ(run({"features", "--app", app.getPath().generic_string(), "--json"}), 0) << errors.str();
        return haylen::core::Json::parse(output.str());
    };
    // clang-format on

    const haylen::core::Json undeclared = features("");
    EXPECT_FALSE(undeclared.at("declared").get<bool>());
    EXPECT_TRUE(undeclared.at("draws3d").get<bool>());
    EXPECT_TRUE(undeclared.at("leftOut").empty());

    const haylen::core::Json shadows = features(R"(, "graphics3d": {"features": ["shadows", "screenEffects"]})");
    EXPECT_TRUE(shadows.at("draws3d").get<bool>());
    const std::vector<std::string> leftOut = shadows.at("leftOut").get<std::vector<std::string>>();
    for (const std::string_view kept : {"caster", "gbuffer", "occlusion", "shadows"}) {
        EXPECT_EQ(std::ranges::count(leftOut, kept), 0) << kept;
    }

    for (const std::string_view dropped : {"caustics", "pcss", "preskinned", "skin"}) {
        EXPECT_EQ(std::ranges::count(leftOut, dropped), 1) << dropped;
    }

    EXPECT_FALSE(features(R"(, "graphics3d": {"features": []})").at("draws3d").get<bool>());
}

// The source folder of an app lacks the plugins that come from a path or a repository, which only the staged package holds, and the shaders of 3D need only its `haylen.json`.
TEST_F(ContentToolTest, MeasuresTheShaderPackagesOfAnAppWhosePluginsComeFromElsewhere) {
    app.write("haylen.json", R"({"name": "Tool Test", "graphics3d": {"features": []}, "plugins": {"near": {"path": "../near"}, "far": {"git": "https://example.com/far.git", "ref": "main"}}})");

    ASSERT_EQ(run({"shaders", "--app", app.getPath().generic_string(), "--sdk", makeSmallSdk(), "--json"}), 0) << errors.str();
    EXPECT_TRUE(haylen::core::Json::parse(output.str()).at("declared").get<bool>());
}

} // namespace haylen::lua::content
