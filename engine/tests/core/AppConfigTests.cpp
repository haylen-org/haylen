#include <gtest/gtest.h>

#include <array>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/AppConfig.hpp"
#include "haylen/io/MemoryPackage.hpp"
#include "support/TestFiles.hpp"

namespace haylen::core {

class AppConfigTest : public ::testing::Test {
  protected:
    // The location of the packages of the tests, which names the apps whose "haylen.json" names no identifier.
    static constexpr const char* kLocation = "https://example.com/apps/app";

    // Returns the message that refuses the document, or an empty text when the document is valid.
    [[nodiscard]] static std::string refusal(const std::string& document) {
        try {
            static_cast<void>(AppConfig::fromJson(Json::parse(document)));
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }

    // Returns the message that refuses a package with the `haylen.json` and the group manifest, or an empty text when the package is valid.
    [[nodiscard]] static std::string refusalOfPackage(const std::string& document, const std::string& groups) {
        io::MemoryPackage package("app", {{"haylen.json", test::TestFiles::bytes(document)}, {"content/groups.json", test::TestFiles::bytes(groups)}}, kLocation);
        try {
            AppConfig config = AppConfig::fromPackage(package);
            config.content.expandGroups(package);
        } catch (const std::invalid_argument& error) {
            return error.what();
        }

        return {};
    }
};

TEST_F(AppConfigTest, ReadsEveryField) {
    // clang-format off
    const AppConfig config = AppConfig::fromJson(Json::parse(R"({
        "name": "Haylen Island",
        "identifier": "com.haylen.app.island",
        "version": "2.0.0",
        "build": 14,
        "window": {"title": "Island", "width": 800, "height": 600, "fullscreen": true, "maxPixelDensity": 2, "resizable": false, "vsync": false, "framePacing": false, "sampleCount": 4},
        "design": {"width": 1280, "height": 720, "scaling": "fit"},
        "orientation": "portrait",
        "fixedRate": 30,
        "maxFrameTime": 0.1,
        "clearColor": "#102030",
        "splash": {"logo": "ui/logo.png", "background": "#405060", "darkBackground": "#FF000000", "duration": 1.5, "fadeOut": 0.5},
        "input": {"mouseAsTouch": true, "touchResampling": false, "scrollSpeed": 0.5, "returnHold": {"escape": false, "back": true}},
        "ui": {"scaleMode": "physical", "scale": 1.25},
        "native": {"game_platform": {"files": {"macos": "platform/apple/libgame_platform.dylib"}}}
    })"));
    // clang-format on

    EXPECT_EQ(config.name, "Haylen Island");
    EXPECT_EQ(config.identifier, "com.haylen.app.island");
    EXPECT_EQ(config.version, "2.0.0");
    EXPECT_EQ(config.build, 14U);
    EXPECT_EQ(config.window.title, "Island");
    EXPECT_EQ(config.window.width, 800);
    EXPECT_TRUE(config.window.fullscreen);
    EXPECT_FLOAT_EQ(config.window.maxPixelDensity.value_or(0.0F), 2.0F);
    EXPECT_FALSE(config.window.framePacing);
    EXPECT_FALSE(config.window.resizable);
    EXPECT_FALSE(config.window.vsync);
    EXPECT_EQ(config.window.sampleCount, 4);
    EXPECT_EQ(config.designSize, math::Vec2(1280.0F, 720.0F));
    EXPECT_EQ(config.scaling, viewport::ScalingPolicy::Fit);
    EXPECT_EQ(config.orientation, platform::Orientation::Portrait);
    EXPECT_EQ(config.fixedRate, 30.0);
    EXPECT_EQ(config.clearColor, math::Color::fromHex(0xFF102030U));
    EXPECT_EQ(config.splash.logo, "ui/logo.png");
    EXPECT_EQ(config.splash.background, math::Color::fromHex(0xFF405060U));
    EXPECT_EQ(config.splash.darkBackground, math::Color::fromHex(0xFF000000U));
    EXPECT_EQ(config.splash.duration, 1.5F);
    EXPECT_EQ(config.splash.fadeOut, 0.5F);
    EXPECT_TRUE(config.input.mouseAsTouch);
    EXPECT_FALSE(config.input.touchAsMouse);
    EXPECT_EQ(config.input.scrollSpeed, 0.5F);
    EXPECT_FALSE(config.input.touchResampling);
    EXPECT_EQ(config.input.returnHold.escape, false);
    EXPECT_EQ(config.input.returnHold.back, true);
    EXPECT_FALSE(config.input.returnHold.fingers.has_value());
    EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json{{"input", {{"returnHold", {{"home", false}}}}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json{{"input", {{"scrollSpeed", 0}}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json{{"input", {{"mouseAsFinger", true}}}})), std::invalid_argument);
    EXPECT_EQ(config.uiScaling.mode, ui::Scaling::Mode::Physical);
    EXPECT_EQ(config.uiScaling.factor, 1.25F);
    EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json{{"ui", {{"scaleMode", "huge"}}}})), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json{{"ui", {{"scale", 9}}}})), std::invalid_argument);
    EXPECT_EQ(AppConfig::fromJson(Json{{"clearColor", "#102030"}}).splash.background, math::Color::fromHex(0xFF102030U));

    // Without a splash section the launch screen keeps no dark background, lasts until the first frame and fades out over a quarter of a second.
    const AppConfig::Splash plain = AppConfig::fromJson(Json::object()).splash;
    EXPECT_FALSE(plain.darkBackground.has_value());
    EXPECT_EQ(plain.duration, 0.0F);
    EXPECT_EQ(plain.fadeOut, 0.25F);
    EXPECT_EQ(config.native.at("game_platform").at("files").at("macos"), "platform/apple/libgame_platform.dylib");
    EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json{{"native", Json::array()}})), std::invalid_argument);

    const AppConfig roundTrip = AppConfig::fromJson(config.toJson());
    EXPECT_EQ(roundTrip.toJson(), config.toJson());

    for (const char* scaling : {"fit", "fill", "stretch", "expand", "pixelPerfect"}) {
        EXPECT_EQ(AppConfig::fromJson(Json{{"design", {{"scaling", scaling}}}}).toJson().at("design").at("scaling"), scaling);
    }

    for (const char* orientation : {"landscape", "portrait", "any"}) {
        EXPECT_EQ(AppConfig::fromJson(Json{{"orientation", orientation}}).toJson().at("orientation"), orientation);
    }

    EXPECT_EQ(AppConfig::fromJson(Json::object()).window.title, "Haylen App");
}

