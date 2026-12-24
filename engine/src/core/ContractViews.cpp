#include "core/ContractViews.hpp"

#include <format>
#include <stdexcept>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/FloatBuffer.hpp"
#include "varn/dataview/DataView.h"

namespace haylen::core {

// The view of the caller outlives the call, so the floats need no hold of their own.
std::span<float> ContractViews::getFloats(varn_dataview* view, std::string_view what) {
    if (view == nullptr) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("{} needs a view of floats.", what));
    }

    try {
        return FloatBuffer(varn::dataview::DataView::share(view)).getValues();
    } catch (const std::invalid_argument& refusal) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("{} does not read from its view. {}", what, refusal.what()));
    }
}

std::span<std::uint8_t> ContractViews::getBytes(varn_dataview* view, std::string_view what) {
    if (view == nullptr) {
        throw ContractError(HAYLEN_RESULT_INVALID, std::format("{} needs a view of bytes.", what));
    }

    const varn::dataview::DataView shared = varn::dataview::DataView::share(view);
    return {reinterpret_cast<std::uint8_t*>(shared.data()), shared.size()};
}

} // namespace haylen::core
