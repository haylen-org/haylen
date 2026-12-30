#include "input/FiltersService.hpp"

#include <format>
#include <string_view>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Controls.hpp"
#include "haylen/input/Filters.hpp"
#include "platform/ContractPen.hpp"

namespace haylen::input {

// The filter of a plugin hears each input in the form of the contract and fails the filtering of that input when its call fails.
HaylenHandle FiltersService::add(input::FilterClient filter, HaylenOwner owner) {
    core::Engine& app = *engine;
    // clang-format off
    core::Connection connection = filters.add([filter, &app](const platform::Event& event) {
        return filter.filter(describe(event, app.getService<graphics::Viewport>()));
    }, core::Owners(app.getKernel()).toLifetime(owner));
    // clang-format on

    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const HaylenHandle id = next++;
    added.emplace(id, std::move(connection));
    return id;
}

void FiltersService::remove(HaylenHandle filter) {
    const auto found = added.find(filter);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The input filter {} was removed or its owner ended.", filter));
    }

    found->second.disconnect();
    added.erase(found);
}

// The filters hear only the kinds of input that the contract names, under the same names as the events of the platform, and one finger at a time. The pointer of a display that a plugin provides keeps the points of that display, and every other position turns into the units of the design.
input::FilterClient::Input FiltersService::describe(const platform::Event& event, const graphics::Viewport& viewport) {
    using Type = platform::Event::Type;
    const bool provided = !event.display.empty();
    const bool finger = event.touchCount > 0;
    const math::Vec2 point = finger ? event.touches[0].position : event.position;
    const std::string_view typeName = core::EnumNames<Type>::name(event.type);
    input::FilterClient::Input result{
        .type = core::EnumNames<input::EventType>::fromName(typeName).value(),
        .key = {},
        .repeat = event.repeat,
        .shift = event.modifiers.shift,
        .control = event.modifiers.control,
        .alt = event.modifiers.alt,
        .super = event.modifiers.super,
        .character = static_cast<std::uint32_t>(event.character),
        .button = {},
        .position = provided ? point : viewport.toDesign(point),
        .delta = provided ? event.delta : event.delta / viewport.getPixelsPerUnit(),
        .scroll = event.scroll,
        .precise = event.preciseScroll,
        .rotation = event.rotation,
        .touch = finger ? event.touches[0].id : 0,
        .display = event.display,
        .fromPen = finger ? event.touches[0].fromPen : event.fromPen,
        .pen = platform::ContractPen::write(finger ? event.touches[0].pen : event.pen),
        .next = nullptr,
    };

    if (event.type == Type::KeyDown || event.type == Type::KeyUp) {
        result.key = core::EnumNames<input::Key>::name(event.key);
    }

    if (event.type == Type::MouseDown || event.type == Type::MouseUp) {
        result.button = core::EnumNames<input::MouseButton>::name(event.mouseButton);
    }

    return result;
}

} // namespace haylen::input
