#include "haylen/platform/SystemAnswer.hpp"

#include <stdexcept>

#include "haylen/core/JsonReader.hpp"

namespace haylen::platform {

// An answer of native code that breaks its form fails as unsupported with the sentence that says what is wrong, so a broken answer fails the call instead of the engine.
SystemAnswer SystemAnswer::fromJson(const core::Json& value) {
    try {
        return read(core::JsonReader::fromSubject(value, "answer of the platform"));
    } catch (const std::invalid_argument& error) {
        return {.state = State::Unsupported, .missing = {}, .message = error.what()};
    }
}

core::Json SystemAnswer::missingToJson() const {
    core::Json list = core::Json::array();
    for (const Requirement& requirement : missing) {
        list.push_back({{"kind", requirement.kind}, {"name", requirement.name}, {"file", requirement.file}, {"snippet", requirement.snippet}});
    }

    return list;
}

SystemAnswer SystemAnswer::read(const core::JsonReader& answer) {
    answer.requireObject({"state", "message", "missing", "text"});

    SystemAnswer result;
    result.state = answer.at("state").readName<State>();
    result.message = answer.readText("message", "");
    const std::optional<core::JsonReader> missing = answer.find("missing");
    if (!missing) {
        return result;
    }

    missing->requireList();
    for (std::size_t index = 0; index < missing->size(); ++index) {
        const core::JsonReader entry = missing->item(index);
        entry.requireObject({"kind", "name", "file", "snippet"});
        result.missing.push_back({.kind = entry.readText("kind", ""), .name = entry.readText("name", ""), .file = entry.readText("file", ""), .snippet = entry.readText("snippet", "")});
    }

    return result;
}

} // namespace haylen::platform
