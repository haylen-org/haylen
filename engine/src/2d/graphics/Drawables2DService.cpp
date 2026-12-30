#include "2d/graphics/Drawables2DService.hpp"

#include <utility>

#include "2d/graphics/ContractOrder2D.hpp"
#include "2d/graphics/DrawLists2DService.hpp"

namespace haylen::graphics2d {

Drawables2DClient::Drawing Drawables2DService::getDefaultDrawing() noexcept {
    return {.order = ContractOrder2D::getDefault()};
}

void Drawables2DService::setDrawing(HaylenInstance component, const Drawables2DClient::Drawing& drawing) {
    ComponentDrawings2D::Drawing shown{.content = drawing.content, .drawn = drawing.drawn, .order = ContractOrder2D::toOrder(drawing.order)};
    if (drawing.list != 0) {
        shown.list = lists.share(drawing.list);
    }

    drawings->set(component.pointer, std::move(shown));
}

} // namespace haylen::graphics2d
