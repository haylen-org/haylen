#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <span>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/OwnedEntries.hpp"
#include "haylen/input/Recording.hpp"
#include "haylen/input/RecordingsClient.hpp"
#include "haylen/input/RecordingsProvider.hpp"

namespace haylen::core {
class Engine;
}

namespace haylen::input {

// The provider of `haylen.input.Recordings`, which keeps the recordings that plugins make or load by their handles, until they are released or their owners end.
class RecordingsService final : public RecordingsProvider {
  public:
    // Takes the engine, whose kernel turns the owners of the contract into lifetimes and whose app the recordings belong to, once it starts the plugin.
    void start(core::Engine& owner) noexcept {
        engine = &owner;
    }

    // Lets go of every recording once the plugin stops.
    void stop() {
        entries.clear();
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const RecordingsClient::Options& options) override;
    [[nodiscard]] HaylenHandle decode(std::span<const std::byte> bytes, HaylenOwner owner) override;
    void release(HaylenHandle recording) override;
    [[nodiscard]] RecordingsClient::Description describe(HaylenHandle recording) override;
    void getButtons(HaylenHandle recording, HaylenSink buttons) override;
    void write(HaylenHandle recording, std::uint32_t player, std::uint32_t buttons) override;
    void advance(HaylenHandle recording, const RecordingsClient::Step& step) override;
    [[nodiscard]] std::span<const std::byte> encode(HaylenHandle recording) override;

    // Returns the recording of the handle. Throws `core::ContractError` with `HAYLEN_RESULT_STALE` for one that was released.
    [[nodiscard]] const std::shared_ptr<Recording>& require(HaylenHandle recording) const;

    // Turns a player of the contract, which counts from 1, into its index. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a player that the recording does not have.
    [[nodiscard]] static std::size_t toPlayer(const Recording& recording, std::uint32_t player);

  private:
    core::Engine* engine = nullptr;

    // The bytes that `encode` returned last, which the caller borrows until its next call.
    std::vector<std::byte> encoded;
    core::OwnedEntries<std::shared_ptr<Recording>> entries{[](const std::shared_ptr<Recording>&) {}};
};

} // namespace haylen::input
