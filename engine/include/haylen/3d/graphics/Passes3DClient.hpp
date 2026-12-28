// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `956cf899e57a4edc8a02de8750c2868ce40cd19e763a36542244d5d95955e18b`.
#pragma once

#include <array>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.Passes3D`, which calls the table of its provider. The passes that plugins add, which every view draws: the mesh instances whose layers share a bit with the layers of a pass draw once more with the material of the pass in place of their own, among the surfaces of the view, as a shell, a coat or a second look does, or over every surface without a test of depth, as a silhouette that shows through walls does.
class Passes3DClient final {
  public:
    // Where a pass draws in the frame of a view.
    enum class Point : std::uint32_t {
        Surfaces,
        Overlay,
    };

    // How a pass draws.
    struct Options {
        static constexpr std::uint64_t kType = HAYLEN_GRAPHICS3D_PASSES3D_OPTIONS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.graphics3d.Passes3D.Options";

        HaylenHandle material{};
        Passes3DClient::Point point{};
        std::uint32_t layers{};
        std::span<const HaylenString> tags{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenGraphics3DPasses3DOptions toC(const Options& value) noexcept {
            HaylenGraphics3DPasses3DOptions result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.material = value.material;
            result.point = static_cast<std::uint32_t>(value.point);
            result.layers = value.layers;
            result.tags = value.tags.data();
            result.tagsCount = value.tags.size();
            return result;
        }
        [[nodiscard]] static Options fromC(const HaylenGraphics3DPasses3DOptions& value) noexcept {
            Options result;
            result.material = value.material;
            result.point = static_cast<Passes3DClient::Point>(value.point);
            result.layers = value.layers;
            result.tags = value.tagsCount == 0 ? std::span<const HaylenString>() : std::span<const HaylenString>(value.tags, value.tagsCount);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.graphics3d.Passes3D";

    Passes3DClient() = default;
    explicit Passes3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DPasses3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view name, const Passes3DClient::Options& options, HaylenOwner owner) const {
        const HaylenGraphics3DPasses3DOptions optionsValue = Passes3DClient::Options::toC(options);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(name), &optionsValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle pass) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, pass, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGraphics3DPasses3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d

namespace haylen::core {

template <> struct EnumNames<haylen::graphics3d::Passes3DClient::Point> : EnumTable<haylen::graphics3d::Passes3DClient::Point> {
    static constexpr std::array<Entry, 2> kNames{{{"surfaces", Value::Surfaces}, {"overlay", Value::Overlay}}};
};

} // namespace haylen::core
