#pragma once

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"

namespace haylen::assets {
class Manager;
}

namespace haylen::ui {

// The views that a file preview shows a file of the package with, chosen by the asset type of the file: the image view for textures and vector images, the sound view for sounds and the video view for videos, and the views that plugins and apps add for their own types, such as a view of 3D models, which take precedence over the views added before them.
class FilePreviews final {
  public:
    // A kind of node that shows a file, and the property of the kind that takes the path of the file, such as the property `sound` of the kind `soundView`.
    struct View {
        std::string kind;
        std::string property;
    };

    explicit FilePreviews(const assets::Manager& manager);
    ~FilePreviews();

    FilePreviews(const FilePreviews&) = delete;
    FilePreviews& operator=(const FilePreviews&) = delete;

    // Shows the files of an asset type with a view until its owner ends or its connection disconnects. The file previews that a GUI builds or that change their file afterwards take it. Throws `std::invalid_argument` for an empty type, kind or property.
    core::Connection add(std::string type, View view, core::Lifetime owner);

    // Returns the asset type of a path by its extension, or an empty text for a path whose extension no asset type handles.
    [[nodiscard]] std::string getType(std::string_view path) const;

    // Returns the newest view of an asset type that lasts, or null for a type that no view shows.
    [[nodiscard]] const View* find(std::string_view type) const;

  private:
    class Entry;

    void prune() noexcept;

    const assets::Manager& assets;
    std::vector<std::shared_ptr<Entry>> entries;
};

} // namespace haylen::ui
