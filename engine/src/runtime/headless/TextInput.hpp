#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <span>
#include <vector>

#include "haylen/math/Rect2D.hpp"
#include "haylen/platform/TextInput.hpp"

namespace haylen::platform::headless {

// Text input of the headless platform, which edits in a native field where its owner says so, and then also has the edit menu of a system. It records what the UI publishes, so tests answer with edits, actions and commands as a native field would.
class TextInput final : public platform::TextInput {
  public:
    // The edit menu that shows, with the field it edits, what it points at and its commands.
    struct EditMenu {
        std::uint64_t field = 0;
        math::Rect2D target{};
        std::vector<EditCommand> commands;
    };

    explicit TextInput(const bool& value) noexcept : native(value) {}

    [[nodiscard]] bool isNative() const noexcept override {
        return native;
    }
    [[nodiscard]] bool isOpenedAtEnd() const noexcept override {
        return openedAtEnd;
    }
    void setOpenedAtEnd(bool value) noexcept {
        openedAtEnd = value;
    }
    void edit(const Field& field) override {
        published.push_back(field);
        editing = true;
        fieldsAtEdit = visibleFields.size();
    }
    void finish() override {
        editing = false;
    }
    void setVisibleFields(std::span<const Field> fields, float value) override {
        visibleFields.assign(fields.begin(), fields.end());
        tapSlop = value;
    }
    void submitForm(std::uint64_t form) override {
        submittedForms.push_back(form);
    }
    void showEditMenu(std::uint64_t field, const math::Rect2D& target, std::span<const EditCommand> commands) override {
        if (!native) {
            platform::TextInput::showEditMenu(field, target, commands);
        }

        editMenu = EditMenu{.field = field, .target = target, .commands = {commands.begin(), commands.end()}};
    }
    void hideEditMenu() override {
        editMenu.reset();
    }

    [[nodiscard]] bool isEditing() const noexcept {
        return editing;
    }
    [[nodiscard]] const std::vector<Field>& getPublished() const noexcept {
        return published;
    }
    [[nodiscard]] const std::vector<Field>& getVisibleFields() const noexcept {
        return visibleFields;
    }

    // How many fields on the screen the platform knew when the last edit reached it, which a system that fills forms reads at that moment.
    [[nodiscard]] std::size_t getFieldsAtEdit() const noexcept {
        return fieldsAtEdit;
    }
    [[nodiscard]] float getTapSlop() const noexcept {
        return tapSlop;
    }
    [[nodiscard]] const std::vector<std::uint64_t>& getSubmittedForms() const noexcept {
        return submittedForms;
    }
    [[nodiscard]] const std::optional<EditMenu>& getEditMenu() const noexcept {
        return editMenu;
    }

  private:
    std::vector<Field> published;
    std::vector<Field> visibleFields;
    std::size_t fieldsAtEdit = 0;
    std::vector<std::uint64_t> submittedForms;
    std::optional<EditMenu> editMenu;
    float tapSlop = 0.0F;
    const bool& native;
    bool openedAtEnd = false;
    bool editing = false;
};

} // namespace haylen::platform::headless
