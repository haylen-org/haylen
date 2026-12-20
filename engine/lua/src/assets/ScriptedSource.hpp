#pragma once

#include <lua.hpp>

#include <memory>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/assets/Source.hpp"
#include "runtime/Owners.hpp"

namespace haylen::core {
class JobSystem;
}

namespace haylen::lua::assets {

// A source of assets that a Lua table is, with the function `isLocal(path)`, which answers on every load, and the function `acquire(paths, progress, done)`, which brings the assets and calls `progress` with the share it brought and `done` once with nothing or the reason it failed. What the functions report reaches the asset manager through the event loop, and a request whose `done` the script drops without calling it fails.
class ScriptedSource final : public haylen::assets::Source {
  public:
    // An owner index of 0 means no owner.
    ScriptedSource(lua_State* L, int sourceIndex, int ownerIndex);

    [[nodiscard]] bool isLocal(std::string_view path) const override;
    void acquire(std::vector<std::string> paths, Progress progress, Completion done) override;

  private:
    static constexpr const char* kRequestType = "haylen.AssetSourceRequest";

    // The answer of one request, which reaches the manager once.
    struct Request {
        haylen::core::JobSystem& jobs;
        Progress progress;
        Completion done;

        void report(float share) const;
        void finish(std::string error);
    };

    static int reportProgress(lua_State* L);
    static int reportDone(lua_State* L);
    static int collect(lua_State* L);
    [[nodiscard]] static std::shared_ptr<Request>& getRequest(lua_State* L);

    lua_State* main;
    std::shared_ptr<lua::Owners::Function> isLocalFunction;
    std::shared_ptr<lua::Owners::Function> acquireFunction;
};

} // namespace haylen::lua::assets