// An app without a name, with an empty one or with null is the app of the default name, the one that the tooling gives its projects.
TEST_F(AppConfigTest, AnAppWithoutANameTakesTheDefaultName) {
    const std::array<Json, 3> documents{Json::object(), Json{{"name", ""}}, Json{{"name", nullptr}}};
    for (const Json& document : documents) {
        const AppConfig config = AppConfig::fromJson(document);
        EXPECT_EQ(config.name, AppConfig::kDefaultName) << document.dump();
        EXPECT_EQ(config.window.title, AppConfig::kDefaultName) << document.dump();
        EXPECT_EQ(config.company, AppConfig::kDefaultName) << document.dump();
    }

    EXPECT_EQ(AppConfig::fromJson(Json{{"name", "Sky Garden"}}).name, "Sky Garden");
}

// The sections that the application reads itself stay as they are for it, and the engine refuses them for an application that does not read them.
TEST_F(AppConfigTest, KeepsTheSectionsThatTheApplicationReads) {
    const Json document = Json::parse(R"({"name": "Sections", "lua": {"autoloads": ["state"]}})");
    static constexpr std::array<std::string_view, 1> kSections{"lua"};
    const AppConfig config = AppConfig::fromJson(document, kSections);

    ASSERT_TRUE(config.sections.contains("lua"));
    EXPECT_EQ(config.sections.at("lua"), document.at("lua"));
    EXPECT_EQ(config.toJson().at("lua"), document.at("lua"));
    EXPECT_EQ(refusal(document.dump()), "The file \"haylen.json\" has the unknown key \"lua\".");
    EXPECT_FALSE(AppConfig::fromJson(Json::object(), kSections).sections.contains("lua"));
}

// A reader that runs none of the plugins of the app keeps every section that the engine does not read, while the keys of the engine keep their checks.
TEST_F(AppConfigTest, KeepsEverySectionForAReaderThatRunsNoPlugin) {
    const Json document = Json::parse(R"({"name": "Sections", "lua": {"autoloads": ["state"]}, "physics3d": {"velocitySteps": 12}})");
    const AppConfig config = AppConfig::fromJsonKeepingSections(document);

    EXPECT_EQ(config.sections.at("lua"), document.at("lua"));
    EXPECT_EQ(config.sections.at("physics3d"), document.at("physics3d"));
    EXPECT_THROW(static_cast<void>(AppConfig::fromJsonKeepingSections(Json{{"window", {{"width", 0}}}})), std::invalid_argument);
    EXPECT_EQ(refusal(document.dump()), "The file \"haylen.json\" has the unknown key \"lua\".");
}

// The sections that only the tooling reads hold objects, which the engine keeps out of its configuration.
TEST_F(AppConfigTest, ChecksOnlyTheTypesOfTheSectionsOfTheTooling) {
    EXPECT_NO_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(R"({"textures": {"profiles": {}}, "models": {"rules": []}, "xr": {"modes": ["immersiveVr"]}})"))));
    EXPECT_NO_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(R"({"icon": "icon.svg"})"))));
    EXPECT_EQ(refusal(R"({"icon": 4})"), "The key \"icon\" of \"haylen.json\" needs an object, not 4.");
    EXPECT_EQ(refusal(R"({"textures": []})"), "The key \"textures\" of \"haylen.json\" needs an object, not [].");
    EXPECT_EQ(refusal(R"({"xr": "immersiveVr"})"), "The key \"xr\" of \"haylen.json\" needs an object, not \"immersiveVr\".");
}

