#include "localization/CatalogSourcesService.hpp"

#include <array>
#include <format>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/core/Log.hpp"

namespace haylen::localization {

HaylenHandle CatalogSourcesService::add(std::string_view name, CatalogSourceClient source, HaylenOwner owner) {
    const std::size_t dot = name.find('.');
    if (dot == std::string_view::npos || dot == 0 || dot + 1 == name.size()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The catalog source \"{}\" needs a name that starts with the id of its plugin and a dot, such as \"remote-texts.Server\".", name));
    }

    if (!source.isPresent()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The catalog source \"{}\" needs the object that implements it.", name));
    }

    const HaylenHandle id = next++;
    added.emplace(id, Entry{.name = std::string(name), .source = source, .asked = {}});

    // clang-format off
    try {
        lifetimes->onEnd(owner, [this, living = alive.getLifetime(), id] {
            if (!living.isEnded() && added.contains(id)) {
                forget(id);
            }
        });
    } catch (...) {
        added.erase(id);
        throw;
    }
    // clang-format on

    ask(id);
    return id;
}

void CatalogSourcesService::remove(HaylenHandle source) {
    (void)find(source);
    forget(source);
}

void CatalogSourcesService::deliver(HaylenHandle source, std::string_view language, std::string_view texts) {
    const Entry& entry = find(source);
    std::string tag;
    try {
        tag = Catalog::normalizeTag(language);
        const std::string subject = describe(tag, entry.name);
        const core::Json table = parse(texts, subject);
        catalog.setLayer(source, tag, core::JsonReader::fromSubject(table, subject));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }

    // The texts of a language that shows nothing yet wait in the catalog without a frame of their own.
    if (tag == catalog.getLanguage() || tag == catalog.getFallback()) {
        changed();
    }
}

void CatalogSourcesService::ask() {
    asking.clear();
    for (const auto& [id, entry] : added) {
        asking.push_back(id);
    }

    for (const HaylenHandle id : asking) {
        ask(id);
    }
}

void CatalogSourcesService::clear() {
    for (const auto& [id, entry] : added) {
        catalog.removeLayer(id);
    }

    added.clear();
}

// A source may deliver, change the language or remove itself while it loads, so the entry is found again after every call.
void CatalogSourcesService::ask(HaylenHandle source) {
    const std::array<std::string, 2> wanted{catalog.getLanguage(), catalog.getFallback()};
    for (const std::string& tag : wanted) {
        const auto found = added.find(source);
        if (found == added.end()) {
            return;
        }

        if (tag.empty() || !found->second.asked.insert(tag).second) {
            continue;
        }

        const std::string name = found->second.name;
        const CatalogSourceClient client = found->second.source;
        try {
            client.load(tag);
        } catch (const core::ContractError& error) {
            core::Log::warning("The catalog source \"{}\" could not load the texts of \"{}\": {}", name, tag, error.what());
        }
    }
}

void CatalogSourcesService::forget(HaylenHandle source) {
    added.erase(source);
    catalog.removeLayer(source);
    changed();
}

const CatalogSourcesService::Entry& CatalogSourcesService::find(HaylenHandle source) const {
    const auto found = added.find(source);
    if (found == added.end()) {
        throw core::ContractError(HAYLEN_RESULT_STALE, std::format("The catalog source {} was removed or its owner ended.", source));
    }

    return found->second;
}

std::string CatalogSourcesService::describe(std::string_view tag, std::string_view name) {
    return std::format("localization table of \"{}\" from the catalog source \"{}\"", tag, name);
}

core::Json CatalogSourcesService::parse(std::string_view texts, std::string_view subject) {
    try {
        return core::Json::parse(texts);
    } catch (const core::Json::exception& failure) {
        throw std::invalid_argument(core::JsonValidator::describe(failure, texts, "The " + std::string(subject)));
    }
}

} // namespace haylen::localization
