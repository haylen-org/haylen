#include "haylen/ui/Model.hpp"

#include <stdexcept>
#include <utility>

namespace haylen::ui {

Model::Model(core::Json fields) : values(std::move(fields)) {
    if (!values.is_object()) {
        throw std::invalid_argument("A model of the UI takes a table of fields, such as \"{volume = 0.7, name = 'Ada'}\".");
    }
}

const core::Json* Model::find(std::string_view field) const {
    const auto found = values.find(field);
    return found != values.end() ? &*found : nullptr;
}

void Model::set(std::string_view field, core::Json value) {
    const core::Json* current = find(field);
    if (current != nullptr && *current == value) {
        return;
    }

    std::string name(field);
    core::Json& stored = values[name];
    stored = std::move(value);
    ++revision;
    revisions.insert_or_assign(name, revision);
    changed.emit(name, stored);
}

std::uint64_t Model::getRevision(std::string_view field) const {
    const auto found = revisions.find(field);
    return found != revisions.end() ? found->second : 1;
}

} // namespace haylen::ui
