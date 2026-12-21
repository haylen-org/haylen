#include "haylen/platform/TextInput.hpp"

#include "haylen/core/ContractError.hpp"

namespace haylen::platform {

void TextInput::showEditMenu(std::uint64_t, const math::Rect2D&, std::span<const EditCommand>) {
    throw core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The system of this platform has no edit menu of its own, so the UI shows its own.");
}

} // namespace haylen::platform