TEST_F(AppConfigTest, ReadsWhetherTheAppReachesTheXrRuntimeOfTheSystemThroughOpenXr) {
    const AppConfig plain = AppConfig::fromJson(Json::object());
    EXPECT_FALSE(plain.xr.openXr);
    EXPECT_TRUE(plain.xr.openXrExtensions.empty());

    const AppConfig config = AppConfig::fromJson(Json::parse(R"({"xr": {"modes": ["immersiveVr"], "openXr": true, "openXrExtensions": ["XR_FB_passthrough"]}})"));
    EXPECT_TRUE(config.xr.openXr);
    EXPECT_EQ(config.xr.openXrExtensions, std::vector<std::string>{"XR_FB_passthrough"});
    EXPECT_EQ(AppConfig::fromJson(config.toJson()).xr.openXrExtensions, config.xr.openXrExtensions);
    EXPECT_EQ(refusal(R"({"xr": {"openXr": "yes"}})"), "The key \"xr.openXr\" of \"haylen.json\" needs true or false, not \"yes\".");
    EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(R"({"xr": {"openXrExtensions": [""]}})"))), std::invalid_argument);
    EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(R"({"xr": {"runtime": "openXr"}})"))), std::invalid_argument);
}

// The description, the company and the copyright that desktops and installers show follow the name of the app until it gives its own, and the website stays empty.
TEST_F(AppConfigTest, ThePublisherFollowsTheNameUntilTheAppGivesItsOwn) {
    const AppConfig named = AppConfig::fromJson(Json{{"name", "Haylen Island"}});
    EXPECT_EQ(named.description, "Haylen Island");
    EXPECT_EQ(named.company, "Haylen Island");
    EXPECT_EQ(named.copyright, "Copyright \xC2\xA9 Haylen Island");

    const AppConfig published = AppConfig::fromJson(Json{{"name", "Haylen Island"}, {"description", "Sail between islands."}, {"company", "Harbor Games"}});
    EXPECT_EQ(published.description, "Sail between islands.");
    EXPECT_EQ(published.copyright, "Copyright \xC2\xA9 Harbor Games");
    EXPECT_EQ(AppConfig::fromJson(Json{{"copyright", "Copyright 2026 Harbor Games"}}).copyright, "Copyright 2026 Harbor Games");
    EXPECT_EQ(published.toJson().at("company"), "Harbor Games");
    EXPECT_EQ(named.website, "");
    EXPECT_EQ(AppConfig::fromJson(Json{{"website", "https://harbor.example"}}).toJson().at("website"), "https://harbor.example");
    EXPECT_EQ(AppConfig::fromJson(Json::object()).toJson().at("copyright"), AppConfig{}.copyright);
}

// The build number grows with every upload, apart from the version that people see, and stays within the version codes that Google Play takes.
TEST_F(AppConfigTest, TheBuildNumberIsAWholeNumberFromOne) {
    EXPECT_EQ(AppConfig::fromJson(Json::object()).build, 1U);
    EXPECT_EQ(AppConfig::fromJson(Json{{"build", AppConfig::kMaxBuild}}).toJson().at("build"), AppConfig::kMaxBuild);
    EXPECT_EQ(AppConfig::fromJson(Json::parse(R"({"build": 2.0})")).build, 2U);

    for (const char* document : {R"({"build": 0})", R"({"build": -3})", R"({"build": 2.5})", R"({"build": "7"})", R"({"build": 2100000001})", R"({"build": 18446744073709551615})"}) {
        EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(document))), std::invalid_argument) << document;
    }

    try {
        static_cast<void>(AppConfig::fromJson(Json{{"build", "7"}}));
        FAIL() << "A build number in a string must be refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The key \"build\" of \"haylen.json\" needs a whole number from 1 to 2100000000 that grows with every upload of the app, not \"7\".");
    }
}

// An identifier or a version of another form would leave the app without storage or without a form that the stores take, so the start names the key and the form.
TEST_F(AppConfigTest, RefusesAnIdentifierOrAVersionOfAnotherForm) {
    EXPECT_EQ(AppConfig::fromJson(Json{{"identifier", "com.example-2.Game3"}}).identifier, "com.example-2.Game3");
    for (const char* identifier : {"", "game", "com.", ".com.game", "com..game", "com.2game", "com.-game", "com.my game", "com.jo\u00E3o"}) {
        EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json{{"identifier", identifier}})), std::invalid_argument) << identifier;
    }

    for (const char* version : {"3", "3.1", "3.1.20"}) {
        EXPECT_EQ(AppConfig::fromJson(Json{{"version", version}}).version, version);
    }

    for (const char* version : {"", "1.", "1..2", "v1", "1.0-beta", "1.2.3.4"}) {
        EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json{{"version", version}})), std::invalid_argument) << version;
    }

    try {
        static_cast<void>(AppConfig::fromJson(Json{{"version", "beta"}}));
        FAIL() << "A version without numbers must be refused.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The key \"version\" of \"haylen.json\" needs one to three numbers separated by dots, such as \"1.2.0\", not \"beta\".");
    }
}

// A mistake of syntax in "haylen.json" names the file, its line and its column.
TEST_F(AppConfigTest, NamesTheLineOfAMistakeOfSyntax) {
    EXPECT_EQ(refusalOfPackage("{\n  \"name\": \"Cave\",\n  \"version\": 1.0.0\n}", "{}"), "The file \"haylen.json\" is not valid JSON. Check line 3, column 17.");
}

