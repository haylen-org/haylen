#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "haylen/core/Connection.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/NamedStack.hpp"
#include "haylen/ui/Theme.hpp"

namespace haylen::ui {

// The theme files that the assets loaded, each with the connection of the theme that it added. A file that loaded as an asset keeps its theme, and a file that `hold` held answers its name only while something holds it.
class ThemeFiles final {
  public:
    using Shared = std::shared_ptr<const Theme>;

    // Notes the theme that an asset added, or added again after its file changed, in place of the one before it.
    void add(const Shared& asset, core::Connection added);

    // Holds the theme of an asset until the owner ends or the connection is disconnected. An owner holds a file once, so an app that loads it again and again never piles its holds up.
    core::Connection hold(const Shared& asset, core::Lifetime lifetime);

    // Lets the themes that nothing holds anymore stop answering, and those that something holds again answer.
    void follow();
    void clear() noexcept;

  private:
    struct File {
        std::string key;
        std::weak_ptr<const Theme> asset;
        core::Connection added;
        bool held = false;
    };

    [[nodiscard]] File* find(const Shared& asset) noexcept;

    std::vector<File> files;
    core::NamedStack<Shared> holds;
    std::uint64_t followed = 0;
    std::uint64_t nextKey = 1;
};

} // namespace haylen::ui
