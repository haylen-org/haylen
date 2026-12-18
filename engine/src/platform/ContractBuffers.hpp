#pragma once

#include <cstddef>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "varn/dataview/DataView.h"

namespace haylen::platform {

// Converts the byte buffers, the data views and the texts of the bridge to their forms in the plugin contract and back. The forms of the contract borrow what they convert, so the source outlives the call that passes them.
class ContractBuffers final {
  public:
    [[nodiscard]] static std::vector<HaylenBytes> toC(std::span<const std::vector<std::byte>> buffers);
    [[nodiscard]] static std::vector<varn_dataview*> toC(std::span<const varn::dataview::DataView> views);
    [[nodiscard]] static std::vector<HaylenString> toC(std::span<const std::string> texts);

    // Copies the buffers that a call passed, which the call owns only until it returns.
    [[nodiscard]] static std::vector<std::vector<std::byte>> copy(std::span<const HaylenBytes> buffers);

    // Takes a reference to every view that a call passed.
    [[nodiscard]] static std::vector<varn::dataview::DataView> share(std::span<varn_dataview* const> views);
};

} // namespace haylen::platform