TEST_F(AppConfigTest, RejectsInvalidValues) {
    for (const char* document : {R"([])", R"({"name": 3})", R"({"company": 3})", R"({"description": false})", R"({"window": {"width": 0}})", R"({"design": {"scaling": "zoom"}})", R"({"design": {"height": -1}})", R"({"orientation": "sideways"})", R"({"fixedRate": 0})", R"({"clearColor": "blue"})", R"({"title": "typo"})", R"({"window": {"fullScreen": true}})", R"({"design": {"widht": 10}})", R"({"splash": {"background": "blue"}})", R"({"splash": {"image": "logo.png"}})", R"({"splash": {"darkBackground": ""}})", R"({"splash": {"duration": -1}})", R"({"splash": {"fadeOut": "slow"}})"}) {
        EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(document))), std::invalid_argument) << document;
    }

    // An empty text is a value like any other, never a way to ask for the default.
    for (const char* document : {R"({"window": {"statusBar": ""}})", R"({"window": {"statusBarColor": ""}})", R"({"design": {"scaling": ""}})", R"({"ui": {"scaleMode": ""}})", R"({"debug": {"stats": ""}})", R"({"orientation": ""})", R"({"clearColor": ""})"}) {
        EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(document))), std::invalid_argument) << document;
    }
}

TEST_F(AppConfigTest, RefusesNumbersThatTheirFieldsCannotHold) {
    EXPECT_EQ(refusal(R"({"window": {"width": 800.5}})"), "The key \"window.width\" of \"haylen.json\" needs a whole number, not 800.5.");
    EXPECT_EQ(refusal(R"({"window": {"height": 1e20}})"), "The key \"window.height\" of \"haylen.json\" needs a whole number, not 1e+20.");
    EXPECT_EQ(refusal(R"({"window": {"frameRate": -1e300}})"), "The key \"window.frameRate\" of \"haylen.json\" needs a whole number, not -1e+300.");
    EXPECT_EQ(refusal(R"({"window": {"sampleCount": 4294967300}})"), "The key \"window.sampleCount\" of \"haylen.json\" needs a whole number from -2147483648 to 2147483647, not 4294967300.");
    EXPECT_EQ(refusal(R"({"window": {"width": 0}})"), "The key \"window.width\" of \"haylen.json\" needs a whole number of at least 1, not 0.");
    EXPECT_EQ(refusal(R"({"splash": {"duration": 1e300}})"), "The key \"splash.duration\" of \"haylen.json\" needs a number of the range of a float, not 1e+300.");
    EXPECT_EQ(refusal(R"({"maxFixedSteps": 0})"), "The key \"maxFixedSteps\" of \"haylen.json\" needs a whole number of fixed steps in a frame from 1 to 240, not 0.");
}

// An app asks for the GPU that uses the least power of a machine that has two, or for the software rasterizer, and draws on the most powerful GPU otherwise.
TEST_F(AppConfigTest, ReadsTheAdapterTheRangeAndTheColorSpaceOfTheWindow) {
    const AppConfig plain = AppConfig::fromJson(Json::object());
    EXPECT_EQ(plain.window.adapter, gpu::DeviceOptions::Adapter::HighPerformance);
    EXPECT_EQ(plain.window.dynamicRange, platform::Window::DynamicRange::Standard);
    EXPECT_EQ(plain.window.colorSpace, platform::Window::ColorSpace::Srgb);

    const Json window{{"adapter", "lowPower"}, {"dynamicRange", "extended"}, {"colorSpace", "displayP3"}, {"depthStencil", true}};
    const AppConfig config = AppConfig::fromJson(Json{{"window", window}});
    EXPECT_EQ(config.window.adapter, gpu::DeviceOptions::Adapter::LowPower);
    EXPECT_EQ(config.window.dynamicRange, platform::Window::DynamicRange::Extended);
    EXPECT_EQ(config.window.colorSpace, platform::Window::ColorSpace::DisplayP3);
    EXPECT_FALSE(plain.window.depthStencil);
    EXPECT_TRUE(config.window.depthStencil);

    const Json written = config.toJson().at("window");
    for (const auto& [key, value] : window.items()) {
        EXPECT_EQ(written.at(key), value) << key;
    }
}

