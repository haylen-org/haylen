#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "haylen/assets/Manager.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/lua/modules/AssetsModule.hpp"

struct lua_State;

namespace haylen::assets {
class Manager;
}

namespace haylen::lua::assets {
// Installs `haylen.assets`, which loads assets synchronously or through promises, adds the asset types of scripts, manages preload groups and sets the upload budget of a frame.
class AssetsBinding final {
  public:
    static void install(lua_State* L);

  private:
    static constexpr std::array<std::string_view, 2> kSourceFields{"isLocal", "acquire"};
    static constexpr std::array<std::string_view, 1> kOwnerOptions{"owner"};
    static constexpr std::array<std::string_view, 2> kRangeOptions{"offset", "size"};
    static constexpr std::array<std::string_view, 1> kPreloadOptions{"onProgress"};

    [[nodiscard]] static haylen::assets::Manager& getAssets(lua_State* L);
    [[nodiscard]] static lua::modules::AssetsModule& getForms(lua_State* L);
    [[nodiscard]] static haylen::core::Json readOptions(lua_State* L, int index);

    // Pushes the owner of the options table at the index, or the default owner, and returns its index, or 0 without one.
    [[nodiscard]] static int pushOwner(lua_State* L, int index);

    // Reads the options of the type from the trailing table of a load in the background, without the options of the load itself.
    [[nodiscard]] static haylen::core::Json readTypeOptions(lua_State* L, int index);
    [[nodiscard]] static std::string readType(lua_State* L, int typeIndex, std::string_view path);

    static int texture(lua_State* L);
    static int font(lua_State* L);
    static int shader(lua_State* L);
    static int vectorImage(lua_State* L);
    static int json(lua_State* L);
    static int text(lua_State* L);
    // The bytes of a file that the options at index name, from `offset` on and at most `size` of them, or nothing for the whole file.
    [[nodiscard]] static std::optional<std::pair<std::uint64_t, std::size_t>> readRange(lua_State* L, int index);
    static int bytes(lua_State* L);
    static int bytesAsync(lua_State* L);
    static void pushBytes(lua_State* L, const std::vector<std::uint8_t>& data);

    // Pushes the list of the assets that failed, each the table of its failure with its `path` and its `type`.
    static void pushFailures(lua_State* L, const std::vector<haylen::assets::Manager::GroupFailure>& failures);
    static int fileSize(lua_State* L);
    static int exists(lua_State* L);
    static int locate(lua_State* L);
    static int findId(lua_State* L);
    static int findPath(lua_State* L);
    static int typeForPath(lua_State* L);
    static int hasType(lua_State* L);
    static int list(lua_State* L);
    static int load(lua_State* L);
    static int loadAsync(lua_State* L);
    static int decode(lua_State* L);
    static int decodeAsync(lua_State* L);
    [[nodiscard]] static lua::modules::AssetsModule::Source readSource(lua_State* L);
    static int defineGroups(lua_State* L);
    static int defineGroup(lua_State* L);
    static int preload(lua_State* L);
    static int unloadGroup(lua_State* L);
    static int groupProgress(lua_State* L);
    static int groupLoaded(lua_State* L);
    static int groups(lua_State* L);
    static int groupPaths(lua_State* L);
    static int cachedCount(lua_State* L);
    static int loaded(lua_State* L);
    static int pendingCount(lua_State* L);
    static int addPackage(lua_State* L);
    static int addSource(lua_State* L);
    static int addExtensions(lua_State* L);
    static int addType(lua_State* L);
    static int replaceType(lua_State* L);

    // Adds the asset type of Lua that the table at index 1 describes, with the owner of the options at index 2, or puts it in the place of the type of its name.
    static int addScriptedType(lua_State* L, bool replacing);
    static int assetValue(lua_State* L);
    static int assetType(lua_State* L);
    static int assetPath(lua_State* L);

    // Two values of one asset compare equal, whichever load handed them out.
    static int assetEqual(lua_State* L);

    static int normalizeOptions(lua_State* L);
    static int reload(lua_State* L);
    static int dependencies(lua_State* L);
    static int acquireAsync(lua_State* L);
    static int requireLocal(lua_State* L);
    static int releaseUnused(lua_State* L);
    static int setUploadBudget(lua_State* L);
    static int uploadBudget(lua_State* L);
    static int uploadCount(lua_State* L);
    static int open(lua_State* L);
};

} // namespace haylen::lua::assets
