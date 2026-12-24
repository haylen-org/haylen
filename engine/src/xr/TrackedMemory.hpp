#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "haylen/xr/SessionClient.hpp"

namespace haylen::xr {

// The memory of a plugin that a call of `haylen.xr.Sessions` fills with what a session tracks, value after value of 4 bytes, such as the joints of the hands.
class TrackedMemory final {
  public:
    // The floats of a joint: 1 for a tracked one or 0, its position, its turn and its last value, such as its radius.
    static constexpr std::size_t kJointFloats = 9;

    // Takes room for a count of values in the view, which outlives the call. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for a view with less room, with a sentence that names what they hold.
    TrackedMemory(varn_dataview* target, std::size_t count, std::string_view what);

    void write(float value) noexcept;
    void write(std::uint32_t value) noexcept;
    void write(math::Vec2 value) noexcept;
    void write(math::Vec3 value) noexcept;
    void write(const SessionClient::Location& joint, float last) noexcept;

  private:
    std::span<std::byte> room;
};

} // namespace haylen::xr
