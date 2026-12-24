#include "scenes/ViewsService.hpp"

#include <format>

#include "haylen/core/AppConfig.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/SceneView.hpp"
#include "haylen/graphics/FrameComposer.hpp"

namespace haylen::scenes {

std::uint32_t ViewsService::getCount() noexcept {
    return static_cast<std::uint32_t>(manager.getViews().size());
}

// A view of a scene that leaves through a transition renders into an image of its own, which the view of the effect draws and every frame of the transition draws again.
ViewsClient::View ViewsService::beginView(std::uint32_t index) {
    const core::SceneView& view = find(index);
    if (view.target.isValid()) {
        engine->getFrameComposer().beginCapture(view.target, engine->getConfig().clearColor, true);
    }

    manager.openView(index);
    return {.index = index, .current = view.current, .effect = view.effect, .next = nullptr};
}

void ViewsService::endView(std::uint32_t index) {
    manager.closeView();
    if (find(index).target.isValid()) {
        engine->getFrameComposer().endCapture();
    }
}

const core::SceneView& ViewsService::find(std::uint32_t index) const {
    const std::vector<core::SceneView>& views = manager.getViews();
    if (index >= views.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The frame has {} views, so it has no view {}.", views.size(), index));
    }

    return views[index];
}

} // namespace haylen::scenes
