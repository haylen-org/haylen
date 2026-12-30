#include "ui/components/tools/Inspector.hpp"

#include <algorithm>
#include <functional>
#include <memory>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "core/VariantJson.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Context.hpp"
#include "haylen/ui/PropertyReader.hpp"
#include "haylen/ui/PropertyWriter.hpp"
#include "ui/tools/EditorValue.hpp"
#include "ui/tools/StyleValues.hpp"
#include "ui/tools/UnfinishedValue.hpp"

namespace haylen::ui {

// The rows of the inspector, whose editors hand the changes of the person to the inspector, which reads them once the collection drew.
class Inspector::Rows final : public CollectionItems {
  public:
    explicit Rows(Inspector& owner) noexcept : inspector(owner) {}

    void setValue(std::size_t index, std::string_view field, const core::Json& value) override {
        CollectionItems::setValue(index, field, value);
        inspector.noteChange(index, field, value);
    }

  private:
    Inspector& inspector;
};

// A change of the value of one property, which merges with the changes of the same property that follow it within `kMergeSeconds` of the last one.
class Inspector::ValueEdit final : public UndoStack::Edit {
  public:
    ValueEdit(Inspector& owner, std::string name, core::Variant from, core::Variant to, double at) : inspector(owner), property(std::move(name)), before(std::move(from)), after(std::move(to)), time(at) {}

    void apply() override {
        inspector.store(property, after);
    }
    void revert() override {
        inspector.store(property, before);
    }

    [[nodiscard]] std::uint64_t getMergeKey() const noexcept override {
        return std::hash<std::string>{}(property) | 1U;
    }

    [[nodiscard]] bool merge(const Edit& later) override {
        const auto& next = static_cast<const ValueEdit&>(later);
        if (next.property != property || next.time - time > kMergeSeconds) {
            return false;
        }

        after = next.after;
        time = next.time;
        return true;
    }

  private:
    Inspector& inspector;
    std::string property;
    core::Variant before;
    core::Variant after;
    double time;
};

Inspector::Inspector() : shownRows(std::make_shared<Rows>(*this)) {}

Inspector::~Inspector() = default;

void Inspector::describe(KindBuilder<Inspector>& builder) {
    const Invalidation shown = Invalidation::kLayout | Invalidation::kAccessibility;
    builder.name("Inspector").parts({"cell", "scrollbar"});
    describeBehavior(builder);
    builder.event<Edited>();
    builder.custom<&Inspector::readProperties, &Inspector::writeProperties>("properties", {.invalidation = shown});
    builder.custom<&Inspector::readValues, &Inspector::writeValues>("values", {.invalidation = shown, .player = true});
    builder.property<&Inspector::labelWidth>("labelWidth", {.invalidation = Invalidation::kLayout, .min = 0.0, .max = 10000.0, .flags = {.inspect = true}});
}

void Inspector::readProperties(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!PropertyReader::isList(*value)) {
        reader.fail(name, "must be a list of properties");
    }

    if (value->size() > kMaxProperties) {
        reader.fail(name, "holds more than " + std::to_string(kMaxProperties) + " properties");
    }

    std::vector<Property> parsed;
    std::set<std::string, std::less<>> names;
    for (const core::Json& entry : *value) {
        Property property = readProperty(reader, name, entry);
        if (!names.insert(property.name).second) {
            reader.fail(name, "names the property \"" + property.name + "\" more than once");
        }

        parsed.push_back(std::move(property));
    }

    properties = std::make_shared<const std::vector<Property>>(std::move(parsed));
}

