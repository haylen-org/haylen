#pragma once

#include <cstdint>
#include <span>
#include <string>
#include <string_view>

#include "haylen/platform/DataViewsProvider.hpp"

namespace haylen::platform {

// Provides `haylen.platform.DataViews` over the data views of Varn, which the app, the bridge and native code share.
class DataViewsService final : public DataViewsProvider {
  public:
    [[nodiscard]] varn_dataview* allocate(std::uint64_t size) override;
    void retain(varn_dataview* view) override;
    void release(varn_dataview* view) override;
    [[nodiscard]] std::span<const std::byte> read(varn_dataview* view) override;
    void write(varn_dataview* view, std::uint64_t offset, std::span<const std::byte> bytes) override;
    [[nodiscard]] std::string_view getToken(varn_dataview* view) override;

  private:
    static void require(const varn_dataview* view);

    // The token of the last call of `getToken`, which runs on the frame thread.
    std::string token;
};

} // namespace haylen::platform
