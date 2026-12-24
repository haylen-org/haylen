#include "haylen/scenes/LoadingViewObject.hpp"

#include <stdexcept>
#include <string>
#include <utility>

#include "haylen/core/LoadingView.hpp"

namespace haylen::scenes {

LoadingViewObject::LoadingViewObject(core::Engine& engineOfView, std::shared_ptr<core::LoadingView> lent) noexcept : engine(engineOfView), view(std::move(lent)) {}

// The receiver owns the lent object from here on and ends it with `release`.
LoadingViewClient LoadingViewObject::lend(core::Engine& engine, std::shared_ptr<core::LoadingView> view) {
    if (!view) {
        throw std::invalid_argument("A loading view to lend needs a view.");
    }

    auto* lent = new LoadingViewObject(engine, std::move(view));
    return lent->getClient();
}

LoadingViewObject* LoadingViewObject::find(const LoadingViewClient& view) noexcept {
    return dynamic_cast<LoadingViewObject*>(LoadingViewProvider::findProvider(view.getObject()));
}

void LoadingViewObject::enter() {
    view->enter(engine);
}

void LoadingViewObject::exit() {
    view->exit(engine);
}

void LoadingViewObject::update(float delta, const LoadingViewClient::Progress& progress) {
    view->update(engine, delta, {.value = progress.value, .message = std::string(progress.message)});
}

void LoadingViewObject::render(const LoadingViewClient::Progress& progress) {
    view->render(engine, {.value = progress.value, .message = std::string(progress.message)});
}

void LoadingViewObject::ui(const LoadingViewClient::Progress& progress) {
    view->ui(engine, {.value = progress.value, .message = std::string(progress.message)});
}

void LoadingViewObject::release() noexcept {
    delete this;
}

} // namespace haylen::scenes
