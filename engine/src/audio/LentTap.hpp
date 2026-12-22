#pragma once

#include <cstdint>
#include <memory>

#include "haylen/audio/Tap.hpp"
#include "haylen/audio/TapClient.hpp"
#include "haylen/audio/TapProvider.hpp"

namespace haylen::audio {

// A tap of the master bus lent through `haylen.audio.Tap`, which the mixer feeds until the receiver releases it.
class LentTap final : public TapProvider {
  public:
    // Lends the tap and returns the client of the lent object, which the receiver releases once.
    [[nodiscard]] static TapClient lend(std::shared_ptr<Tap> tap);

    [[nodiscard]] std::uint64_t read(varn_dataview* target) noexcept override;
    [[nodiscard]] std::uint64_t getDroppedFrames() noexcept override;
    [[nodiscard]] TapClient::Format getFormat() noexcept override;
    [[nodiscard]] std::uint64_t getAvailableFrames() noexcept override;
    [[nodiscard]] bool isOpen() noexcept override;
    void release() noexcept override;

  private:
    explicit LentTap(std::shared_ptr<Tap> lent) noexcept;

    std::shared_ptr<Tap> tap;
};

} // namespace haylen::audio
