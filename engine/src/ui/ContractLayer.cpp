#include "ui/ContractLayer.hpp"

#include "haylen/ui/Context.hpp"
#include "haylen/ui/paint/Painter.hpp"
#include "ui/ContractInput.hpp"
#include "ui/ContractPainter.hpp"

namespace haylen::ui {

bool ContractLayer::hitTest(math::Vec2 point) const {
    return client.hitTest(point);
}

bool ContractLayer::handlePointer(const PointerEvent& event) {
    return client.handlePointer(ContractInput::toPointer(event));
}

bool ContractLayer::handleKey(const KeyEvent& event) {
    return client.handleKey(ContractInput::toKey(event));
}

bool ContractLayer::handleAction(const ActionEvent& event) {
    return client.handleAction(ContractInput::toAction(event));
}

// The plugin paints into the list of the turn of the layer, in units of the UI over the whole display.
void ContractLayer::draw(const DrawContext& drawing) {
    Painter painter(drawing.list);
    ContractPainter target(painter, context, nullptr);
    client.draw(target.getClient());
}

bool ContractLayer::isAnimating() const {
    return client.isAnimating();
}

} // namespace haylen::ui
