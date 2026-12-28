// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `6c38510b685e5a809b36604fc8bd3f7b063e45db2f72cf8a69a98ba710a6ace5`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenCore.h"
#include "haylen/core/ContractGuard.hpp"

namespace haylen::core {

// The client of the service `haylen.core.Frames`, which calls the table of its provider. The frames of the engine: the requests of frames of an app that redraws on change, the completeness of the frame that draws, and the markers of the frame, which any thread reads, such as the profiler of a GPU that names its captures by frame.
class FramesClient final {
  public:
    // Where the engine is in its frames.
    struct Marker {
        static constexpr std::uint64_t kType = HAYLEN_CORE_FRAMES_MARKER_TYPE;
        static constexpr std::string_view kTypeName = "haylen.core.Frames.Marker";

        std::uint64_t frame{};
        HaylenName stage{};
        std::uint64_t drawn{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenCoreFramesMarker toC(const Marker& value) noexcept {
            HaylenCoreFramesMarker result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.frame = value.frame;
            result.stage = value.stage;
            result.drawn = value.drawn;
            return result;
        }
        [[nodiscard]] static Marker fromC(const HaylenCoreFramesMarker& value) noexcept {
            Marker result;
            result.frame = value.frame;
            result.stage = value.stage;
            result.drawn = value.drawn;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.core.Frames";

    FramesClient() = default;
    explicit FramesClient(HaylenObject object) noexcept : table(static_cast<const HaylenCoreFramesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void requestFrame(HaylenOwner target) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->requestFrame(self, target, failure.getError());
        failure.check(code, kName, "requestFrame");
    }

    void requestFrameAfter(HaylenOwner target, double seconds) const {
        core::ContractGuard::Collector failure;
        const HaylenResult code = table->requestFrameAfter(self, target, seconds, failure.getError());
        failure.check(code, kName, "requestFrameAfter");
    }

    void markIncomplete() const noexcept {
        table->markIncomplete(self);
    }

    [[nodiscard]] FramesClient::Marker getMarker() const noexcept {
        HaylenCoreFramesMarker result{};
        table->getMarker(self, &result);
        return FramesClient::Marker::fromC(result);
    }

  private:
    const HaylenCoreFramesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::core
