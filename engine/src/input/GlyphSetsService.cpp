#include "input/GlyphSetsService.hpp"

#include <format>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/input/GlyphSets.hpp"
#include "haylen/input/Input.hpp"

namespace haylen::input {

// The set of a plugin answers each request in the form of the contract, and the path it answers is copied before its next call.
HaylenHandle GlyphSetsService::add(input::GlyphSetClient set, HaylenOwner owner) {
    // clang-format off
    core::Connection connection = input.getGlyphSets().add([set](const input::GlyphSets::Request& request) {
        return std::string(set.find({.binding = request.binding, .gamepad = request.gamepad, .labels = request.labels, .gamepadName = request.gamepadName}));
    }, engine->getKernel().getLifetimes().toLifetime(owner));
    // clang-format on

    std::erase_if(added, [](const auto& entry) { return !entry.second.isConnected(); });
    const HaylenHandle id = next++;
    added.emplace(id, std::move(connection));
    return id;
}

void GlyphSetsService::remove(HaylenHandle set) {
    const auto found = added.find(set);
    if (found == added.end() || !found->second.isConnected()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The glyph set {} was removed or its owner ended.", set));
    }

    found->second.disconnect();
    added.erase(found);
}

std::string_view GlyphSetsService::findGlyph(std::string_view binding, std::uint32_t gamepad) {
    core::ContractError::asInvalidResult([&] { glyph = input.findGlyph(binding, gamepad); });
    return glyph;
}

} // namespace haylen::input
