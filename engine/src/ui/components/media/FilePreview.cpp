#include "ui/components/media/FilePreview.hpp"

#include <string_view>

#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"

namespace haylen::ui {

void FilePreview::describe(KindBuilder<FilePreview>& builder) {
    const core::TypeDescriptor::Flags inspected{.inspect = true};
    builder.name("FilePreview");
    builder.property<&FilePreview::file>("file", {.invalidation = Invalidation::kLayout, .flags = inspected});
    builder.property<&FilePreview::noPreviewText>("noPreviewText", {.invalidation = Invalidation::kLayout});
}

void FilePreview::compile(const ComponentRegistry& components) {
    previews = &components.getFilePreviews();
}

// The view of the type of the file takes the file in its property, and a file without a type or without a view of its type shows the fallback.
core::Json FilePreview::makeChildren() {
    if (file.empty()) {
        return core::Json::array();
    }

    const FilePreviews::View* view = previews->find(previews->getType(file));
    if (view == nullptr) {
        return core::Json::array({makeFallback()});
    }

    return core::Json::array({core::Json{{"kind", view->kind}, {view->property, file}}});
}

core::Json FilePreview::makeFallback() const {
    const std::string_view path = file;
    const std::string_view name = path.substr(path.find_last_of('/') + 1);
    core::Json title{{"kind", "label"}, {"text", name}, {"font", "heading"}, {"textAlign", "center"}};
    core::Json caption{{"kind", "label"}, {"text", toJson(noPreviewText)}, {"font", "caption"}, {"textAlign", "center"}, {"wrap", true}};
    return core::Json{{"kind", "column"}, {"justify", "center"}, {"alignItems", "center"}, {"children", core::Json::array({std::move(title), std::move(caption)})}};
}

core::Json FilePreview::toJson(const TextValue& text) {
    if (text.key.empty()) {
        return text.literal;
    }

    return core::Json{{"key", text.key}, {"args", text.arguments}};
}

math::Vec2 FilePreview::measureContent(LayoutContext& layout, const Constraints& constraints) {
    math::Vec2 size;
    for (Component* child : getLayoutChildren()) {
        size = child->measure(layout, constraints);
    }

    return size;
}

void FilePreview::arrangeContent(LayoutContext& layout, const math::Rect2D& bounds) {
    for (Component* child : getLayoutChildren()) {
        child->arrange(layout, bounds);
    }
}

void FilePreview::render(Context& context, const math::Rect2D&) {
    drawChildren(context);
}

} // namespace haylen::ui
