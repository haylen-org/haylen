#include "ui/ScriptedPageSource.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <new>
#include <stdexcept>
#include <string_view>
#include <tuple>
#include <utility>

#include "haylen/core/Engine.hpp"
#include "haylen/core/Frames.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/JsonConverter.hpp"
#include "haylen/lua/Promise.hpp"
#include "haylen/lua/Runtime.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/ui/Collection.hpp"
#include "haylen/ui/CollectionDiff.hpp"
#include "runtime/Task.hpp"
#include "toolkit/StackScope.hpp"
#include "ui/CollectionBinding.hpp"

namespace haylen::lua::ui {

ScriptedPageSource::ScriptedPageSource(lua_State* L, const haylen::ui::Gui& owner, haylen::ui::Collection& shown) : state(lua::Runtime::getMainThread(L)), gui(owner), collection(shown) {}

// Pages keep their place while the page size stays, and a page whose length the new count changes loads again. The pages go before the count changes, so the collection hears of them while it still has their items.
void ScriptedPageSource::configure(const Options& value) {
    std::vector<std::size_t> dropped;
    for (const auto& [page, kept] : pages) {
        if (value.pageSize != options.pageSize || getPageLength(page, value) != getPageLength(page, options)) {
            dropped.push_back(page);
        }
    }

    for (const std::size_t page : dropped) {
        drop(page);
    }

    const std::size_t before = options.count;
    options = value;
    std::vector<std::size_t> previous(options.count);
    for (std::size_t index = 0; index < previous.size(); ++index) {
        previous[index] = index < before ? index : Change::kNew;
    }

    changed.emit({.kind = Change::Kind::Replaced, .index = 0, .count = options.count, .target = 0, .previous = previous});
}

std::size_t ScriptedPageSource::getPageLength(std::size_t page, const Options& paging) noexcept {
    const std::size_t first = page * paging.pageSize;
    return first >= paging.count ? 0 : std::min(paging.pageSize, paging.count - first);
}

std::size_t ScriptedPageSource::getPageLength(std::size_t page) const noexcept {
    return getPageLength(page, options);
}

std::size_t ScriptedPageSource::getDistance(std::size_t page) const noexcept {
    if (page < neededFirst) {
        return neededFirst - page;
    }

    return page > neededLast ? page - neededLast : 0;
}

const ScriptedPageSource::Page* ScriptedPageSource::findLoaded(std::size_t index) const {
    const auto found = pages.find(index / options.pageSize);
    return found != pages.end() && found->second.loaded ? &found->second : nullptr;
}

std::string_view ScriptedPageSource::getId(std::size_t index) const {
    const Page* page = findLoaded(index);
    return page != nullptr ? std::string_view(page->ids[index % options.pageSize]) : std::string_view();
}

std::string_view ScriptedPageSource::getType(std::size_t index) const {
    const Page* page = findLoaded(index);
    return page != nullptr ? std::string_view(page->types[index % options.pageSize]) : std::string_view();
}

// Pages of the range that are neither loaded nor loading load now, and the pages farthest from the range go once more pages than `maxPages` are kept.
void ScriptedPageSource::request(std::size_t first, std::size_t count) {
    if (count == 0 || first >= options.count) {
        return;
    }

    neededFirst = first / options.pageSize;
    neededLast = (std::min(first + count, options.count) - 1) / options.pageSize;
    for (std::size_t page = neededFirst; page <= neededLast; ++page) {
        const auto found = pages.find(page);
        if (found == pages.end() || isDue(found->second)) {
            load(page);
        }
    }

    dropFarthest();
}

// The loader returns the list of the page, which stores at once, or a promise of it, which a task awaits before it stores the list.
void ScriptedPageSource::load(std::size_t page) {
    const std::uint64_t ticket = nextTicket++;
    pages[page] = Page{.ids = {}, .types = {}, .ticket = ticket, .failures = pages[page].failures};

    lua_State* L = state;
    const lua::StackScope scope(L);
    CollectionBinding::pushValue(L, gui, collection, "load");
    lua_pushinteger(L, static_cast<lua_Integer>(page * options.pageSize + 1));
    lua_pushinteger(L, static_cast<lua_Integer>(getPageLength(page)));
    try {
        lua::Runtime::protectedCall(L, 2, 1);
        if (lua_istable(L, -1)) {
            store(L, page, ticket, -1);
            return;
        }

        if (!lua::Promise::isPromise(L, -1)) {
            throw std::invalid_argument("The page loader of the collection \"" + collection.getId() + "\" must return a list of items or a promise of one.");
        }
    } catch (...) {
        dropPending(page, ticket);
        throw;
    }

    // The task runs a closure over the request, which awaits the promise and stores the page while the source is still there.
    const int promise = lua_gettop(L);
    new (lua_newuserdatauv(L, sizeof(Request), 0)) Request{.source = weak_from_this(), .page = page, .ticket = ticket};
    if (lua::Userdata::newMetatable(L, kRequestType)) {
        lua_pushcfunction(L, &collectRequest);
        lua_setfield(L, -2, "__gc");
    }

    lua_setmetatable(L, -2);
    lua_pushcclosure(L, &awaitPage, 1);
    lua_pushvalue(L, promise);

    lua_State* main = state;

    // clang-format off
    lua::Task::start(L, lua_gettop(L) - 1, 1, 0, [main](lua_State*, const std::optional<haylen::core::AppError>& error) {
        if (error) {
            lua::Runtime::reportError(main, *error);
        }
    });
    // clang-format on
}

int ScriptedPageSource::awaitPage(lua_State* L) {
    lua_getfield(L, 1, "await");
    lua_pushvalue(L, 1);
    lua_callk(L, 1, 3, 0, &finishPage);
    return finishPage(L, LUA_OK, 0);
}

// The promise answers with the list, or with nothing, the reason it failed and the failure with its code, where it has one. A server that does not answer is no mistake of the app, so the app goes on, while a list that does not fit its page stops it.
int ScriptedPageSource::finishPage(lua_State* L, int, lua_KContext) {
    // clang-format off
    return lua::Binding::guarded(L, [L] {
        const Request& request = *static_cast<const Request*>(lua_touserdata(L, lua_upvalueindex(1)));
        const std::shared_ptr<ScriptedPageSource> source = request.source.lock();
        if (!source) {
            return 0;
        }

        if (!lua_isnil(L, -2)) {
            const haylen::core::Failure failure = readFailure(L, lua_istable(L, -1) ? -1 : -2);
            source->fail(request.page, request.ticket, failure);
            return 0;
        }

        try {
            source->store(L, request.page, request.ticket, -3);
        } catch (...) {
            source->dropPending(request.page, request.ticket);
            throw;
        }

        return 0;
    });
    // clang-format on
}

// A reason in the shape of the failures of the API keeps its code, and any other value, such as the text of an error, is a failure without one of its own.
haylen::core::Failure ScriptedPageSource::readFailure(lua_State* L, int index) {
    const lua::StackScope scope(L);
    const int reason = lua_absindex(L, index);
    haylen::core::Failure failure{.code = std::string(haylen::core::Failure::kFailed), .message = luaL_tolstring(L, reason, nullptr), .data = {}};
    if (lua_istable(L, reason) && lua_getfield(L, reason, "code") == LUA_TSTRING) {
        failure.code = lua::Stack::read<std::string>(L, -1);
        if (lua_getfield(L, reason, "message") == LUA_TSTRING) {
            failure.message = lua::Stack::read<std::string>(L, -1);
        }
    }

    return failure;
}

void ScriptedPageSource::fail(std::size_t page, std::uint64_t ticket, const haylen::core::Failure& failure) {
    const auto found = pages.find(page);
    if (found == pages.end() || found->second.ticket != ticket || found->second.loaded) {
        return;
    }

    const std::size_t first = page * options.pageSize;
    const std::size_t length = getPageLength(page);
    haylen::core::Log::warning("The collection \"{}\" could not load its items {} to {}, and asks for them again while they are in view. {}", collection.getId(), first + 1, first + length, failure.message);
    failed.emit({.index = first, .count = length, .code = failure.code, .message = failure.message});

    const double pause = std::min(kFirstPause * std::exp2(found->second.failures++), kLongestPause);
    haylen::core::Frames& frames = lua::Runtime::getEngine(state).getFrames();
    found->second.retryAt = frames.getTime() + pause;
    frames.requestFrameAfter(lifetime.getLifetime(), pause);
}

// The source holds one request of a frame for all of its pages, so each page that still waits asks for its own moment again.
bool ScriptedPageSource::isDue(const Page& page) const {
    if (!page.retryAt) {
        return false;
    }

    haylen::core::Frames& frames = lua::Runtime::getEngine(state).getFrames();
    const double left = *page.retryAt - frames.getTime();
    if (left > 0.0) {
        frames.requestFrameAfter(lifetime.getLifetime(), left);
        return false;
    }

    return true;
}

// A page whose loader raised an error leaves the pages it keeps, so the next request of its items loads it again.
void ScriptedPageSource::dropPending(std::size_t page, std::uint64_t ticket) {
    const auto found = pages.find(page);
    if (found != pages.end() && found->second.ticket == ticket && !found->second.loaded) {
        pages.erase(found);
    }
}

int ScriptedPageSource::collectRequest(lua_State* L) {
    static_cast<Request*>(lua_touserdata(L, 1))->~Request();
    lua_pushnil(L);
    lua_setmetatable(L, 1);
    return 0;
}

void ScriptedPageSource::store(lua_State* L, std::size_t page, std::uint64_t ticket, int list) {
    const auto found = pages.find(page);
    if (found == pages.end() || found->second.ticket != ticket || found->second.loaded) {
        return;
    }

    const int table = lua_absindex(L, list);
    if (!lua_istable(L, table)) {
        throw std::invalid_argument("The page loader of the collection \"" + collection.getId() + "\" must return a list of items or a promise of one.");
    }

    const std::size_t length = getPageLength(page);
    if (lua_rawlen(L, table) != length) {
        throw std::invalid_argument("The page loader of the collection \"" + collection.getId() + "\" returned " + std::to_string(lua_rawlen(L, table)) + " items for a page of " + std::to_string(length) + ".");
    }

    Page loaded{.ids = std::vector<std::string>(length), .types = std::vector<std::string>(length), .ticket = ticket, .loaded = true};
    const std::size_t first = page * options.pageSize;
    for (std::size_t offset = 0; offset < length; ++offset) {
        lua_rawgeti(L, table, static_cast<lua_Integer>(offset + 1));
        std::tie(loaded.ids[offset], loaded.types[offset]) = CollectionBinding::readItem(L, -1, first + offset + 1, collection);
        lua_pop(L, 1);
    }

    std::vector<std::string_view> ids;
    for (const auto& [index, kept] : pages) {
        ids.insert(ids.end(), kept.ids.begin(), kept.ids.end());
    }

    ids.insert(ids.end(), loaded.ids.begin(), loaded.ids.end());
    haylen::ui::CollectionDiff::checkUnique(ids, collection.getId());

    CollectionBinding::setPage(L, gui, collection, page, table);
    found->second = std::move(loaded);
    changed.emit({.kind = Change::Kind::Changed, .index = first, .count = length});
    dropFarthest();
}

void ScriptedPageSource::drop(std::size_t page) {
    const auto found = pages.find(page);
    const bool loaded = found->second.loaded;
    pages.erase(found);
    CollectionBinding::setPage(state, gui, collection, page, 0);

    if (loaded) {
        changed.emit({.kind = Change::Kind::Changed, .index = page * options.pageSize, .count = getPageLength(page)});
    }
}

// The pages of the range the view needs stay, also when a page that arrives later is stored, and the others go from the farthest one while more than `maxPages` are kept.
void ScriptedPageSource::dropFarthest() {
    while (pages.size() > options.maxPages) {
        const auto farthest = std::ranges::max_element(pages, {}, [this](const auto& entry) { return getDistance(entry.first); });
        if (getDistance(farthest->first) == 0) {
            return;
        }

        drop(farthest->first);
    }
}

void ScriptedPageSource::pushItem(lua_State* L, std::size_t index) const {
    if (findLoaded(index) == nullptr) {
        lua_pushnil(L);
        return;
    }

    CollectionBinding::pushPage(L, gui, collection, index / options.pageSize);
    lua_rawgeti(L, -1, static_cast<lua_Integer>(index % options.pageSize + 1));
    lua_remove(L, -2);
}

// A string of the item goes into the string that the value holds, so the cells that bind item after item reuse their storage.
void ScriptedPageSource::readValue(std::size_t index, std::string_view field, haylen::core::Json& value) const {
    // clang-format off
    lua::Runtime::protectedRun(state, [&](lua_State* L) {
        pushItem(L, index);
        if (!lua_istable(L, -1)) {
            value = nullptr;
            return;
        }

        lua_pushlstring(L, field.data(), field.size());
        lua_rawget(L, -2);
        if (lua_type(L, -1) == LUA_TSTRING) {
            std::size_t length = 0;
            const char* text = lua_tolstring(L, -1, &length);
            storeText(value, std::string_view(text, length));
            return;
        }

        value = lua::JsonConverter::read(L, -1);
    });
    // clang-format on
}

void ScriptedPageSource::setValue(std::size_t index, std::string_view field, const haylen::core::Json& value) {
    // clang-format off
    lua::Runtime::protectedRun(state, [&](lua_State* L) {
        pushItem(L, index);
        if (lua_istable(L, -1)) {
            lua_pushlstring(L, field.data(), field.size());
            lua::JsonConverter::push(L, value);
            lua_rawset(L, -3);
        }
    });
    // clang-format on
}

} // namespace haylen::lua::ui
