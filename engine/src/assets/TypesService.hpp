#pragma once

#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "core/OwnedEntries.hpp"
#include "haylen/assets/ConverterClient.hpp"
#include "haylen/assets/TypeClient.hpp"
#include "haylen/assets/TypesProvider.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Connection.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::assets {

class Manager;

// The provider of `haylen.assets.Types`, which adds the asset types of plugins to the asset manager of an engine next to the types of the engine, puts them in the place of the types of other plugins and adds extensions and converters to any type. An entry ends once it is removed or its owner ends, and every entry ends with the service.
class TypesService final : public TypesProvider {
  public:
    TypesService(Manager& manager, const core::LifetimesService& owners);

    [[nodiscard]] HaylenHandle add(TypeClient type, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle replace(TypeClient type, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle addExtensions(std::string_view type, std::span<const HaylenString> extensions, HaylenOwner owner) override;
    [[nodiscard]] HaylenHandle addConverter(std::string_view type, std::span<const HaylenString> extensions, ConverterClient converter, HaylenOwner owner) override;
    void remove(HaylenHandle type) override;

  private:
    [[nodiscard]] static std::vector<std::string> readExtensions(std::span<const HaylenString> extensions);
    [[nodiscard]] HaylenHandle enter(TypeClient type, HaylenOwner owner, bool replacing);

    Manager& assets;
    const core::LifetimesService& lifetimes;
    core::OwnedEntries<core::Connection> entries;
};

} // namespace haylen::assets
