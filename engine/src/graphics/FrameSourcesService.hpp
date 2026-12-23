#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "graphics/ContractFrameSource.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/graphics/FrameSourceClient.hpp"
#include "haylen/graphics/FrameSourcesProvider.hpp"

namespace haylen::graphics {

class FrameComposer;

// The provider of `haylen.graphics.FrameSources`, which adds the frame sources of plugins to the frame composer of the engine. A source that leaves, by `remove` or by the end of its owner, leaves the composer at once and is destroyed only once no call of the frame can still be inside it.
class FrameSourcesService final : public FrameSourcesProvider {
  public:
    // Takes the owners of the kernel and the composer once the engine starts the plugin.
    void start(core::LifetimesClient lifetimes, FrameComposer& frames);

    // Removes every source of a plugin, which the stop of the plugin needs.
    void stop() noexcept;

    // Destroys the sources that left, which the plugin does at the start of every frame, outside every call of the composer.
    void releaseRetired() noexcept;

    [[nodiscard]] HaylenHandle add(FrameSourceClient source, HaylenOwner owner) override;
    void remove(HaylenHandle source) override;
    [[nodiscard]] std::uint64_t addEntry(HaylenHandle source, std::uint64_t entry, std::int32_t order) override;
    void addOffscreenEntry(HaylenHandle source, std::uint64_t entry) override;

  private:
    static constexpr std::string_view kService = "haylen.graphics.FrameSources";

    [[nodiscard]] core::ContractRegistry<FrameSourceClient>& require() const;
    [[nodiscard]] ContractFrameSource& find(HaylenHandle source) const;
    void leave(HaylenHandle source);

    [[nodiscard]] static std::size_t sizeOf(std::uint64_t entry);

    std::unique_ptr<core::ContractRegistry<FrameSourceClient>> registry;
    std::unordered_map<HaylenHandle, std::unique_ptr<ContractFrameSource>> sources;
    std::vector<std::unique_ptr<ContractFrameSource>> retired;
    FrameComposer* composer = nullptr;
};

} // namespace haylen::graphics
