#include "haylen/scenes/LoadingViewObject.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/core/LoadingView.hpp"

namespace haylen::scenes {

LoadingViewObject::LoadingViewObject(std::shared_ptr<core::LoadingView> lent) noexcept : view(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
LoadingViewClient LoadingViewObject::lend(std::shared_ptr<core::LoadingView> view) {
    if (!view) {
        throw std::invalid_argument("A loading view to lend needs a view.");
    }

    auto* lent = new LoadingViewObject(std::move(view));
    return lent->getClient();
}

LoadingViewObject* LoadingViewObject::find(const LoadingViewClient& view) noexcept {
    return dynamic_cast<LoadingViewObject*>(LoadingViewProvider::findProvider(view.getObject()));
}

void LoadingViewObject::release() noexcept {
    delete this;
}

} // namespace haylen::scenes
