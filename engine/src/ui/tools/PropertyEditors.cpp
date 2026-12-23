#include "haylen/ui/tools/PropertyEditors.hpp"

#include <algorithm>
#include <stdexcept>
#include <utility>

#include "ui/tools/BuiltInEditors.hpp"

namespace haylen::ui {

// An editor that was added, which its connection removes and blocks.
class PropertyEditors::Entry final : public core::Connection::Link {
  public:
    Entry(PropertyEditors& registry, std::string type, Match target, Editor value, core::Lifetime lifetime) : editors(&registry), cellType(std::move(type)), match(std::move(target)), editor(std::move(value)), owner(std::move(lifetime)) {}

    void disconnect() override {
        if (connected) {
            connected = false;
            editors->remove(*this);
        }
    }
    [[nodiscard]] bool isConnected() const noexcept override {
        return connected && !owner.isEnded();
    }
    void setBlocked(bool value) override {
        if (blocked != value) {
            blocked = value;
            ++editors->revision;
        }
    }
    [[nodiscard]] bool isBlocked() const noexcept override {
        return blocked;
    }

    // Whether lookups find the editor.
    [[nodiscard]] bool isLive() const noexcept {
        return isConnected() && !blocked;
    }

    PropertyEditors* editors;
    std::string cellType;
    Match match;
    Editor editor;
    core::Lifetime owner;
    bool connected = true;
    bool blocked = false;

    // Whether the revision counted the end of the owner.
    bool ended = false;
};

// Marks a lookup that runs, so the entries keep their places while the editors it asks add or remove editors.
class PropertyEditors::FindScope final {
  public:
    explicit FindScope(const PropertyEditors& registry) noexcept : editors(registry) {
        ++editors.finding;
    }
    ~FindScope() {
        --editors.finding;
    }

    FindScope(const FindScope&) = delete;
    FindScope& operator=(const FindScope&) = delete;

  private:
    const PropertyEditors& editors;
};

PropertyEditors::PropertyEditors() {
    BuiltInEditors::addTo(*this);
}

PropertyEditors::~PropertyEditors() = default;

core::Connection PropertyEditors::add(Match match, Editor editor, core::Lifetime owner) {
    check(match, editor);
    if (finding == 0) {
        prune();
    }

    ++serial;
    ++revision;
    auto entry = std::make_shared<Entry>(*this, "editor" + std::to_string(serial), std::move(match), std::move(editor), std::move(owner));
    entries.push_back(entry);
    return core::Connection(entry);
}

void PropertyEditors::check(const Match& match, const Editor& editor) {
    if (match.type.empty() == match.property.empty()) {
        throw std::invalid_argument("A property editor edits either the values of a type or the values of a property, so give it one of \"type\" and \"property\".");
    }

    if (!editor.cell.is_object() || !editor.show || !editor.read) {
        throw std::invalid_argument("A property editor needs the template of its cell, \"show\" and \"read\".");
    }

    checkFields(editor.cell);
}

// The fields of the row belong to the tool, which binds them around the editor.
void PropertyEditors::checkFields(const core::Json& node) {
    const auto bind = node.find("bind");
    if (bind != node.end() && bind->is_object()) {
        for (const auto& [property, field] : bind->items()) {
            if (field.is_string() && std::ranges::find(kRowFields, field.get_ref<const std::string&>()) != kRowFields.end()) {
                throw std::invalid_argument("The template of a property editor binds the field \"" + field.get<std::string>() + "\", which belongs to the row of the tool around it.");
            }
        }
    }

    const auto children = node.find("children");
    if (children == node.end() || !children->is_array()) {
        return;
    }

    for (const core::Json& child : *children) {
        checkFields(child);
    }
}

void PropertyEditors::remove(const Entry&) noexcept {
    ++revision;
    if (finding == 0) {
        prune();
    }
}

void PropertyEditors::clear() noexcept {
    entries.clear();
    ++revision;
}

void PropertyEditors::prune() noexcept {
    std::erase_if(entries, [](const std::shared_ptr<Entry>& entry) { return !entry->isConnected(); });
}

// The newest editors come last, so the lookup walks back from the count of editors it began with, which editors added meanwhile do not change.
PropertyEditors::Found PropertyEditors::find(const Field& field, const core::Variant& value) const {
    const FindScope scope(*this);
    const std::size_t count = entries.size();
    for (const bool byName : {true, false}) {
        const std::string_view wanted = byName ? field.name : field.type;
        for (std::size_t index = count; index > 0; --index) {
            const std::shared_ptr<Entry> entry = entries[index - 1];
            const std::string& target = byName ? entry->match.property : entry->match.type;
            if (!wanted.empty() && target == wanted && accepts(*entry, field, value)) {
                return {.cellType = entry->cellType, .editor = std::shared_ptr<const Editor>(entry, &entry->editor)};
            }
        }
    }

    for (std::size_t index = count; index > 0; --index) {
        const std::shared_ptr<Entry> entry = entries[index - 1];
        if (entry->match.type == kText && accepts(*entry, field, value)) {
            return {.cellType = entry->cellType, .editor = std::shared_ptr<const Editor>(entry, &entry->editor)};
        }
    }

    throw std::logic_error("Every value has the editor of JSON text.");
}

bool PropertyEditors::accepts(const Entry& entry, const Field& field, const core::Variant& value) {
    return entry.isLive() && (!entry.editor.accepts || entry.editor.accepts(field, value));
}

std::string_view PropertyEditors::getType(const core::TypeDescriptor::Property& property) noexcept {
    return property.isEnum() || !property.getChoices().empty() ? kChoice : core::EnumNames<core::Variant::Kind>::name(property.getKind());
}

std::uint64_t PropertyEditors::getRevision() const noexcept {
    for (const std::shared_ptr<Entry>& entry : entries) {
        if (!entry->ended && entry->owner.isEnded()) {
            entry->ended = true;
            ++revision;
        }
    }

    return revision;
}

void PropertyEditors::forEach(const std::function<void(std::string_view cellType, const core::Json& cell)>& visit) const {
    const FindScope scope(*this);
    const std::size_t count = entries.size();
    for (std::size_t index = 0; index < count; ++index) {
        const Entry& entry = *entries[index];
        if (entry.isConnected()) {
            visit(entry.cellType, entry.editor.cell);
        }
    }
}

} // namespace haylen::ui
