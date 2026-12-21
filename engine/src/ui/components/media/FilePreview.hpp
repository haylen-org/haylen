#pragma once

#include <cstddef>
#include <string>

#include "haylen/core/Json.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/Component.hpp"
#include "haylen/ui/KindBuilder.hpp"
#include "haylen/ui/editing/TextValue.hpp"
#include "haylen/ui/layout/Constraints.hpp"

namespace haylen::ui {

class FilePreviews;

// Shows a file of the package with the view of its asset type, such as the image view for a picture, the sound view for a sound and the video view for a video, so a file browser previews whatever file the person taps. The views come from the file previews of the component registry, where plugins add views of their own types, and a file of a type without a view shows its name and the text that says so. The node takes the size of its view.
class FilePreview final : public Component {
  public:
    static void describe(KindBuilder<FilePreview>& builder);

    [[nodiscard]] std::size_t getChildLimit() const noexcept override {
        return 1;
    }
    [[nodiscard]] bool isComposite() const noexcept override {
        return true;
    }
    void compile(const ComponentRegistry& components) override;
    [[nodiscard]] core::Json makeChildren() override;

  protected:
    [[nodiscard]] math::Vec2 measureContent(LayoutContext& layout, const Constraints& constraints) override;
    void arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) override;
    void render(Context& context, const math::Rect2D& bounds) override;

  private:
    [[nodiscard]] core::Json makeFallback() const;
    [[nodiscard]] static core::Json toJson(const TextValue& text);

    std::string file;
    TextValue noPreviewText{.literal = "This file has no preview."};

    const FilePreviews* previews = nullptr;
};

} // namespace haylen::ui
