// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `73e7b9f708aed93b931ea7a660f8468ad09dedc2ad728be5f5f371b1edeb411f`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenGraphics.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/graphics/VectorFormatClient.hpp"

namespace haylen::graphics {

// The client of the service `haylen.graphics.VectorFormats`, which calls the table of its provider. The formats of vector images, which every vector image that the engine reads goes through, starting with the reader of SVG documents of the engine. A file that a format of a plugin recognizes opens through it before the formats added earlier, the format added last first, so a plugin also takes the place of the reader of SVG.
class VectorFormatsClient final {
  public:
    static constexpr std::string_view kName = "haylen.graphics.VectorFormats";

    VectorFormatsClient() = default;
    explicit VectorFormatsClient(HaylenObject object) noexcept : table(static_cast<const HaylenGraphicsVectorFormatsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle add(VectorFormatClient format, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, format.getObject(), owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle format) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, format, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenGraphicsVectorFormatsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::graphics
