#include "scenes/ContractLoadingView.hpp"

namespace haylen::scenes {

void ContractLoadingView::enter(core::Engine&) {
    client.enter();
}

void ContractLoadingView::exit(core::Engine&) {
    client.exit();
}

void ContractLoadingView::update(core::Engine&, float deltaSeconds, const core::SceneLoad::Progress& progress) {
    client.update(deltaSeconds, toContract(progress));
}

void ContractLoadingView::render(core::Engine&, const core::SceneLoad::Progress& progress) {
    client.render(toContract(progress));
}

void ContractLoadingView::ui(core::Engine&, const core::SceneLoad::Progress& progress) {
    client.ui(toContract(progress));
}

} // namespace haylen::scenes
