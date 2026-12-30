#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Json.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionItems.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/Theme.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/tools/PropertyEditors.hpp"
#include "ui/tools/UndoStack.hpp"

namespace haylen::ui {

// The properties of an object in rows of a label and an editor, on the core of a collection, such as the panel of an editor that shows the values of what the person selected. The app describes each property in `properties`, with its type, its group, a hint that its label shows as a tooltip, whether it is read-only and its range, unit or choices, and gives the values in `values`. Each row shows its value with the editor that `PropertyEditors` finds for its property or its type, so plugins and apps show their own values with their own editors. An edit changes `values` at once and reports `edit`, and the edits of one property that follow each other quickly, such as the steps of a drag of a slider, merge into one step that the commands `undo` and `redo` take back and apply again.
class Inspector final : public Collection {
  public:
    // The property whose value changed, by the person (`edit`) or by the commands `undo` and `redo`, and whether there is an edit to take back or to apply again. The app reads the new value from `values`.
    struct Edited {
        static constexpr std::string_view kName = "edit";

        std::string property;
        std::string action;
        bool canUndo = false;
        bool canRedo = false;

        static void describe(core::TypeBuilder<Edited>& type) {
            type.name("InspectorEdited").category(core::TypeDescriptor::Category::Event).field<&Edited::property>("property").field<&Edited::action>("action").field<&Edited::canUndo>("canUndo").field<&Edited::canRedo>("canRedo");
        }
    };

    static constexpr std::size_t kMaxProperties = 1000;

    // The time within which the edits of one property merge into one step of undo, in seconds.
    static constexpr double kMergeSeconds = 0.5;

    Inspector();
    ~Inspector() override;

    static void describe(KindBuilder<Inspector>& builder);

    // The commands `undo` and `redo` take back the last edit and apply again the last edit that undo took back.
    void command(Context& context, std::string_view name, const core::Json& arguments) override;

  protected:
    [[nodiscard]] bool makesItems() const noexcept override {
        return true;
    }

    void compile(const ComponentRegistry& components) override;
    void completeProperties(const PropertyReader& reader) override;
    void prepare(Context& context) override;
    void render(Context& context, const math::Rect2D& bounds) override;

    // The editors of a row take the label of its property, which the row shows beside them.
    [[nodiscard]] std::string_view getCellLabel(Context& context, std::string_view item) const override;

  private:
    class Rows;
    class ValueEdit;

    // A property as the app describes it, with the storage that the field of its editor views.
    struct Property {
        std::string name;
        std::string type{};
        TextValue label{};
        TextValue group{};
        TextValue hint{};
        bool readOnly = false;
        std::optional<core::TypeDescriptor::Range> range{};
        std::string unit{};
        std::vector<std::string> choices{};
    };

    // A change that the person made in the editor of a row, which the inspector reads once the collection drew.
    struct Change {
        std::string item;
        std::string field;
        core::Json value;
    };

    // A text that the person wrote in the editor of a property and that is no value yet, which its field keeps with the sentence that says what it takes.
    struct Draft {
        std::string property;
        std::string field;
        core::Json text;
        std::string problem;
    };

    // An event that waits for the next frame of the inspector, since edits apply while nothing can emit.
    struct Pending {
        std::string property;
        std::string action;
    };

    // The type of the rows that name a group, and the start of their ids, which no property takes since the ids that start with `#` belong to the engine.
    static constexpr std::string_view kGroupType = "group";
    static constexpr std::string_view kGroupPrefix = "#group/";

    void readProperties(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeProperties(std::string_view name) const;
    void readValues(PropertyReader& reader, std::string_view name, Invalidation what);
    [[nodiscard]] core::Json writeValues(std::string_view name) const;

    [[nodiscard]] static Property readProperty(const PropertyReader& reader, std::string_view name, const core::Json& entry);
    [[nodiscard]] static double readNumber(const PropertyReader& reader, std::string_view name, const core::Json& entry, const std::string& property, std::string_view entryKey);
    [[nodiscard]] static PropertyEditors::Field getField(const Property& property);
    [[nodiscard]] core::Variant getValue(const Property& property) const;
    [[nodiscard]] static const Property* findProperty(const std::vector<Property>& list, std::string_view name);

    // Makes the types of the rows again once the editors or the width of the labels changed.
    void followEditors();

    // Builds the type of the group rows and one type of row for every editor, around the template of the editor.
    void refreshTypes();
    void refreshRows();

    void noteChange(std::size_t index, std::string_view field, const core::Json& value);
    void applyChanges(const Theme& theme);

    // Shows the drafts of a property over the fields of its value.
    void showDrafts(const Property& property, core::Json& fields) const;
    void dropDrafts(std::string_view property) noexcept;
    void store(const std::string& property, const core::Variant& value);
    void travel(bool undo);

    // The editors of apps run while the inspector walks its properties, so each walk holds the list it began with.
    std::shared_ptr<const std::vector<Property>> properties = std::make_shared<const std::vector<Property>>();
    core::Json values = core::Json::object();
    float labelWidth = 160.0F;

    const PropertyEditors* editors = nullptr;
    std::uint64_t editorRevision = 0;
    bool typesStale = true;
    bool rowsStale = true;

    std::shared_ptr<Rows> shownRows;
    UndoStack history;
    std::vector<Change> changes;
    std::vector<Draft> drafts;
    std::vector<Pending> pending;
    double now = 0.0;

    // The property that the last edit, undo or redo stored a value of.
    std::string lastStored;
};

} // namespace haylen::ui
