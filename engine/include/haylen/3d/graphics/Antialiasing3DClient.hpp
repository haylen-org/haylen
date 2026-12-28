// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `4b54f1454a1e6f0123ee942a81fc1da02257102781ee66b89dc3a80511bdc5f4`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Vec2.hpp"

namespace haylen::graphics3d {

// The client of the interface `haylen.graphics3d.Antialiasing3D`, which calls the table of its provider. A way of a plugin to smooth the edges of the 3D views whose cameras name it, after a view drew its light and before its exposure, its effects and its output read it, as the built-in methods `temporal`, `fxaa` and `smaa` do, such as an upscaler of a maker of GPUs that gathers the samples of many frames. The method records its work through the native scopes of `haylen.gpu.NativeInterop` between the passes of the view, reading and writing the images that the frame names by their ids. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does.
class Antialiasing3DClient final {
  public:
    // What the method reads of a view beyond its light.
    struct Needs {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_ANTIALIASING3D_NEEDS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Antialiasing3D.Needs";

        bool motion{};
        bool jitter{};
        bool reactive{};
        bool color{};
        bool upscales{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DAntialiasing3DNeeds toC(const Needs& value) noexcept {
            HaylenGraphics3DAntialiasing3DNeeds result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.motion = value.motion;
            result.jitter = value.jitter;
            result.reactive = value.reactive;
            result.color = value.color;
            result.upscales = value.upscales;
            return result;
        }
        [[nodiscard]] static Needs fromC(const HaylenGraphics3DAntialiasing3DNeeds& value) noexcept {
            Needs result;
            result.motion = value.motion;
            result.jitter = value.jitter;
            result.reactive = value.reactive;
            result.color = value.color;
            result.upscales = value.upscales;
            result.next = value.header.next;
            return result;
        }
    };

    // The view that the method smooths. Images are the ids of `haylen.gpu.NativeInterop`, 0 where the view has none, and an image of a view of two eyes is an array of two layers, one for each eye.
    struct Frame {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_ANTIALIASING3D_FRAME_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Antialiasing3D.Frame";

        std::uint64_t view{};
        std::uint64_t frame{};
        std::uint32_t views{};
        haylen::math::Vec2 size{};
        haylen::math::Vec2 outputSize{};
        bool compresses{};
        std::uint64_t light{};
        std::uint64_t output{};
        std::uint64_t additive{};
        std::uint64_t additiveOutput{};
        std::uint64_t depth{};
        float farDepth{};
        std::uint64_t motion{};
        haylen::math::Vec2 jitter{};
        haylen::math::Vec2 previousJitter{};
        haylen::math::Mat4 viewMatrix{};
        haylen::math::Mat4 projection{};
        bool history{};
        std::uint64_t stillFrames{};
        float exposure{};
        std::uint64_t autoExposure{};
        std::uint64_t reactive{};
        std::uint64_t color{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DAntialiasing3DFrame toC(const Frame& value) noexcept {
            HaylenGraphics3DAntialiasing3DFrame result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.view = value.view;
            result.frame = value.frame;
            result.views = value.views;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.outputSize = haylen::core::ContractValues::toC(value.outputSize);
            result.compresses = value.compresses;
            result.light = value.light;
            result.output = value.output;
            result.additive = value.additive;
            result.additiveOutput = value.additiveOutput;
            result.depth = value.depth;
            result.farDepth = value.farDepth;
            result.motion = value.motion;
            result.jitter = haylen::core::ContractValues::toC(value.jitter);
            result.previousJitter = haylen::core::ContractValues::toC(value.previousJitter);
            result.viewMatrix = haylen::core::ContractValues::toC(value.viewMatrix);
            result.projection = haylen::core::ContractValues::toC(value.projection);
            result.history = value.history;
            result.stillFrames = value.stillFrames;
            result.exposure = value.exposure;
            result.autoExposure = value.autoExposure;
            result.reactive = value.reactive;
            result.color = value.color;
            return result;
        }
        [[nodiscard]] static Frame fromC(const HaylenGraphics3DAntialiasing3DFrame& value) noexcept {
            Frame result;
            result.view = value.view;
            result.frame = value.frame;
            result.views = value.views;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.outputSize = haylen::core::ContractValues::fromC(value.outputSize);
            result.compresses = value.compresses;
            result.light = value.light;
            result.output = value.output;
            result.additive = value.additive;
            result.additiveOutput = value.additiveOutput;
            result.depth = value.depth;
            result.farDepth = value.farDepth;
            result.motion = value.motion;
            result.jitter = haylen::core::ContractValues::fromC(value.jitter);
            result.previousJitter = haylen::core::ContractValues::fromC(value.previousJitter);
            result.viewMatrix = haylen::core::ContractValues::fromC(value.viewMatrix);
            result.projection = haylen::core::ContractValues::fromC(value.projection);
            result.history = value.history;
            result.stillFrames = value.stillFrames;
            result.exposure = value.exposure;
            result.autoExposure = value.autoExposure;
            result.reactive = value.reactive;
            result.color = value.color;
            result.next = value.header.next;
            return result;
        }
    };

    // What the method made of the frame.
    struct Result {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_ANTIALIASING3D_RESULT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Antialiasing3D.Result";

        std::uint64_t light{};
        std::uint64_t additive{};
        bool settling{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DAntialiasing3DResult toC(const Result& value) noexcept {
            HaylenGraphics3DAntialiasing3DResult result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.light = value.light;
            result.additive = value.additive;
            result.settling = value.settling;
            return result;
        }
        [[nodiscard]] static Result fromC(const HaylenGraphics3DAntialiasing3DResult& value) noexcept {
            Result result;
            result.light = value.light;
            result.additive = value.additive;
            result.settling = value.settling;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.Antialiasing3D";

    Antialiasing3DClient() = default;
    explicit Antialiasing3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DAntialiasing3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    // What the table of the object needs and does not give, as a sentence names it, or an empty text for a table that is whole.
    [[nodiscard]] std::string_view findMissing() const noexcept {
        if (table->getNeeds == nullptr) {
            return "the function \"getNeeds\"";
        }
        if (table->render == nullptr) {
            return "the function \"render\"";
        }
        return {};
    }

    [[nodiscard]] Antialiasing3DClient::Needs getNeeds() const {
        HaylenGraphics3DAntialiasing3DNeeds result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getNeeds(self, &result, failure.getError());
        failure.check(code, kName, "getNeeds");
        return Antialiasing3DClient::Needs::fromC(result);
    }

    [[nodiscard]] haylen::math::Vec2 getJitter(std::uint64_t frame, float enlargement) const {
        if (table->getJitter == nullptr) {
            return {};
        }
        HaylenVec2 result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getJitter(self, frame, enlargement, &result, failure.getError());
        failure.check(code, kName, "getJitter");
        return haylen::core::ContractValues::fromC(result);
    }

    [[nodiscard]] Antialiasing3DClient::Result render(const Antialiasing3DClient::Frame& frame) const {
        const HaylenGraphics3DAntialiasing3DFrame frameValue = Antialiasing3DClient::Frame::toC(frame);
        HaylenGraphics3DAntialiasing3DResult result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, &frameValue, &result, failure.getError());
        failure.check(code, kName, "render");
        return Antialiasing3DClient::Result::fromC(result);
    }

  private:
    const HaylenGraphics3DAntialiasing3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
