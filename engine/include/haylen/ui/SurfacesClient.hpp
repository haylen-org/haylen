// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `7a717c346e804204f8091e14a298d377c861b272b09adac51ab51757891de128`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/LayerClient.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.Surfaces`, which calls the table of its provider. The surfaces of the UI, each a render target or an output on another display where GUIs mount with a layout, a focus and an input of their own, such as the screen of a machine in a 3D world. The GUIs of a surface draw into its target in every frame, and whoever made it shows the target anywhere, such as in a material of 3D or a picture of 2D, and hands it the pointers that meet it there.
class SurfacesClient final {
  public:
    // The room that stays free along the edges of a surface, in units of the UI.
    struct Insets {
        static constexpr std::uint64_t kType = HAYLEN_UI_SURFACES_INSETS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Surfaces.Insets";

        float left{};
        float top{};
        float right{};
        float bottom{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiSurfacesInsets toC(const Insets& value) noexcept {
            HaylenUiSurfacesInsets result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.left = value.left;
            result.top = value.top;
            result.right = value.right;
            result.bottom = value.bottom;
            return result;
        }
        [[nodiscard]] static Insets fromC(const HaylenUiSurfacesInsets& value) noexcept {
            Insets result;
            result.left = value.left;
            result.top = value.top;
            result.right = value.right;
            result.bottom = value.bottom;
            result.next = value.header.next;
            return result;
        }
    };

    // How a surface looks.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_UI_SURFACES_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Surfaces.Options";

        std::uint32_t width{};
        std::uint32_t height{};
        float pixelDensity{};
        SurfacesClient::Insets safeInsets{};
        haylen::math::Color clearColor{0.0F, 0.0F, 0.0F, 0.0F};
        bool mipmaps{};
        std::string_view name{};
        bool decorative{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiSurfacesOptions toC(const Options& value) noexcept {
            HaylenUiSurfacesOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.width = value.width;
            result.height = value.height;
            result.pixelDensity = value.pixelDensity;
            result.safeInsets = SurfacesClient::Insets::toC(value.safeInsets);
            result.clearColor = haylen::core::ContractValues::toC(value.clearColor);
            result.mipmaps = value.mipmaps;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.decorative = value.decorative;
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenUiSurfacesOptions& value) noexcept {
            Options result;
            result.width = value.width;
            result.height = value.height;
            result.pixelDensity = value.pixelDensity;
            result.safeInsets = SurfacesClient::Insets::fromC(value.safeInsets);
            result.clearColor = haylen::core::ContractValues::fromC(value.clearColor);
            result.mipmaps = value.mipmaps;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.decorative = value.decorative;
            result.next = value.header.next;
            return result;
        }
    };

    // How the development tools and screen readers take the surface of an output, whose size, scale, safe area and clear color come from the output.
    struct OutputOptions {
        static constexpr std::uint64_t kType = HAYLEN_UI_SURFACES_OUTPUT_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Surfaces.OutputOptions";

        std::string_view name{};
        bool decorative{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiSurfacesOutputOptions toC(const OutputOptions& value) noexcept {
            HaylenUiSurfacesOutputOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.decorative = value.decorative;
            return result;
        }
        [[nodiscard]] static OutputOptions fromC(const HaylenUiSurfacesOutputOptions& value) noexcept {
            OutputOptions result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.decorative = value.decorative;
            result.next = value.header.next;
            return result;
        }
    };

    // What a surface is now.
    struct Description {
        static constexpr std::uint64_t kType = HAYLEN_UI_SURFACES_DESCRIPTION_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.Surfaces.Description";

        haylen::math::Vec2 size{};
        float pixelDensity{};
        haylen::math::Rect2D safeArea{};
        bool focused{};
        bool visible{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiSurfacesDescription toC(const Description& value) noexcept {
            HaylenUiSurfacesDescription result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.size = haylen::core::ContractValues::toC(value.size);
            result.pixelDensity = value.pixelDensity;
            result.safeArea = haylen::core::ContractValues::toC(value.safeArea);
            result.focused = value.focused;
            result.visible = value.visible;
            return result;
        }
        [[nodiscard]] static Description fromC(const HaylenUiSurfacesDescription& value) noexcept {
            Description result;
            result.size = haylen::core::ContractValues::fromC(value.size);
            result.pixelDensity = value.pixelDensity;
            result.safeArea = haylen::core::ContractValues::fromC(value.safeArea);
            result.focused = value.focused;
            result.visible = value.visible;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.Surfaces";

    SurfacesClient() = default;
    explicit SurfacesClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiSurfacesTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const SurfacesClient::Options& options) const {
        const HaylenUiSurfacesOptions optionsValue = SurfacesClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    [[nodiscard]] HaylenHandle createOnOutput(HaylenOwner owner, std::uint32_t output, const SurfacesClient::OutputOptions& options) const {
        const HaylenUiSurfacesOutputOptions optionsValue = SurfacesClient::OutputOptions::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->createOnOutput(self, owner, output, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "createOnOutput");
        return result;
    }

    void reshape(HaylenHandle surface, const SurfacesClient::Options& options) const {
        const HaylenUiSurfacesOptions optionsValue = SurfacesClient::Options::toC(options);
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->reshape(self, surface, &optionsValue, failure.getError());
        failure.check(code, kName, "reshape");
    }

    [[nodiscard]] SurfacesClient::Description describe(HaylenHandle surface) const {
        HaylenUiSurfacesDescription result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->describe(self, surface, &result, failure.getError());
        failure.check(code, kName, "describe");
        return SurfacesClient::Description::fromC(result);
    }

    [[nodiscard]] HaylenInstance getInstance(HaylenHandle surface) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getInstance(self, surface, &result, failure.getError());
        failure.check(code, kName, "getInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle fromInstance(HaylenInstance instance, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->fromInstance(self, instance, owner, &result, failure.getError());
        failure.check(code, kName, "fromInstance");
        return result;
    }

    [[nodiscard]] HaylenHandle getTarget(HaylenHandle surface, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getTarget(self, surface, owner, &result, failure.getError());
        failure.check(code, kName, "getTarget");
        return result;
    }

    void setSharedTarget(HaylenHandle surface, HaylenHandle target) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setSharedTarget(self, surface, target, failure.getError());
        failure.check(code, kName, "setSharedTarget");
    }

    void show(HaylenHandle surface) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->show(self, surface, failure.getError());
        failure.check(code, kName, "show");
    }

    void hide(HaylenHandle surface) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->hide(self, surface, failure.getError());
        failure.check(code, kName, "hide");
    }

    void focus(HaylenHandle surface) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->focus(self, surface, failure.getError());
        failure.check(code, kName, "focus");
    }

    void setScreenCorners(HaylenHandle surface, std::span<const HaylenVec2> corners) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setScreenCorners(self, surface, corners.data(), corners.size(), failure.getError());
        failure.check(code, kName, "setScreenCorners");
    }

    [[nodiscard]] bool sendPointer(HaylenHandle surface, const LayerClient::Pointer& pointer) const {
        const HaylenUiLayerPointer pointerValue = LayerClient::Pointer::toC(pointer);
        bool result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->sendPointer(self, surface, &pointerValue, &result, failure.getError());
        failure.check(code, kName, "sendPointer");
        return result;
    }

    void release(HaylenHandle surface) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, surface, failure.getError());
        failure.check(code, kName, "release");
    }

  private:
    const HaylenUiSurfacesTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
