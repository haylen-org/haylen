#pragma once

#include <span>
#include <vector>

#include "haylen/platform/TextInput.hpp"

namespace haylen::platform {

// Text input of the headless platform, which edits in a native field where its owner says so. It records what the UI publishes, so tests answer with edits and actions as a native field would.
class HeadlessTextInput final : public TextInput {
  public:
    explicit HeadlessTextInput(const bool& value) noexcept : native(value) {}

    [[nodiscard]] bool isNative() const noexcept override {
        return native;
    }
    void edit(const Field& field) override {
        published.push_back(field);
        editing = true;
    }
    void finish() override {
        editing = false;
    }
    void setVisibleFields(std::span<const Field> fields, float value) override {
        visibleFields.assign(fields.begin(), fields.end());
        tapSlop = value;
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
    [[nodiscard]] float getTapSlop() const noexcept {
        return tapSlop;
    }

  private:
    std::vector<Field> published;
    std::vector<Field> visibleFields;
    float tapSlop = 0.0F;
    const bool& native;
    bool editing = false;
};

} // namespace haylen::platform
