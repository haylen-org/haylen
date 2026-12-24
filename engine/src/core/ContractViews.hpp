#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"

namespace haylen::core {

// The memory that a call of the plugin contract hands over as a data view, which outlives the call.
class ContractViews final {
  public:
    // Returns the floats of a view. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a missing view, with a sentence that names what the floats hold, such as `The light of the probes`, and for memory that holds no whole floats.
    [[nodiscard]] static std::span<float> getFloats(varn_dataview* view, std::string_view what);

    // Returns the whole numbers of 32 bits of a view. Throws as `getFloats` does.
    [[nodiscard]] static std::span<std::int32_t> getIntegers(varn_dataview* view, std::string_view what);

    // Returns the bytes of a view. Throws as `getFloats` does for a missing view.
    [[nodiscard]] static std::span<std::uint8_t> getBytes(varn_dataview* view, std::string_view what);
};

} // namespace haylen::core
