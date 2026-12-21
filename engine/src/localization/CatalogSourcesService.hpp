#pragma once

#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/localization/Catalog.hpp"
#include "haylen/localization/CatalogSourceClient.hpp"
#include "haylen/localization/CatalogSourcesProvider.hpp"

namespace haylen::core {
class LifetimesService;
}

namespace haylen::localization {

// The provider of `haylen.localization.CatalogSources`, which keeps the sources of texts that plugins add while their owners last, asks each one once for every language that becomes the current or the fallback language, and lays the texts that each one delivers over the texts of the package as a layer of the catalog, numbered by its handle so a source added later lies over one added before it.
class CatalogSourcesService final : public CatalogSourcesProvider {
  public:
    explicit CatalogSourcesService(Catalog& texts) noexcept : catalog(texts) {}

    // Takes the owners of the kernel and what asks for the frame that shows changed texts, once the engine starts the plugin.
    void start(core::LifetimesService& owners, std::function<void()> onChange) {
        lifetimes = &owners;
        changed = std::move(onChange);
    }

    [[nodiscard]] HaylenHandle add(std::string_view name, CatalogSourceClient source, HaylenOwner owner) override;
    void remove(HaylenHandle source) override;
    void deliver(HaylenHandle source, std::string_view language, std::string_view texts) override;

    // Asks every source for the current and the fallback language that it was not asked for yet.
    void ask();

    // Forgets every source with its texts, which the stop of the app needs.
    void clear();

  private:
    struct Entry {
        std::string name;
        CatalogSourceClient source;
        std::set<std::string, std::less<>> asked;
    };

    void ask(HaylenHandle source);
    void forget(HaylenHandle source);
    [[nodiscard]] const Entry& find(HaylenHandle source) const;

    // Names the texts of a language from a source after `the`, as the sentences of their mistakes do.
    [[nodiscard]] static std::string describe(std::string_view tag, std::string_view name);

    // Reads the texts of a language as a language file of the package is read.
    [[nodiscard]] static core::Json parse(std::string_view texts, std::string_view subject);

    Catalog& catalog;
    core::LifetimesService* lifetimes = nullptr;
    std::function<void()> changed;
    std::map<HaylenHandle, Entry> added;

    // The handles that `ask` visits, which a source may remove while it is asked.
    std::vector<HaylenHandle> asking;
    HaylenHandle next = 1;
    core::LifetimeSource alive;
};

} // namespace haylen::localization