// The window tries the graphics APIs of the list first, each named once, and an empty list leaves the order of the platform.
TEST_F(AppConfigTest, ReadsTheGraphicsApisTheWindowTriesFirst) {
    EXPECT_TRUE(AppConfig::fromJson(Json::object()).window.graphicsApis.empty());
    const AppConfig config = AppConfig::fromJson(Json::parse(R"({"window": {"graphicsApis": ["vulkan", "openGl"]}})"));
    EXPECT_EQ(config.window.graphicsApis, (std::vector<gpu::Api>{gpu::Api::Vulkan, gpu::Api::OpenGl}));
    EXPECT_EQ(config.toJson().at("window").at("graphicsApis"), Json::parse(R"(["vulkan", "openGl"])"));

    EXPECT_EQ(refusal(R"({"window": {"graphicsApis": ["vulkan", "glide"]}})"), "The key \"window.graphicsApis[1]\" of \"haylen.json\" needs \"metal\", \"direct3D11\", \"direct3D12\", \"vulkan\", \"openGl\", \"openGlEs\", \"webGl2\", \"webGpu\" or \"port\", not \"glide\".");
    EXPECT_EQ(refusal(R"({"window": {"graphicsApis": ["none"]}})"), "The key \"window.graphicsApis[0]\" of \"haylen.json\" needs \"metal\", \"direct3D11\", \"direct3D12\", \"vulkan\", \"openGl\", \"openGlEs\", \"webGl2\", \"webGpu\" or \"port\", not \"none\".");
    EXPECT_EQ(refusal(R"({"window": {"graphicsApis": ["metal", "metal"]}})"), "The \"window.graphicsApis\" of \"haylen.json\" names \"metal\" twice.");
    EXPECT_EQ(refusal(R"({"window": {"graphicsApis": "metal"}})"), "The key \"window.graphicsApis\" of \"haylen.json\" needs a list, not \"metal\".");
}

