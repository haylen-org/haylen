#include "model/ModelMetadata.hpp"

#include <string>

#include "model/GltfRepacker.hpp"

namespace haylen::tools::model {

void ModelMetadata::write(core::Json& json, std::string_view source) {
    const core::Json asset = json["asset"];
    const core::Json extras = asset.value("extras", core::Json::object());
    const std::string_view origin = findText(extras, "source");
    const std::string_view license = findText(extras, "license");
    const std::string_view rights = license.empty() ? findText(asset, "copyright") : license;
    const std::string_view author = findText(extras, "author");

    core::Json& packet = findPacket(json);
    core::Json& context = packet["@context"];
    if (!context.is_null() && !context.is_object()) {
        return;
    }

    context.emplace("dc", "http://purl.org/dc/elements/1.1/");
    if (!packet.contains("dc:source")) {
        packet["dc:source"] = origin.empty() ? source : origin;
    }

    if (!rights.empty() && !packet.contains("dc:rights")) {
        context.emplace("rdf", "http://www.w3.org/1999/02/22-rdf-syntax-ns#");
        packet["dc:rights"] = {{"@type", "rdf:Alt"}, {"rdf:_1", {{"@language", "x-default"}, {"@value", rights}}}};
    }

    if (!author.empty() && !packet.contains("dc:creator")) {
        packet["dc:creator"] = {{"@list", core::Json::array({author})}};
    }
}

// The packet that the asset names, or a new one for an asset that names none.
core::Json& ModelMetadata::findPacket(core::Json& json) {
    constexpr const char* kExtension = "KHR_xmp_json_ld";
    core::Json& packets = json["extensions"][kExtension]["packets"];
    core::Json& metadata = json["asset"]["extensions"][kExtension];
    if (!metadata.contains("packet")) {
        metadata["packet"] = packets.size();
        packets.push_back(core::Json::object());
        GltfRepacker::markExtension(json, kExtension, false);
    }

    return packets[metadata["packet"].get<std::size_t>()];
}

std::string_view ModelMetadata::findText(const core::Json& object, std::string_view key) {
    const auto found = object.is_object() ? object.find(key) : object.end();
    return found != object.end() && found->is_string() ? std::string_view(found->get_ref<const std::string&>()) : std::string_view();
}

} // namespace haylen::tools::model