Inspector::Property Inspector::readProperty(const PropertyReader& reader, std::string_view name, const core::Json& entry) {
    if (!entry.is_object() || !entry.contains("name") || !entry.at("name").is_string() || entry.at("name").get_ref<const std::string&>().empty()) {
        reader.fail(name, "must hold objects with a non-empty string name");
    }

    core::JsonValidator::requireKnownKeys(entry, {"name", "type", "label", "group", "hint", "readOnly", "min", "max", "step", "unit", "choices"}, "\"inspector.properties\"");
    Property property{.name = entry.at("name").get<std::string>()};
    if (property.name.starts_with('#')) {
        reader.fail(name, "names the property \"" + property.name + "\", but names that start with \"#\" belong to the engine");
    }

    const auto type = entry.find("type");
    if (type == entry.end() || !type->is_string() || type->get_ref<const std::string&>().empty()) {
        reader.fail(name, "gives the property \"" + property.name + "\" no type, such as \"number\" or \"color\"");
    }

    property.type = type->get<std::string>();
    const std::string context = reader.getQualifiedName(name);
    property.label = entry.contains("label") ? TextValue::fromJson(entry.at("label"), context) : TextValue{.literal = property.name};
    if (const auto group = entry.find("group"); group != entry.end()) {
        property.group = TextValue::fromJson(*group, context);
    }

    if (const auto hint = entry.find("hint"); hint != entry.end()) {
        property.hint = TextValue::fromJson(*hint, context);
    }

    if (const auto readOnly = entry.find("readOnly"); readOnly != entry.end()) {
        if (!readOnly->is_boolean()) {
            reader.fail(name, "gives the property \"" + property.name + "\" a \"readOnly\" that is not a boolean");
        }

        property.readOnly = readOnly->get<bool>();
    }

    // A range needs both ends, and its step is optional.
    const bool ranged = entry.contains("min") || entry.contains("max");
    if (ranged) {
        if (!entry.contains("min") || !entry.contains("max")) {
            reader.fail(name, "gives the property \"" + property.name + "\" one end of a range, so give it both \"min\" and \"max\"");
        }

        const core::TypeDescriptor::Range range{.min = readNumber(reader, name, entry, property.name, "min"), .max = readNumber(reader, name, entry, property.name, "max"), .step = readNumber(reader, name, entry, property.name, "step")};
        if (range.min > range.max || range.step < 0.0) {
            reader.fail(name, "gives the property \"" + property.name + "\" a range whose \"min\" is above its \"max\" or whose \"step\" is negative");
        }

        property.range = range;
    }

    if (const auto unit = entry.find("unit"); unit != entry.end()) {
        if (!unit->is_string()) {
            reader.fail(name, "gives the property \"" + property.name + "\" a unit that is not a string");
        }

        property.unit = unit->get<std::string>();
    }

    if (const auto choices = entry.find("choices"); choices != entry.end()) {
        if (!PropertyReader::isList(*choices) || !std::ranges::all_of(*choices, &core::Json::is_string)) {
            reader.fail(name, "gives the property \"" + property.name + "\" choices that are not a list of strings");
        }

        for (const core::Json& choice : *choices) {
            property.choices.push_back(choice.get<std::string>());
        }
    }

    if (property.type == PropertyEditors::kChoice && property.choices.empty()) {
        reader.fail(name, "gives the property \"" + property.name + "\" of the type \"choice\" no \"choices\"");
    }

    return property;
}

// A missing number of a range is 0, which only the step may be.
double Inspector::readNumber(const PropertyReader& reader, std::string_view name, const core::Json& entry, const std::string& property, std::string_view entryKey) {
    const auto found = entry.find(entryKey);
    if (found == entry.end()) {
        return 0.0;
    }

    if (!found->is_number()) {
        reader.fail(name, "gives the property \"" + property + "\" a \"" + std::string(entryKey) + "\" that is not a number");
    }

    return found->get<double>();
}

core::Json Inspector::writeProperties(std::string_view) const {
    core::Json list = core::Json::array();
    for (const Property& property : *properties) {
        core::Json entry{{"name", property.name}, {"type", property.type}, {"label", PropertyWriter::toJson(property.label)}, {"readOnly", property.readOnly}};
        if (!property.group.isEmpty()) {
            entry["group"] = PropertyWriter::toJson(property.group);
        }

        if (!property.hint.isEmpty()) {
            entry["hint"] = PropertyWriter::toJson(property.hint);
        }

        if (property.range) {
            entry["min"] = property.range->min;
            entry["max"] = property.range->max;
            entry["step"] = property.range->step;
        }

        if (!property.unit.empty()) {
            entry["unit"] = property.unit;
        }

        if (!property.choices.empty()) {
            entry["choices"] = property.choices;
        }

        list.push_back(std::move(entry));
    }

    return list;
}

void Inspector::readValues(PropertyReader& reader, std::string_view name, Invalidation what) {
    const core::Json* value = reader.take(name, what);
    if (value == nullptr) {
        return;
    }

    if (!value->is_object()) {
        reader.fail(name, "must map the names of properties to their values");
    }

    values = *value;
}

core::Json Inspector::writeValues(std::string_view) const {
    return values;
}

