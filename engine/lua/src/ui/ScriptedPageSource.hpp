#pragma once

#include <cstddef>
#include <cstdint>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include <lua.hpp>

#include "haylen/core/Failure.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/ui/CollectionSource.hpp"

namespace haylen::ui {
class Collection;
}

namespace haylen::ui {
class Gui;
}

namespace haylen::lua::ui {
// A number of items that a Lua loader gives in pages, for `collection:setPages`. The loader runs once per page the collection asks for, before the GUIs draw, and returns the list of the page or a promise of it. A page whose promise rejects reports the failure and loads again after a pause that doubles with each failure in a row, while the view still needs it. The GUI keeps the loader and the lists of the pages, at most `maxPages` of them, which drops the pages farthest from the view, and an item of a page that has not arrived has no id, so the collection shows its placeholder type.
class ScriptedPageSource final : public haylen::ui::CollectionSource, public std::enable_shared_from_this<ScriptedPageSource> {
  public:
    // The most items that the pages of a collection count, since the collection keeps the type and the selection of each.
    static constexpr std::int64_t kMaxCount = std::int64_t{1} << 24;

    struct Options {
        std::size_t count = 0;
        std::size_t pageSize = 50;
        std::size_t maxPages = 16;
    };

    ScriptedPageSource(lua_State* L, const haylen::ui::Gui& owner, haylen::ui::Collection& shown);

    // Takes new options, keeping the pages that still fit when the page size stays.
    void configure(const Options& value);

    // Stores the list a loader gave for a page, unless the page was dropped or loaded again meanwhile.
    void store(lua_State* L, std::size_t page, std::uint64_t ticket, int list);

    void pushItem(lua_State* L, std::size_t index) const;

    [[nodiscard]] std::size_t getCount() const override {
        return options.count;
    }
    [[nodiscard]] std::string_view getId(std::size_t index) const override;
    [[nodiscard]] std::string_view getType(std::size_t index) const override;
    void readValue(std::size_t index, std::string_view field, haylen::core::Json& value) const override;
    void setValue(std::size_t index, std::string_view field, const haylen::core::Json& value) override;
    void request(std::size_t first, std::size_t count) override;

  private:
    struct Page {
        std::vector<std::string> ids;
        std::vector<std::string> types;
        std::uint64_t ticket = 0;
        bool loaded = false;

        // How many loads failed in a row, and the time of the frames from which the page loads again after the last one.
        int failures = 0;
        std::optional<double> retryAt{};
    };

    // The seconds before a page that failed loads again, first and at most.
    static constexpr double kFirstPause = 1.0;
    static constexpr double kLongestPause = 30.0;

    static constexpr const char* kRequestType = "haylen.UiPageRequest";

    // A page a promise still brings: the source, which may be gone by then, the page and the ticket of the load.
    struct Request {
        std::weak_ptr<ScriptedPageSource> source;
        std::size_t page = 0;
        std::uint64_t ticket = 0;
    };

    static int awaitPage(lua_State* L);
    static int finishPage(lua_State* L, int status, lua_KContext context);
    static int collectRequest(lua_State* L);

    [[nodiscard]] static std::size_t getPageLength(std::size_t page, const Options& paging) noexcept;
    [[nodiscard]] std::size_t getPageLength(std::size_t page) const noexcept;

    // Returns how many pages lie between a page and the range of pages the view needs, zero inside it.
    [[nodiscard]] std::size_t getDistance(std::size_t page) const noexcept;
    [[nodiscard]] const Page* findLoaded(std::size_t index) const;
    [[nodiscard]] bool isDue(const Page& page) const;
    void load(std::size_t page);
    void dropPending(std::size_t page, std::uint64_t ticket);
    [[nodiscard]] static haylen::core::Failure readFailure(lua_State* L, int index);
    void fail(std::size_t page, std::uint64_t ticket, const haylen::core::Failure& failure);
    void dropFarthest();
    void drop(std::size_t page);

    lua_State* state;
    const haylen::ui::Gui& gui;
    haylen::ui::Collection& collection;
    Options options;
    std::map<std::size_t, Page> pages;
    std::uint64_t nextTicket = 1;
    haylen::core::LifetimeSource lifetime;

    // The pages the view asked for last, which stay while the farthest ones go.
    std::size_t neededFirst = 0;
    std::size_t neededLast = 0;
};

} // namespace haylen::lua::ui
