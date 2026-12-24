#include <gtest/gtest.h>

#include <cstdint>
#include <exception>
#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/platform/NativeViewClient.hpp"
#include "haylen/platform/NativeViewContentProvider.hpp"
#include "haylen/platform/NativeViewMakerProvider.hpp"
#include "haylen/platform/NativeViewsClient.hpp"
#include "runtime/NativeViewMakersService.hpp"
#include "runtime/PluginViews.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::platform {

class PluginViewsTest : public ::testing::Test {
  protected:
    // The content of a view, which reports itself ready once it is made, gives the child window that the test names and records what reaches it.
    class StreamContent final : public NativeViewContentProvider {
      public:
        StreamContent(PluginViewsTest& owner, HaylenCallback events) : test(owner), callback(events) {
            const HaylenPlatformNativeViewsEvent ready = NativeViewsClient::Event::toC({.kind = NativeViewsClient::EventKind::Ready, .name = "view-1"});
            callback.invoke(ready.header);
        }

        [[nodiscard]] std::uint64_t getWindow() noexcept override {
            return test.contentWindow;
        }

        void setParams(std::string_view params) noexcept override {
            test.lastParams = params;
        }

        void setVisible(bool visible) noexcept override {
            test.shown = visible;
        }

        void pointer(const NativeViewClient::Pointer& pointer) override {
            test.pointers.push_back(pointer.position.x);
        }

        void release() noexcept override {
            test.released = true;
            delete this;
        }

      private:
        PluginViewsTest& test;
        core::ContractCallback callback;
    };

    // The maker of the view `island` of the plugin `maps`.
    class StreamMaker final : public NativeViewMakerProvider {
      public:
        explicit StreamMaker(PluginViewsTest& owner) : test(owner) {}

        [[nodiscard]] NativeViewContentClient make(const NativeViewMakerClient::Request& request, HaylenCallback events) override {
            test.madeParent = request.parent;
            return (new StreamContent(test, events))->getClient();
        }

      private:
        PluginViewsTest& test;
    };

    // The child windows of a window system that takes none, whose views stack above the GUIs.
    [[nodiscard]] static PluginViews::Children getMissingChildren() {
        PluginViews::Children children;
        children.getMissing = [] { return std::string_view("No child windows here."); };
        children.canOverlay = [] { return true; };
        return children;
    }

    // Creates a view of the plugin `maps` and returns the message of its failure, or an empty text when it was made.
    [[nodiscard]] std::string fail(PluginViews& views, std::string_view view, NativeViewsClient::Mode mode) {
        try {
            HaylenCallback events = core::ContractCallback::make<NativeViewsClient::Event>([](const NativeViewsClient::Event&) {});
            views.create(events, {.id = 1, .plugin = "maps", .view = view, .params = "{}", .mode = mode}).release();
        } catch (const core::ContractError& error) {
            return error.what();
        }

        return {};
    }

    core::LifetimesService lifetimes{[](const std::exception_ptr& failure) { std::rethrow_exception(failure); }};
    std::shared_ptr<NativeViewMakersService> makers = std::make_shared<NativeViewMakersService>(lifetimes.getClient());
    StreamMaker maker{*this};
    std::vector<NativeViewsClient::EventKind> heard;
    std::vector<float> pointers;
    std::string lastParams;
    std::uint64_t madeParent = 99;
    std::uint64_t contentWindow = 0;
    bool shown = false;
    bool released = false;
};

// A view of the stream mode reaches the content that its maker made, whose events reach the node, until the node lets the view go.
TEST_F(PluginViewsTest, MakesStreamViewsWithTheMakerOfTheirPlugin) {
    makers->add("maps", "island", maker.getClient(), lifetimes.create({}));
    PluginViews views(makers, getMissingChildren());
    EXPECT_EQ(views.getStacking(), NativeViewsClient::Stacking::Above);

    // clang-format off
    HaylenCallback listener = core::ContractCallback::make<NativeViewsClient::Event>([this](const NativeViewsClient::Event& event) {
        heard.push_back(event.kind);
    });
    // clang-format on
    NativeViewClient view = views.create(listener, {.id = 1, .plugin = "maps", .view = "island", .params = "{}", .mode = NativeViewsClient::Mode::Stream});
    ASSERT_EQ(heard.size(), 1U);
    EXPECT_EQ(heard[0], NativeViewsClient::EventKind::Ready);
    EXPECT_EQ(madeParent, 0U);

    view.update({.rect = {0.0F, 0.0F, 100.0F, 50.0F}, .linear = {1.0F, 0.0F, 0.0F, 1.0F}, .opacity = 1.0F, .visible = true});
    view.setParams(R"({"zoom":3})");
    view.pointer({.kind = NativeViewClient::PointerKind::Down, .position = {12.0F, 4.0F}});
    EXPECT_TRUE(shown);
    EXPECT_EQ(lastParams, R"({"zoom":3})");
    ASSERT_EQ(pointers.size(), 1U);
    EXPECT_FLOAT_EQ(pointers[0], 12.0F);

    view.release();
    EXPECT_TRUE(released);
}

// A view that the platform cannot show fails with the reason, and a view that no maker makes names its plugin.
TEST_F(PluginViewsTest, RefusesTheViewsThatThePlatformCannotShow) {
    makers->add("maps", "island", maker.getClient(), lifetimes.create({}));
    PluginViews views(makers, getMissingChildren());
    EXPECT_EQ(fail(views, "island", NativeViewsClient::Mode::Layered), "No child windows here.");
    EXPECT_NE(fail(views, "island", NativeViewsClient::Mode::Texture).find("stream mode"), std::string::npos);
    EXPECT_NE(fail(views, "route", NativeViewsClient::Mode::Stream).find("\"route\""), std::string::npos);
    EXPECT_FALSE(released);
}

