// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `4c1b6b675801ef30779bf7fd0febe862272d51a849783693971146eab893c2da`.
#pragma once

#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The client of the service `haylen.graphics3d.Parameters3D`, which calls the table of its provider. The parameters of the scene, numbers that many materials share, kept by the name of a collection and the name of a uniform. The uniform block `scene_<collection>` of a surface shader, a raw shader or a post material reads its collection in every view from the next frame, such as the wind of `scene_wind`.
class Parameters3DClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics3d.Parameters3D";

    Parameters3DClient() = default;
    explicit Parameters3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphics3DParameters3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void set(std::string_view collection, std::string_view uniform, std::span<const float> values) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->set(self, haylen::core::ContractValues::toC(collection), haylen::core::ContractValues::toC(uniform), values.data(), values.size(), failure.getError());
        failure.check(code, kName, "set");
    }

    [[nodiscard]] bool remove(std::string_view collection) const noexcept {
        return table->remove(self, haylen::core::ContractValues::toC(collection));
    }

  private:
    const HaylenGraphics3DParameters3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics3d
