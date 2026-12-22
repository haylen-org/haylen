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

namespace haylen::platform {

class PluginViewsTest : public ::testing::Test {
  protected:
    // The content of a view of the stream mode, which reports its stream once it is made and records what reaches it.
    class StreamContent final : public NativeViewContentProvider {
      public:
        StreamContent(PluginViewsTest& owner, HaylenCallback events) : test(owner), callback(events) {
            const HaylenPlatformNativeViewsEvent ready = NativeViewsClient::Event::toC({.kind = NativeViewsClient::EventKind::Ready, .name = "view-1"});
            callback.invoke(ready.header);
        }

        [[nodiscard]] std::uint64_t getWindow() noexcept override {
            return 0;
        }

        [[nodiscard]] std::string_view getAccessible() noexcept override {
            return {};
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

        void key(const NativeViewClient::Key&) override {}

        void text(std::string_view) noexcept override {}

        void focus(NativeViewClient::FocusEntry) noexcept override {}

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
    bool shown = false;
    bool released = false;
};

// A view of the stream mode reaches the content that its maker made, whose events reach the node, until the node lets the view go.
TEST_F(PluginViewsTest, MakesStreamViewsWithTheMakerOfTheirPlugin) {
    static_cast<void>(makers->add("maps", "island", maker.getClient(), 0));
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
    static_cast<void>(makers->add("maps", "island", maker.getClient(), 0));
    PluginViews views(makers, getMissingChildren());
    EXPECT_EQ(fail(views, "island", NativeViewsClient::Mode::Layered), "No child windows here.");
    EXPECT_NE(fail(views, "island", NativeViewsClient::Mode::Texture).find("stream mode"), std::string::npos);
    EXPECT_NE(fail(views, "route", NativeViewsClient::Mode::Stream).find("\"route\""), std::string::npos);
    EXPECT_FALSE(released);
}

// A view holds one maker, and a maker leaves with the owner that added it.
TEST_F(PluginViewsTest, KeepsOneMakerForEachViewUntilItsOwnerEnds) {
    const HaylenOwner owner = lifetimes.create({});
    static_cast<void>(makers->add("maps", "island", maker.getClient(), owner));
    EXPECT_THROW(static_cast<void>(makers->add("maps", "island", maker.getClient(), 0)), core::ContractError);
    EXPECT_THROW(static_cast<void>(makers->add("", "island", maker.getClient(), 0)), core::ContractError);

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
    EXPECT_THROW(static_cast<void>(views.openOverlay()), core::ContractError);
}

} // namespace haylen::platform