// Every value must be one that the type of its property takes, which a change of either property checks, and new properties start a new history.
void Inspector::completeProperties(const PropertyReader& reader) {
    Collection::completeProperties(reader);
    if (reader.has("properties")) {
        history.clear();
    }

    if (reader.has("labelWidth")) {
        typesStale = true;
    }

    if (!reader.has("properties") && !reader.has("values")) {
        return;
    }

    rowsStale = true;
    drafts.clear();
    for (const Property& property : *properties) {
        const auto found = values.find(property.name);
        if (found != values.end() && !EditorValue::read(*found, property.type)) {
            reader.fail("values", "gives the property \"" + property.name + "\" a value that its type \"" + property.type + "\" does not take");
        }
    }
}

// The types of the rows come from the editors, so a new inspector makes them before the collection builds its table of types, and one that shows its rows changes both together in its next frame.
void Inspector::compile(const ComponentRegistry& components) {
    editors = &components.getPropertyEditors();
    if (getSource() == nullptr) {
        followEditors();
    }

    Collection::compile(components);
}

// The rows follow the properties, their values and the editors before the collection binds its cells.
void Inspector::prepare(Context& context) {
    followEditors();
    if (rowsStale) {
        rowsStale = false;
        refreshRows();
    }

    Collection::prepare(context);
}

void Inspector::followEditors() {
    const std::uint64_t revision = editors->getRevision();
    if (revision != editorRevision) {
        editorRevision = revision;
        typesStale = true;
        rowsStale = true;
    }

    if (typesStale) {
        typesStale = false;
        refreshTypes();
    }
}

// Every row holds its label in a column as wide as `labelWidth`, whose tooltip is the hint of the property, then its editor, which the row turns off for a read-only property, and then its unit.
void Inspector::refreshTypes() {
    core::Json rowTypes = core::Json::object();
    rowTypes[std::string(kGroupType)] = {{"template", {{"kind", "haylen.sectionTitle"}, {"bind", {{"text", "label"}}}}}, {"interactive", false}};

    // clang-format off
    editors->forEach([&](std::string_view cellType, const core::Json& cell) {
        const core::Json label{{"kind", "haylen.label"}, {"width", labelWidth}, {"wrap", false}, {"bind", {{"text", "label"}, {"tooltip", "hint"}}}};
        const core::Json editor{{"kind", "haylen.row"}, {"gap", 0}, {"grow", 1}, {"bind", {{"enabled", "editable"}}}, {"children", core::Json::array({cell})}};
        const core::Json unit{{"kind", "haylen.label"}, {"wrap", false}, {"bind", {{"text", "unit"}, {"visible", "hasUnit"}}}};
        const core::Json row{{"kind", "haylen.row"}, {"style", {{"padding", {"space.small", "space.medium"}}}}, {"children", {label, editor, unit}}};
        rowTypes[std::string(cellType)] = {{"template", row}, {"interactive", false}};
    });
    // clang-format on

    setTypes(std::move(rowTypes));
}

// A group row stands before the first property of each group that differs from the group before it, and takes its id from that property, so a group that comes back further down takes a row of its own.
void Inspector::refreshRows() {
    const std::shared_ptr<const std::vector<Property>> listed = properties;
    std::vector<CollectionItems::Item> rows;
    std::string_view lastGroup;
    for (const Property& property : *listed) {
        const std::string_view group = property.group.literal.empty() ? std::string_view(property.group.key) : std::string_view(property.group.literal);
        if (!property.group.isEmpty() && group != lastGroup) {
            rows.push_back({.id = std::string(kGroupPrefix) + property.name, .type = std::string(kGroupType), .fields = {{"label", PropertyWriter::toJson(property.group)}}});
        }

        lastGroup = group;
        const PropertyEditors::Field field = getField(property);
        const core::Variant value = getValue(property);
        const PropertyEditors::Found found = editors->find(field, value);
        core::Json fields = core::Json::object();
        found.editor->show(field, value, fields);
        showDrafts(property, fields);
        fields["label"] = PropertyWriter::toJson(property.label);
        fields["hint"] = PropertyWriter::toJson(property.hint);
        fields["unit"] = property.unit;
        fields["hasUnit"] = !property.unit.empty();
        fields["editable"] = !property.readOnly;
        rows.push_back({.id = property.name, .type = std::string(found.cellType), .fields = std::move(fields)});
    }

    shownRows->assign(std::move(rows));
    if (getSource() != shownRows) {
        showItems(shownRows);
    }
}

PropertyEditors::Field Inspector::getField(const Property& property) {
    return {.name = property.name, .type = property.type, .readOnly = property.readOnly, .range = property.range, .unit = property.unit, .choices = property.choices, .property = nullptr};
}