// A view holds one maker, and a maker leaves with the owner that added it.
TEST_F(PluginViewsTest, KeepsOneMakerForEachViewUntilItsOwnerEnds) {
    const HaylenOwner owner = lifetimes.create({});
    makers->add("maps", "island", maker.getClient(), owner);
    EXPECT_THROW(makers->add("maps", "island", maker.getClient(), lifetimes.create({})), core::ContractError);
    EXPECT_THROW(makers->add("", "island", maker.getClient(), lifetimes.create({})), core::ContractError);

    lifetimes.end(owner);
    EXPECT_FALSE(makers->find("maps", "island").has_value());
}

// The views stack with overlays only while the graphics API of the window draws into overlays over the child windows, and lie over the GUIs otherwise.
TEST_F(PluginViewsTest, StacksWithOverlaysOnlyWhereTheGraphicsApiDrawsIntoThem) {
    bool overlays = true;
    PluginViews::Children children;
    children.getMissing = [] { return std::string_view(); };
    children.canOverlay = [&overlays] { return overlays; };
    PluginViews views(makers, children);
    EXPECT_EQ(views.getStacking(), NativeViewsClient::Stacking::Overlays);

    overlays = false;
    EXPECT_EQ(views.getStacking(), NativeViewsClient::Stacking::Above);
    EXPECT_THROW(static_cast<void>(views.openOverlay(0)), core::ContractError);
}

// A view of the layered mode lies in the window of the output that shows its GUI, fails where the output shows no window, and fails with its content released once the window of its output closes. The process of the engine lets the views follow the frames of its player.
TEST_F(PluginViewsTest, ShowsLayeredViewsInTheWindowOfTheirOutput) {
    const test::EngineFixture engine;
    makers->add("maps", "island", maker.getClient(), lifetimes.create({}));
    std::vector<std::uint32_t> placedOutputs;
    std::vector<std::uint64_t> forgotten;
    PluginViews::Children children;
    children.getMissing = [] { return std::string_view(); };
    children.getParent = [](std::uint32_t output) { return output == 2 ? std::uint64_t{20} : std::uint64_t{0}; };
    children.place = [&placedOutputs](std::uint64_t, std::uint32_t output, const NativeViewClient::Frame&, NativeViewsClient::Interaction) { placedOutputs.push_back(output); };
    children.forget = [&forgotten](std::uint64_t, std::uint64_t window) { forgotten.push_back(window); };
    children.canOverlay = [] { return false; };
    PluginViews views(makers, children);

    try {
        HaylenCallback ignored = core::ContractCallback::make<NativeViewsClient::Event>([](const NativeViewsClient::Event&) {});
        views.create(ignored, {.id = 1, .plugin = "maps", .view = "island", .params = "{}", .mode = NativeViewsClient::Mode::Layered, .output = 3}).release();
        ADD_FAILURE() << "A view on an output without a window was made.";
    } catch (const core::ContractError& error) {
        EXPECT_NE(std::string(error.what()).find("shows no window"), std::string::npos);
    }

    EXPECT_FALSE(released);

    // A content without a child window fails with the view, its plugin and the function that gives the window.
    contentWindow = 0;
    try {
        HaylenCallback ignored = core::ContractCallback::make<NativeViewsClient::Event>([](const NativeViewsClient::Event&) {});
        views.create(ignored, {.id = 4, .plugin = "maps", .view = "island", .params = "{}", .mode = NativeViewsClient::Mode::Layered, .output = 2}).release();
        ADD_FAILURE() << "A layered view without a window was made.";
    } catch (const core::ContractError& error) {
        EXPECT_STREQ(error.what(), "The native view \"island\" of the plugin \"maps\" has no child window, which the layered mode shows. Return the window in \"getWindow\" of its content, or give the node the mode \"stream\".");
    }

    EXPECT_TRUE(released);
    released = false;
    contentWindow = 7;

    // clang-format off
    HaylenCallback listener = core::ContractCallback::make<NativeViewsClient::Event>([this](const NativeViewsClient::Event& event) {
        heard.push_back(event.kind);
    });
    // clang-format on
    NativeViewClient view = views.create(listener, {.id = 2, .plugin = "maps", .view = "island", .params = "{}", .mode = NativeViewsClient::Mode::Layered, .output = 2});
    EXPECT_EQ(madeParent, 20U);
    view.update({.rect = {0.0F, 0.0F, 100.0F, 50.0F}, .linear = {1.0F, 0.0F, 0.0F, 1.0F}, .opacity = 1.0F, .visible = true});
    EXPECT_EQ(placedOutputs, std::vector<std::uint32_t>{2});

    views.closeOutput(1);
    EXPECT_FALSE(released);

    views.closeOutput(2);
    EXPECT_TRUE(released);
    EXPECT_EQ(forgotten, std::vector<std::uint64_t>{7});
    ASSERT_FALSE(heard.empty());
    EXPECT_EQ(heard.back(), NativeViewsClient::EventKind::Failed);

    view.setParams(R"({"zoom":3})");
    view.release();
    EXPECT_EQ(forgotten.size(), 1U);
}

} // namespace haylen::platform
