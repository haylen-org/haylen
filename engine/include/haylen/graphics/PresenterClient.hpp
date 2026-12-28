// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `41b25efde1ab415a10bc256709e551279bcd78feacb78f9f3c37cbaf35df6831`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.Presenter`, which calls the table of its provider. What brings each frame of an app onto the swapchains of its surfaces, which every engine provides and which the frame composer calls for every frame that draws: it hears the markers of the frame, waits before the platform reads the input of the next frame, takes the image of the screen where it asks for it and submits and presents the frame. A plugin wraps it to stand between the frames of the app and the display, such as the frame generation of a GPU vendor, which presents frames of its own between the frames of the app, or its latency reduction, which hears the markers and waits before the input of the next frame for as long as keeps the GPU from queuing frames.
class PresenterClient final {
  public:
    // A moment of a frame, in the order that every frame reaches them.
    enum class FrameMarker : std::uint32_t {
        SimulationStart,
        SimulationEnd,
        RenderSubmitStart,
        RenderSubmitEnd,
        PresentStart,
        PresentEnd,
        InputSample,
    };

    // What the presenter needs of the frames that the composer composes.
    struct Needs {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_PRESENTER_NEEDS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Presenter.Needs";

        bool screenImage{};
        std::uint32_t spareImages{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsPresenterNeeds toC(const Needs& value) noexcept {
            HaylenGraphicsPresenterNeeds result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.screenImage = value.screenImage;
            result.spareImages = value.spareImages;
            return result;
        }
        [[nodiscard]] static Needs fromC(const HaylenGraphicsPresenterNeeds& value) noexcept {
            Needs result;
            result.screenImage = value.screenImage;
            result.spareImages = value.spareImages;
            result.next = value.header.next;
            return result;
        }
    };

    // The frame that the composer presents.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS_PRESENTER_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics.Presenter.Frame";

        std::uint64_t number{};
        std::uint64_t screen{};
        std::span<const uint64_t> spares{};
        haylen::math::Vec2 size{};
        bool shown{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphicsPresenterFrame toC(const Frame& value) noexcept {
            HaylenGraphicsPresenterFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.number = value.number;
            result.screen = value.screen;
            result.spares = value.spares.data();
            result.sparesCount = value.spares.size();
            result.size = haylen::core::ContractValues::toC(value.size);
            result.shown = value.shown;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenGraphicsPresenterFrame& value) noexcept {
            Frame result;
            result.number = value.number;
            result.screen = value.screen;
            result.spares = value.sparesCount == 0 ? std::span<const uint64_t>() : std::span<const uint64_t>(value.spares, value.sparesCount);
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.shown = value.shown;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics.Presenter";

    PresenterClient() = default;
    explicit PresenterClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsPresenterTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] PresenterClient::Needs getNeeds() const noexcept {
        HaylenGraphicsPresenterNeeds result{};
        table->getNeeds(self, &result);
        return PresenterClient::Needs::fromC(result);
    }

    void mark(PresenterClient::FrameMarker marker, std::uint64_t frame) const noexcept {
        table->mark(self, static_cast<std::uint32_t>(marker), frame);
    }

    void beforeInputSample(std::uint64_t frame) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->beforeInputSample(self, frame, failure.getError());
        failure.check(code, kName, "beforeInputSample");
    }

    void present(const PresenterClient::Frame& frame) const {
        const HaylenGraphicsPresenterFrame frameValue = PresenterClient::Frame::toC(frame);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->present(self, &frameValue, failure.getError());
        failure.check(code, kName, "present");
    }

    void presentImage(std::uint64_t image, std::int32_t surface) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->presentImage(self, image, surface, failure.getError());
        failure.check(code, kName, "presentImage");
    }

  private:
    const HaylenGraphicsPresenterTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics

namespace haylen::core {

template <> struct EnumNames<haylen::graphics::PresenterClient::FrameMarker> : EnumTable<haylen::graphics::PresenterClient::FrameMarker> {
    static constexpr std::array<Entry, 7> kNames{{{"simulationStart", Value::SimulationStart}, {"simulationEnd", Value::SimulationEnd}, {"renderSubmitStart", Value::RenderSubmitStart}, {"renderSubmitEnd", Value::RenderSubmitEnd}, {"presentStart", Value::PresentStart}, {"presentEnd", Value::PresentEnd}, {"inputSample", Value::InputSample}}};
};

} // namespace haylen::core
