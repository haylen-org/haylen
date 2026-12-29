#include "runtime/PluginViews.hpp"

#include <format>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Log.hpp"
#include "runtime/Process.hpp"

namespace haylen::platform {

PluginViews::PluginViews(std::shared_ptr<NativeViewMakersService> registry, Children value) : makers(std::move(registry)), children(std::move(value)) {}

NativeViewsClient::Stacking PluginViews::getStacking() noexcept {
    return children.getMissing().empty() && children.canOverlay() ? NativeViewsClient::Stacking::Overlays : NativeViewsClient::Stacking::Above;
}

NativeOverlayClient PluginViews::openOverlay(std::uint32_t output) {
    if (getStacking() != NativeViewsClient::Stacking::Overlays) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The native views of this window lie over the GUIs, since its graphics API draws into no overlay over them.");
    }

    return children.openOverlay(output);
}

NativeViewClient PluginViews::create(HaylenCallback events, const NativeViewsClient::Options& options) {
    // The provider owns the callback once the call arrives, so every failure below releases it.
    core::ContractCallback held(events);
    if (options.mode == NativeViewsClient::Mode::Texture) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The desktops draw the native views of plugins only into the window, so a view of the texture mode shows nothing. Use the stream mode, whose frames the plugin draws.");
    }

    const bool layered = options.mode == NativeViewsClient::Mode::Layered;
    if (const std::string_view missing = layered ? children.getMissing() : std::string_view(); !missing.empty()) {
        throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, std::string(missing));
    }

    const std::optional<NativeViewMakerClient> maker = makers->find(options.plugin, options.view);
    if (!maker) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The plugin \"{}\" makes no native view \"{}\" on this platform.", options.plugin, options.view));
    }

    // The child windows of the views take their places once a frame of the engine ended.
    if (layered && !listening) {
        Process::getCurrent().getEmbedding().listen(core::ContractCallback::make<core::EmbeddingClient::Report>(&PluginViews::hearPlayer), {.owner = Process::getCurrent().getKernel().getOwner()});
        listening = true;
    }

    auto view = std::make_unique<PluginView>(*this, options, std::move(held));
    view->start(*maker, options);
    if (layered) {
        layeredViews.emplace(options.id, view.get());
    }

    return view.release()->getClient();
}

// The views leave the map as their nodes release them, which the failure of a view may do at once, so the views of the output are gathered by their numbers first.
void PluginViews::closeOutput(std::uint32_t output) {
    std::vector<std::uint64_t> closing;
    for (const auto& [id, view] : layeredViews) {
        if (view->getOutput() == output) {
            closing.push_back(id);
        }
    }

    for (const std::uint64_t id : closing) {
        if (const auto found = layeredViews.find(id); found != layeredViews.end()) {
            found->second->close();
        }
    }
}

void PluginViews::hearPlayer(const core::EmbeddingClient::Report& report) {
    if (report.kind != core::EmbeddingClient::ReportKind::FrameFinished) {
        return;
    }

    PluginViews& views = Process::getCurrent().getCapabilities().get<PluginViews>();
    views.children.commit();
}

PluginViews::PluginView::PluginView(PluginViews& owner, const NativeViewsClient::Options& options, core::ContractCallback events) : views(owner), id(options.id), output(options.output), mode(options.mode), interaction(options.interaction), listener(std::move(events)) {}

PluginViews::PluginView::~PluginView() {
    views.layeredViews.erase(id);
    if (window != 0) {
        views.children.forget(id, window);
    }

    if (content) {
        content->release();
    }
}

// The events of the plugin reach the node through the callback of the view, which outlives the content that holds the callback of the plugin.
void PluginViews::PluginView::start(NativeViewMakerClient maker, const NativeViewsClient::Options& options) {
    const bool layered = mode == NativeViewsClient::Mode::Layered;
    const std::uint64_t parent = layered ? views.children.getParent(output) : 0;
    if (layered && parent == 0) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The output of the GUI of the native view \"{}\" of the plugin \"{}\" shows no window.", options.view, options.plugin));
    }

    const NativeViewMakerClient::Request made{.id = options.id, .params = options.params, .mode = mode, .interaction = interaction, .focusable = options.focusable, .parent = parent};
    // clang-format off
    HaylenCallback events = core::ContractCallback::make<NativeViewsClient::Event>([this](const NativeViewsClient::Event& event) {
        report(event);
    });
    // clang-format on
    content = maker.make(made, events);
    if (!layered) {
        return;
    }

    window = content->getWindow();
    if (window == 0) {
        throw core::ContractError(HAYLEN_RESULT_FAILED, std::format("The native view \"{}\" of the plugin \"{}\" has no child window, which the layered mode shows. Return the window in \"getWindow\" of its content, or give the node the mode \"stream\".", options.view, options.plugin));
    }

    if (views.children.adopt) {
        views.children.adopt(id, window, content->getAccessible());
    }
    report({.kind = NativeViewsClient::EventKind::Ready});
}

// A child window takes its place when the frame of the engine ends, together with the other children, while a picture of the `stream` mode needs no place.
void PluginViews::PluginView::update(const NativeViewClient::Frame& frame) {
    if (window != 0) {
        views.children.place(window, output, frame, interaction);
    }

    if (content && frame.visible != shown) {
        shown = frame.visible;
        content->setVisible(shown);
    }
}

// A view whose output closed holds no content until its node releases it.
void PluginViews::PluginView::setParams(std::string_view params) {
    if (content) {
        content->setParams(params);
    }
}

void PluginViews::PluginView::pointer(const NativeViewClient::Pointer& pointer) {
    if (content) {
        content->pointer(pointer);
    }
}

void PluginViews::PluginView::key(const NativeViewClient::Key& key) {
    if (content) {
        content->key(key);
    }
}

void PluginViews::PluginView::text(std::string_view text) noexcept {
    if (content) {
        content->text(text);
    }
}

void PluginViews::PluginView::focus(NativeViewClient::FocusEntry entry) noexcept {
    if (content) {
        content->focus(entry);
    }
}

void PluginViews::PluginView::blur() noexcept {
    if (window != 0) {
        views.children.blur(output);
    }
}

void PluginViews::PluginView::close() {
    if (window != 0) {
        views.children.forget(id, window);
        window = 0;
    }

    if (content) {
        content->release();
        content.reset();
    }

    report({.kind = NativeViewsClient::EventKind::Failed, .message = "The output that showed the native view closed, so the view went with its window."});
}

void PluginViews::PluginView::release() noexcept {
    delete this;
}

void PluginViews::PluginView::report(const NativeViewsClient::Event& event) const {
    const HaylenPlatformNativeViewsEvent arguments = NativeViewsClient::Event::toC(event);
    listener.invoke(arguments.header);
}

} // namespace haylen::platform
