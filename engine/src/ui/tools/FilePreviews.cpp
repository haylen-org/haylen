#include "haylen/ui/tools/FilePreviews.hpp"

#include <stdexcept>
#include <utility>

#include "haylen/assets/Manager.hpp"

namespace haylen::ui {

// The views of the engine last as long as the previews, so they need no owner.
FilePreviews::FilePreviews(const assets::Manager& manager) : assets(manager) {
    views.add("texture", {.kind = "haylen.imageView", .property = "image"}, {});
    views.add("vectorImage", {.kind = "haylen.imageView", .property = "image"}, {});
    views.add("sound", {.kind = "haylen.soundView", .property = "sound"}, {});
    views.add("video", {.kind = "haylen.videoView", .property = "video"}, {});
}

core::Connection FilePreviews::add(std::string type, View view, core::Lifetime owner) {
    if (type.empty() || view.kind.empty() || view.property.empty()) {
        throw std::invalid_argument("A view of file previews needs the asset type of its files, the kind of its node and the property of the kind that takes the file.");
    }

    return views.add(std::move(type), std::move(view), std::move(owner));
}

std::string FilePreviews::getType(std::string_view path) const {
    return assets.findTypeForPath(path);
}

const FilePreviews::View* FilePreviews::find(std::string_view type) const {
    return views.find(type);
}

} // namespace haylen::ui
