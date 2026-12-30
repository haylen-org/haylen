// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `4eb625c47772fdfced56a23b850649a548729be3152463cff3eaf619748b2a4d`.
#pragma once

#include <array>
#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

// The client of the interface `haylen.graphics.FrameSource`, which calls the table of its provider. A renderer of a plugin that draws into the frames that the composer composes, as the 2D and the 3D renderers of the engine do. It adds entries while the app draws, such as the views of a renderer of its own, which the composer orders with the canvases of 2D and the views of 3D by their order, and it renders them when the composer asks, on the frame thread. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
class FrameSourceClient final {
  public:
    // What a pass of the frame draws into.
    enum class PassKind : std::uint32_t {
        Image,
        Swapchain,
    };

    // The frame that begins.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_FRAME_SOURCE_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.FrameSource.Frame";

        haylen::math::Vec2 framebuffer{};
        haylen::math::Rect2D area{};
        haylen::math::Color clearColor{0.0F, 0.0F, 0.0F, 0.0F};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsFrameSourceFrame toC(const Frame& value) noexcept {
            HaylenGraphicsFrameSourceFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.framebuffer = haylen::core::ContractValues::toC(value.framebuffer);
            result.area = haylen::core::ContractValues::toC(value.area);
            result.clearColor = haylen::core::ContractValues::toC(value.clearColor);
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenGraphicsFrameSourceFrame& value) noexcept {
            Frame result;
            result.framebuffer = haylen::core::ContractValues::fromC(value.framebuffer);
            result.area = haylen::core::ContractValues::fromC(value.area);
            result.clearColor = haylen::core::ContractValues::fromC(value.clearColor);
            result.next = value.header.next;
            return result;
        }
    };

    // The pass that the composer opened on a destination of the frame, which an entry draws into.
    struct Pass {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_FRAME_SOURCE_PASS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.FrameSource.Pass";

        FrameSourceClient::PassKind kind{};
        std::uint64_t destination{};
        bool transparent{};
        std::uint32_t samples{};
        haylen::math::Rect2D bounds{};
        bool colorOnly{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsFrameSourcePass toC(const Pass& value) noexcept {
            HaylenGraphicsFrameSourcePass result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.destination = value.destination;
            result.transparent = value.transparent;
            result.samples = value.samples;
            result.bounds = haylen::core::ContractValues::toC(value.bounds);
            result.colorOnly = value.colorOnly;
            return result;
        }
        [[nodiscard]] static Pass fromC(const HaylenGraphicsFrameSourcePass& value) noexcept {
            Pass result;
            result.kind = static_cast<FrameSourceClient::PassKind>(value.kind);
            result.destination = value.destination;
            result.transparent = value.transparent;
            result.samples = value.samples;
            result.bounds = haylen::core::ContractValues::fromC(value.bounds);
            result.colorOnly = value.colorOnly;
            result.next = value.header.next;
            return result;
        }
    };

    // What a source did on the GPU device in the last frame, which the statistics of the app add to the counters of the composer and of the other sources.
    struct Stats {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_FRAME_SOURCE_STATS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.FrameSource.Stats";

        std::uint64_t passes{};
        std::uint64_t drawCalls{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsFrameSourceStats toC(const Stats& value) noexcept {
            HaylenGraphicsFrameSourceStats result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.passes = value.passes;
            result.drawCalls = value.drawCalls;
            return result;
        }
        [[nodiscard]] static Stats fromC(const HaylenGraphicsFrameSourceStats& value) noexcept {
            Stats result;
            result.passes = value.passes;
            result.drawCalls = value.drawCalls;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.FrameSource";

    FrameSourceClient() = default;
    explicit FrameSourceClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsFrameSourceTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->composite == nullptr) {
            return "the function \"composite\"";
        }
        return {};
    }

    void beginFrame(const FrameSourceClient::Frame& frame) const {
        if (table->beginFrame == nullptr) {
            return;
        }
        const HaylenGraphicsFrameSourceFrame frameValue = FrameSourceClient::Frame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beginFrame(self, &frameValue, failure.getError());
        failure.check(code, kName, "beginFrame");
    }

    void closeEntry() const {
        if (table->closeEntry == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->closeEntry(self, failure.getError());
        failure.check(code, kName, "closeEntry");
    }

    void prepare() const {
        if (table->prepare == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->prepare(self, failure.getError());
        failure.check(code, kName, "prepare");
    }

    void upload() const {
        if (table->upload == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->upload(self, failure.getError());
        failure.check(code, kName, "upload");
    }

    [[nodiscard]] bool readsScreen() const noexcept {
        if (table->readsScreen == nullptr) {
            return false;
        }
        return table->readsScreen(self);
    }

    [[nodiscard]] bool usesWindowDepth() const noexcept {
        if (table->usesWindowDepth == nullptr) {
            return true;
        }
        return table->usesWindowDepth(self);
    }

    void renderOffscreen(std::uint64_t entry) const {
        if (table->renderOffscreen == nullptr) {
            return;
        }
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->renderOffscreen(self, entry, failure.getError());
        failure.check(code, kName, "renderOffscreen");
    }

    void composite(std::uint64_t entry, const FrameSourceClient::Pass& pass) const {
        const HaylenGraphicsFrameSourcePass passValue = FrameSourceClient::Pass::toC(pass);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->composite(self, entry, &passValue, failure.getError());
        failure.check(code, kName, "composite");
    }

    void endFrame() const noexcept {
        if (table->endFrame == nullptr) {
            return;
        }
        table->endFrame(self);
    }

    [[nodiscard]] FrameSourceClient::Stats getStats() const noexcept {
        if (table->getStats == nullptr) {
            return {};
        }
        HaylenGraphicsFrameSourceStats result{};
        table->getStats(self, &result);
        return FrameSourceClient::Stats::fromC(result);
    }

  private:
    const HaylenGraphicsFrameSourceTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::FrameSourceClient::PassKind> : EnumTable<haylen::graphics::FrameSourceClient::PassKind> {
    static constexpr std::array<Entry, 2> kNames{{{"image", Value::Image}, {"swapchain", Value::Swapchain}}};
};

} // namespace haylen::core
