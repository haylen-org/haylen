#pragma once

#include <array>
#include <string_view>

struct lua_State;

namespace haylen::lua::ui {

// Adds the views that file previews show the files of an asset type with, through `ui.addFilePreview`, such as the view of a kind of a plugin for the files of its own asset type.
class FilePreviewBinding final {
  public:
    // Adds a view from `{type, kind, property[, owner]}` and returns its connection. The view ends with its owner, or with the default owner without one.
    static int add(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 4> kFields{"type", "kind", "property", "owner"};
};

} // namespace haylen::lua::ui