// A property without a value shows null, which the editor of JSON text shows.
core::Variant Inspector::getValue(const Property& property) const {
    const auto found = values.find(property.name);
    if (found == values.end()) {
        return {};
    }

    return EditorValue::read(*found, property.type).value_or(core::Variant());
}

const Inspector::Property* Inspector::findProperty(const std::vector<Property>& list, std::string_view name) {
    const auto found = std::ranges::find(list, name, &Property::name);
    return found == list.end() ? nullptr : &*found;
}

void Inspector::noteChange(std::size_t index, std::string_view field, const core::Json& value) {
    changes.push_back({.item = std::string(shownRows->getId(index)), .field = std::string(field), .value = value});
}

std::string_view Inspector::getCellLabel(Context& context, std::string_view item) const {
    const Property* property = findProperty(*properties, item);
    return property != nullptr ? context.getText(property->label) : std::string_view();
}

void Inspector::render(Context& context, const math::Rect2D& bounds) {
    now = context.getTime();
    Collection::render(context, bounds);
    applyChanges(context.getTheme());

    for (Pending& event : std::exchange(pending, {})) {
        context.emit(*this, Edited{.property = std::move(event.property), .action = std::move(event.action), .canUndo = history.canUndo(), .canRedo = history.canRedo()});
    }

    if (rowsStale) {
        context.requestFrame();
    }
}

// The editor of a property reads the change into a value. A text that is no value yet, such as a color that the person still types, stays in its field with the reason, and any other change that makes no value shows the value as it was again. So the app only ever hears of values that it can use.
void Inspector::applyChanges(const Theme& theme) {
    for (Change& change : std::exchange(changes, {})) {
        const std::shared_ptr<const std::vector<Property>> listed = properties;
        const Property* property = findProperty(*listed, change.item);
        if (property == nullptr || property->readOnly) {
            continue;
        }

        const PropertyEditors::Field field = getField(*property);
        const core::Variant current = getValue(*property);
        const PropertyEditors::Found found = editors->find(field, current);
        std::optional<core::Variant> next;
        rowsStale = std::erase_if(drafts, [&change](const Draft& draft) { return draft.property == change.item && draft.field == change.field; }) > 0 || rowsStale;
        try {
            next = found.editor->read(field, current, change.field, change.value);
            StyleValues::require(field, *next, theme);
        } catch (const UnfinishedValue& unfinished) {
            drafts.push_back({.property = std::move(change.item), .field = std::move(change.field), .text = std::move(change.value), .problem = unfinished.what()});
            rowsStale = true;
            continue;
        } catch (const std::invalid_argument&) {
            rowsStale = true;
            continue;
        }

        if (*next == current) {
            continue;
        }

        history.push(std::make_unique<ValueEdit>(*this, property->name, current, std::move(*next), now));
        pending.push_back({.property = property->name, .action = "edit"});
    }
}

void Inspector::showDrafts(const Property& property, core::Json& fields) const {
    for (const Draft& draft : drafts) {
        if (draft.property == property.name) {
            const std::string problem = UnfinishedValue::getProblemField(draft.field);
            fields[draft.field] = draft.text;
            fields[problem] = draft.problem;
            fields[problem + "Shown"] = true;
        }
    }
}

void Inspector::dropDrafts(std::string_view property) noexcept {
    std::erase_if(drafts, [property](const Draft& draft) { return draft.property == property; });
}

// A value that a tool or the person gives a property becomes its value in `values` and shows in its row from the next frame.
void Inspector::store(const std::string& property, const core::Variant& value) {
    dropDrafts(property);
    values[property] = core::VariantJson::toJson(value);
    lastStored = property;
    rowsStale = true;
}

void Inspector::command(Context& context, std::string_view name, const core::Json& arguments) {
    if (name != "undo" && name != "redo") {
        Collection::command(context, name, arguments);
        return;
    }

    if (!arguments.is_null() && !(arguments.is_object() && arguments.empty())) {
        throw std::invalid_argument("The \"" + std::string(name) + "\" command of an \"inspector\" takes no arguments.");
    }

    travel(name == "undo");
}

// Each step reports the property it changed once the inspector draws again.
void Inspector::travel(bool undo) {
    lastStored.clear();
    const bool moved = undo ? history.undo() : history.redo();
    if (moved) {
        pending.push_back({.property = std::move(lastStored), .action = undo ? "undo" : "redo"});
    }
}

} // namespace haylen::ui
