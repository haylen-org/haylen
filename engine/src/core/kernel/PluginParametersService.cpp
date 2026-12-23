#include "core/kernel/PluginParametersService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/VariantJson.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/JsonReader.hpp"

namespace haylen::core {

// The values of an entry parse once, so the map that a plugin received stays where it is for the rest of the process.
const Variant& PluginParametersService::get(std::string_view plugin) {
    const std::scoped_lock lock(mutex);
    const AppPlugins::Entry* entry = find(plugin);
    if (entry == nullptr) {
        throw ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The app holds no engine part of the plugin \"{}\", so it has no parameters to read. List the plugin in \"plugins\" of \"haylen.json\".", plugin));
    }

    std::pair<std::string, std::string> source(plugin, entry->parameters);
    if (const auto found = values.find(source); found != values.end()) {
        return found->second;
    }

    const std::string subject = std::format("the parameters of the plugin \"{}\"", plugin);
    const Json document = JsonReader::parseSubject(entry->parameters, subject);
    JsonReader::fromSubject(document, subject).requireObject();
    return values.emplace(std::move(source), VariantJson::fromJson(document)).first->second;
}

const AppPlugins::Entry* PluginParametersService::find(std::string_view plugin) const noexcept {
    for (const auto* list : {&program.processPlugins, &program.appPlugins}) {
        for (const AppPlugins::Entry& entry : *list) {
            if (entry.id == plugin) {
                return &entry;
            }
        }
    }

    return nullptr;
}

} // namespace haylen::core