TEST_F(AppConfigTest, ReadsHowTheContentReachesTheDevice) {
    const AppConfig config = AppConfig::fromJson(Json::parse(R"({"content": {"updates": {"baseUrl": "https://cdn.example.com/game/", "channel": "beta"}, "delivery": [{"match": "world/asia/**", "mode": "onDemand"}, {"match": "cinematics/*.webm", "mode": "prefetch"}, {"match": "islands/**", "pack": "islands"}]}})"));
    ASSERT_TRUE(config.content.updates);
    EXPECT_EQ(config.content.updates->baseUrl, "https://cdn.example.com/game/");
    EXPECT_EQ(config.content.updates->channel, "beta");
    EXPECT_TRUE(config.content.updates->enabled);
    EXPECT_EQ(config.content.getDelivery("world/asia/maps/tokyo.tmj"), content::Delivery::OnDemand);
    EXPECT_EQ(config.content.getDelivery("cinematics/intro.webm"), content::Delivery::Prefetch);
    EXPECT_EQ(config.content.getDelivery("cinematics/4k/intro.webm"), content::Delivery::Required);
    EXPECT_EQ(config.content.getDelivery("world/europe/paris.tmj"), content::Delivery::Required);
    EXPECT_EQ(config.content.getPack("islands/coral/reef.tmj"), "islands");
    EXPECT_EQ(config.content.getPack("world/asia/maps/tokyo.tmj"), "");
    const AppConfig again = AppConfig::fromJson(config.toJson());
    EXPECT_EQ(again.content.updates->channel, "beta");
    EXPECT_EQ(again.content.delivery.size(), 3U);
    EXPECT_EQ(again.content.getPack("islands/reef.tmj"), "islands");
    EXPECT_FALSE(AppConfig::fromJson(Json::object()).content.updates);

    // A content server is an `https` address that ends with a slash, or an `http` address of this machine while a release is tested.
    EXPECT_NO_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(R"({"content": {"updates": {"baseUrl": "http://127.0.0.1:8080/tree/"}}})"))));

    for (const char* document : {R"({"content": {"updates": {"baseUrl": "http://cdn.example.com/"}}})", R"({"content": {"updates": {"baseUrl": "https://cdn.example.com"}}})", R"({"content": {"updates": {}}})", R"({"content": {"updates": {"baseUrl": "https://a.com/", "channel": "Stable"}}})", R"({"content": {"delivery": [{"match": "../x", "mode": "onDemand"}]}})", R"({"content": {"delivery": [{"match": "x/**", "mode": "later"}]}})", R"({"content": {"delivery": {"match": "x"}}})", R"({"content": {"delivery": [{"match": "x/**"}]}})", R"({"content": {"delivery": [{"match": "x/**", "mode": "onDemand", "pack": "x"}]}})", R"({"content": {"delivery": [{"match": "x/**", "pack": "Expansion"}]}})", R"({"content": {"cdn": true}})"}) {
        EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(document))), std::invalid_argument) << document;
    }
}

// A rule that names a preload group delivers the files of the group, which the group manifest of the app lists for the asset manager too.
TEST_F(AppConfigTest, DeliversThePreloadGroupsThatRulesName) {
    const std::string app = R"({"content": {"groups": "groups.json", "delivery": [{"group": "asia", "mode": "onDemand"}, {"match": "world/**", "mode": "prefetch"}]}})";
    io::MemoryPackage package("app", {{"haylen.json", test::TestFiles::bytes(app)}, {"content/groups.json", test::TestFiles::bytes(R"({"groups": {"asia": ["world/asia/", {"path": "music/tokyo.ogg", "options": {"stream": true}}]}})")}}, kLocation);
    AppConfig config = AppConfig::fromPackage(package);
    EXPECT_TRUE(config.content.hasGroupRules()) << "Reading the configuration reads no content.";
    config.content.expandGroups(package);
    EXPECT_FALSE(config.content.hasGroupRules());
    EXPECT_EQ(config.content.getDelivery("world/asia/maps/tokyo.tmj"), content::Delivery::OnDemand);
    EXPECT_EQ(config.content.getDelivery("music/tokyo.ogg"), content::Delivery::OnDemand);
    EXPECT_EQ(config.content.getDelivery("world/europe/paris.tmj"), content::Delivery::Prefetch) << "The rules after the group keep their order.";
    EXPECT_EQ(config.content.getDelivery("music/paris.ogg"), content::Delivery::Required);
    EXPECT_EQ(AppConfig::fromJson(AppConfig::fromJson(Json::parse(app)).toJson()).content.delivery.front().group, "asia");

    const std::string asia = R"({"groups": {"asia": ["world/asia/"]}})";
    EXPECT_NE(refusalOfPackage(R"({"content": {"delivery": [{"group": "asia", "mode": "onDemand"}]}})", asia).find("\"content.groups\" must name the group manifest"), std::string::npos);
    EXPECT_NE(refusalOfPackage(R"({"content": {"groups": "groups.json", "delivery": [{"group": "europe", "mode": "onDemand"}]}})", asia).find("names the group \"europe\", which \"content/groups.json\" does not define"), std::string::npos);
    EXPECT_NE(refusalOfPackage(R"({"content": {"groups": "missing.json", "delivery": [{"group": "asia", "mode": "onDemand"}]}})", asia).find("is not in the package"), std::string::npos);
    EXPECT_NE(refusalOfPackage(R"({"content": {"groups": "groups.json", "delivery": [{"group": "asia", "match": "x/**", "mode": "onDemand"}]}})", asia).find("either a \"match\" pattern or the name of a preload \"group\""), std::string::npos);
    EXPECT_NE(refusalOfPackage(R"({"content": {"groups": "groups.json", "delivery": [{"group": "asia", "mode": "onDemand"}]}})", R"({"groups": {"asia": ["../secret/"]}})").find("is not relative to the \"content\" folder"), std::string::npos);
    EXPECT_NE(refusalOfPackage(R"({"content": {"groups": "/groups.json"}})", asia).find("must name a file relative to the \"content\" folder"), std::string::npos);
}

TEST_F(AppConfigTest, ReadsThePluginsOfTheEngineThatTheAppRemovesAndChooses) {
    const AppConfig config = AppConfig::fromJson(Json::parse(R"({"engine": {"remove": ["haylen.physics3d", "haylen.video"], "choose": {"haylen.physics2d.Backends": "my-physics"}}})"));
    EXPECT_EQ(config.engine.remove, (std::vector<std::string>{"haylen.physics3d", "haylen.video"}));
    EXPECT_EQ(config.engine.choose.at("haylen.physics2d.Backends"), "my-physics");
    EXPECT_EQ(AppConfig::fromJson(config.toJson()).engine, config.engine);
    EXPECT_EQ(AppConfig::fromJson(Json::object()).engine, AppConfig::EnginePlugins{});

    io::MemoryPackage package("app", {{"haylen.json", test::TestFiles::bytes(R"({"engine": {"remove": ["haylen.video"]}})")}}, kLocation);
    EXPECT_EQ(AppConfig::readEnginePlugins(package).remove, std::vector<std::string>{"haylen.video"});

    EXPECT_EQ(refusal(R"({"engine": []})"), "The key \"engine\" of \"haylen.json\" needs an object, not [].");
    EXPECT_EQ(refusal(R"({"engine": {"keep": []}})"), "The key \"engine\" of \"haylen.json\" has the unknown key \"keep\". It takes \"add\", \"remove\" or \"choose\".");
    EXPECT_EQ(refusal(R"({"engine": {"remove": "haylen.video"}})"), "The key \"engine.remove\" of \"haylen.json\" needs a list, not \"haylen.video\".");
    EXPECT_EQ(refusal(R"({"engine": {"remove": [""]}})"), "The key \"engine.remove[0]\" of \"haylen.json\" needs the id of a plugin of the engine, such as \"haylen.video\", not \"\".");
    EXPECT_EQ(refusal(R"({"engine": {"remove": ["haylen.video", "haylen.video"]}})"), "The \"engine.remove\" list of \"haylen.json\" names the plugin \"haylen.video\" twice. Name it once.");
    EXPECT_EQ(refusal(R"({"engine": {"choose": {"haylen.physics2d.Backends": 3}}})"), "The key \"engine.choose.haylen.physics2d.Backends\" of \"haylen.json\" needs a text, not 3.");
}

TEST_F(AppConfigTest, ReadsThePluginsOfTheApp) {
    const AppConfig config = AppConfig::fromJson(Json::parse(R"({"plugins": {"ads": {"parameters": {"testMode": true, "placements": ["top"]}, "settings": {"style": "dark"}}, "camera": {"path": "../plugins/camera"}, "share": {"git": "https://example.com/share.git", "ref": "1.0.0"}, "scan": {"archive": "https://example.com/scan.zip", "path": "scan"}, "cloud-analytics": {}}})"));
    EXPECT_EQ(config.plugins.size(), 5U);
    EXPECT_EQ(config.plugins.at("ads").parameters.at("testMode"), true);
    EXPECT_EQ(config.plugins.at("camera").path, "../plugins/camera");
    EXPECT_EQ(config.plugins.at("ads").settings, Json::parse(R"({"style": "dark"})"));
    EXPECT_EQ(config.plugins.at("camera").parameters, Json::object());
    EXPECT_TRUE(config.plugins.at("camera").settings.is_null());
    EXPECT_EQ(config.plugins.at("share").git, "https://example.com/share.git");
    EXPECT_EQ(config.plugins.at("share").ref, "1.0.0");
    EXPECT_EQ(config.plugins.at("scan").archive, "https://example.com/scan.zip");
    EXPECT_TRUE(config.plugins.at("cloud-analytics").path.empty() && config.plugins.at("cloud-analytics").git.empty());
    EXPECT_EQ(AppConfig::fromJson(config.toJson()).plugins, config.plugins);
    EXPECT_TRUE(AppConfig::fromJson(Json::object()).plugins.empty());

    // The section is an object of plugin entries, keyed by ids in `dash-case`, which also keeps every id inside the plugins folder of the package.
    for (const char* document : {R"({"plugins": ["ads"]})", R"({"plugins": {"ads": true}})", R"({"plugins": {"Ads": {}}})", R"({"plugins": {"a--ds": {}}})", R"({"plugins": {"ads-": {}}})", R"({"plugins": {"2d-kit": {}}})", R"({"plugins": {"../ads": {}}})", R"({"plugins": {"": {}}})"}) {
        EXPECT_THROW(static_cast<void>(AppConfig::fromJson(Json::parse(document))), std::invalid_argument) << document;
    }

    EXPECT_EQ(refusal(R"({"plugins": {"ads": []}})"), "The key \"plugins.ads\" of \"haylen.json\" needs an object, not [].");
    EXPECT_EQ(refusal(R"({"plugins": {"ads": {"testMode": true}}})"), "The key \"plugins.ads\" of \"haylen.json\" has the unknown key \"testMode\". It takes \"path\", \"git\", \"ref\", \"archive\", \"parameters\" or \"settings\".");
    EXPECT_EQ(refusal(R"({"plugins": {"ads": {"path": 3}}})"), "The key \"plugins.ads.path\" of \"haylen.json\" needs a text, not 3.");
    EXPECT_EQ(refusal(R"({"plugins": {"ads": {"git": ""}}})"), "The key \"plugins.ads.git\" of \"haylen.json\" needs a text that is not empty, not \"\".");
    EXPECT_EQ(refusal(R"({"plugins": {"ads": {"ref": "main"}}})"), "The \"ref\" of the plugin \"ads\" in \"haylen.json\" picks a branch, tag or commit of a git repository, so it needs \"git\".");
    EXPECT_EQ(refusal(R"({"plugins": {"ads": {"git": "https://example.com/ads.git", "archive": "ads.zip"}}})"), "The plugin \"ads\" in \"haylen.json\" names a \"git\" repository and an \"archive\". Name the one it comes from.");
    EXPECT_EQ(refusal(R"({"plugins": {"ads": {"parameters": []}}})"), "The key \"plugins.ads.parameters\" of \"haylen.json\" needs an object, not [].");
    EXPECT_EQ(refusal(R"({"plugins": {"ads": {"settings": "dark"}}})"), "The key \"plugins.ads.settings\" of \"haylen.json\" needs an object, not \"dark\".");

    // A plugin of a repository may lie in a folder of it, which "path" names next to "git".
    const AppConfig nested = AppConfig::fromJson(Json::parse(R"({"plugins": {"ads": {"git": "https://example.com/plugins.git", "ref": "main", "path": "ads"}}})"));
    EXPECT_EQ(nested.plugins.at("ads").git, "https://example.com/plugins.git");
    EXPECT_EQ(nested.plugins.at("ads").ref, "main");
    EXPECT_EQ(nested.plugins.at("ads").path, "ads");

    // Every plugin of `haylen.json` has its manifest in the package, which only the tooling stages for a plugin that `haylen.json` references elsewhere.
    io::MemoryPackage package("app", {{"haylen.json", test::TestFiles::bytes(R"({"plugins": {"ads": {}}})")}}, kLocation);
    try {
        static_cast<void>(AppConfig::fromPackage(package));
        FAIL() << "The package has no manifest for the plugin.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The plugin \"ads\" in \"haylen.json\" has no \"plugins/ads/plugin.json\" in the package.");
    }

    package.setFile("plugins/ads/plugin.json", test::TestFiles::bytes(R"({"contract": 1, "id": "ads", "version": "1.0.0", "platforms": ["ios"]})"));
    EXPECT_EQ(AppConfig::fromPackage(package).plugins.size(), 1U);

    package.setFile("haylen.json", test::TestFiles::bytes(R"({"plugins": {"ads": {}, "camera": {"path": "../plugins/camera"}}})"));
    try {
        static_cast<void>(AppConfig::fromPackage(package));
        FAIL() << "A folder package lacks a referenced plugin.";
    } catch (const std::invalid_argument& error) {
        EXPECT_STREQ(error.what(), "The plugin \"camera\" in \"haylen.json\" comes from a \"path\", a \"git\" repository or an \"archive\", so the package has no \"plugins/camera/plugin.json\". Run the app with \"haylen app run\", which places every plugin in the package wherever it comes from.");
    }

    package.setFile("plugins/camera/plugin.json", test::TestFiles::bytes(R"({"contract": 1, "id": "camera", "version": "1.0.0", "platforms": ["ios"]})"));
    EXPECT_EQ(AppConfig::fromPackage(package).plugins.size(), 2U);
}

// The tooling builds the app from its category, its kind, its C++ sources, the sections of its platforms and its build profiles, so the engine takes them and checks only their values and types.
TEST_F(AppConfigTest, TakesTheSectionsOfTheToolingAndChecksTheirTypes) {
    EXPECT_NO_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"category": "game", "kind": "cpp", "cpp": {"sources": ["src"]}, "platforms": {"ios": {"infoPlist": {}}, "android": {}}, "profiles": {"steam": {"formats": ["steam"]}}})"))));
    EXPECT_NO_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"kind": "lua"})"))));
    EXPECT_NO_THROW(static_cast<void>(core::AppConfig::fromJson(core::Json::parse(R"({"kind": "rust"})"))));

    // clang-format off
    const auto failure = [](const char* document) {
        try {
            static_cast<void>(core::AppConfig::fromJson(core::Json::parse(document)));
        } catch (const std::invalid_argument& error) {
            return std::string(error.what());
        }
        return std::string();
    };
    // clang-format on
    const std::string categories = "\"game\", \"entertainment\", \"education\", \"productivity\", \"utility\", \"graphics\", \"music\", \"video\", \"social\" or \"developer\"";
    EXPECT_EQ(failure(R"({"category": "racing"})"), "The key \"category\" of \"haylen.json\" needs " + categories + ", not \"racing\".");
    EXPECT_EQ(failure(R"({"category": 1})"), "The key \"category\" of \"haylen.json\" needs " + categories + ", not 1.");
    const std::string kinds = "\"lua\", \"cpp\" or the kind of a language runtime, a name of lowercase letters and digits that starts with a letter";
    EXPECT_EQ(failure(R"({"kind": "C#"})"), "The key \"kind\" of \"haylen.json\" needs " + kinds + ", not \"C#\".");
    EXPECT_EQ(failure(R"({"kind": 1})"), "The key \"kind\" of \"haylen.json\" needs a text, not 1.");
    EXPECT_EQ(failure(R"({"cpp": ["src"]})"), "The key \"cpp\" of \"haylen.json\" needs an object, not [\"src\"].");
    EXPECT_EQ(failure(R"({"platforms": []})"), "The key \"platforms\" of \"haylen.json\" needs an object, not [].");
    EXPECT_EQ(failure(R"({"platforms": {"ios": true}})"), "The key \"platforms.ios\" of \"haylen.json\" needs an object, not true.");
    EXPECT_EQ(failure(R"({"profiles": {"steam": []}})"), "The key \"profiles.steam\" of \"haylen.json\" needs an object, not [].");
}

TEST_F(AppConfigTest, ReadsTheLocalizationSectionOfHaylenJson) {
    const AppConfig config = AppConfig::fromJson(Json::parse(R"({"localization": {"folder": "./locale", "fallback": "EN", "language": "pt_br"}})"));
    EXPECT_EQ(config.localization.folder, "locale");
    EXPECT_EQ(config.localization.fallback, "en");
    EXPECT_EQ(config.localization.language, "pt-BR");
    EXPECT_EQ(config.toJson().at("localization"), Json::parse(R"({"folder": "locale", "fallback": "en", "language": "pt-BR"})"));
    EXPECT_EQ(AppConfig::fromJson(Json::object()).toJson().at("localization"), Json::object());

    EXPECT_EQ(refusal(R"({"localization": {"language": "Portuguese"}})"), "The \"localization.language\" value \"Portuguese\" in \"haylen.json\" is no language tag. Write a language such as \"en\", \"pt-BR\" or \"pt_BR\".");
    EXPECT_EQ(refusal(R"({"localization": {"fallback": "en"}})"), "The \"localization.fallback\" of \"haylen.json\" needs a \"localization.folder\" that holds its language file.");
    EXPECT_EQ(refusal(R"({"localization": {"default": "en"}})"), "The key \"localization\" of \"haylen.json\" has the unknown key \"default\". It takes \"folder\", \"fallback\" or \"language\".");
}

// Only the tooling knows the environment of the build, so a folder that a player runs on its own stops with what to run, while the text that an app escapes stays a text.
TEST_F(AppConfigTest, RefusesAFileWhoseVariablesTheToolingDidNotRead) {
    EXPECT_EQ(refusalOfPackage(R"({"window": {"title": "Play $ENV{TITLE} now"}})", "{}"), "The file \"haylen.json\" reads \"$ENV{TITLE}\" from the environment of the machine that builds the app, which only the tooling does. Run the app with \"haylen app run\", or build it with \"haylen app build\".");

    io::MemoryPackage package("app", {{"haylen.json", test::TestFiles::bytes(R"({"name": "$$ENV{A} and $$ENV{B}"})")}}, kLocation);
    EXPECT_EQ(AppConfig::fromPackage(package).name, "$ENV{A} and $ENV{B}");
}

} // namespace haylen::core
