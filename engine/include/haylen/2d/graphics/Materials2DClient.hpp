// The command "haylen engine contract" generates this file from `engine/contract/graphics2d.json`, and the digest of the rest of the file is `cb69fd46fce929547f492a777d9ff7cdaf6325c2ac1149026ebecff965e8e980`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics2D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics2d {

// The client of the service `haylen.graphics2d.Materials2D`, which calls the table of its provider. The materials of plugins, each one a shader of its own with values for its uniforms and textures, which the shapes, images, paths and meshes of `DrawLists2D` draw with, such as the flames of an effects runtime. A material is kept until it is released or its owner ends, and a list that draws with it keeps what it needs.
class Materials2DClient final {
  public:
    // How a material shades.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS2D_MATERIALS2D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics2d.Materials2D.Options";

        std::span<const std::byte> shader{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics2DMaterials2DOptions toC(const Options& value) noexcept {
            HaylenGraphics2DMaterials2DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.shader = haylen::core::ContractValues::toC(value.shader);
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics2DMaterials2DOptions& value) noexcept {
            Options result;
            result.shader = haylen::core::ContractValues::fromC(value.shader);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics2d.Materials2D";

    Materials2DClient() = default;
    explicit Materials2DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics2DMaterials2DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const Materials2DClient::Options& options) const {
        const HaylenGraphics2DMaterials2DOptions optionsValue = Materials2DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->create(self, owner, &optionsValue, &result, failure.getError());
        failure.check(code, kName, "create");
        return result;
    }

    void release(HaylenHandle material) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, material, failure.getError());
        failure.check(code, kName, "release");
    }

    void set(HaylenHandle material, std::string_view name, std::span<const float> values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, material, haylen::core::ContractValues::toC(name), values.data(), values.size(), failure.getError());
        failure.check(code, kName, "set");
    }

    void setTexture(HaylenHandle material, std::string_view name, HaylenHandle texture) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setTexture(self, material, haylen::core::ContractValues::toC(name), texture, failure.getError());
        failure.check(code, kName, "setTexture");
    }

  private:
    const HaylenGraphics2DMaterials2DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics2d
