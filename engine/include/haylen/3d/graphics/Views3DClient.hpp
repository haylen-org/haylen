// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `d9e49f2a1534803ae67d9d2271cb22c2dd32b0dbea124e2046d007fbb3edbfe8`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.Views3D`, which calls the table of its provider. The views of render worlds that plugins draw in a frame, into the screen, into a render target of `haylen.graphics.RenderTargets` or, through the texture of such a target, into anything that shows a texture, such as an image of the UI, a sprite of 2D or a material of 3D.
class Views3DClient final {
  public:
    // Where a view draws. A struct of zeros draws into the screen, or into the capture that is open.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_VIEWS3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Views3D.Options";

        HaylenHandle target{};
        haylen::math::Color clear{0.0F, 0.0F, 0.0F, 0.0F};
        std::int32_t order{};
        HaylenHandle without{};
        bool feedsWorld{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DViews3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DViews3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.target = value.target;
            result.clear = haylen::core::ContractValues::toC(value.clear);
            result.order = value.order;
            result.without = value.without;
            result.feedsWorld = value.feedsWorld;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DViews3DOptions& value) noexcept {
            Options result;
            result.target = value.target;
            result.clear = haylen::core::ContractValues::fromC(value.clear);
            result.order = value.order;
            result.without = value.without;
            result.feedsWorld = value.feedsWorld;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.Views3D";

    Views3DClient() = default;
    explicit Views3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DViews3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void render(HaylenHandle world, HaylenHandle camera, const Views3DClient::Options& options) const {
        const HaylenGraphics3DViews3DOptions optionsValue = Views3DClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->render(self, world, camera, &optionsValue, failure.getError());
        failure.check(code, kName, "render");
    }

  private:
    const HaylenGraphics3DViews3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
