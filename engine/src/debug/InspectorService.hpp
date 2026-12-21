#pragma once

#include <string>
#include <string_view>

#include "haylen/debug/Inspector.hpp"
#include "haylen/debug/InspectorProvider.hpp"

namespace haylen::debug {

class DebugPlugin;

// The provider of `haylen.debug.Inspector`, which lists and edits the values that the inspector of the debug plugin reaches and shows its window, for a plugin of any language.
class InspectorService final : public InspectorProvider {
  public:
    explicit InspectorService(DebugPlugin& target) noexcept : plugin(target) {}

    void setVisible(bool visible) override;
    [[nodiscard]] bool isVisible() noexcept override;
    [[nodiscard]] std::string_view list(std::string_view path) override;
    void set(std::string_view path, std::string_view value) override;

  private:
    // Throws `core::ContractError` with `HAYLEN_RESULT_UNSUPPORTED` while the inspector is off.
    void requireEnabled() const;

    DebugPlugin& plugin;
    Inspector::Listing listing;

    // The JSON text of the last listing, which the answer points into until the next call.
    std::string listed;
};

} // namespace haylen::debug
