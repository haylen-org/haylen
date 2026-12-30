#pragma once

#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <exception>
#include <functional>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <type_traits>
#include <typeindex>
#include <typeinfo>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

#include "haylen/assets/AssetIds.hpp"
#include "haylen/assets/GroupManifest.hpp"
#include "haylen/assets/Handle.hpp"
#include "haylen/assets/LoadError.hpp"
#include "haylen/assets/SharedAsset.hpp"
#include "haylen/assets/Source.hpp"
#include "haylen/core/Connection.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Json.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/LifetimeSource.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/TypeBuilder.hpp"
#include "haylen/core/TypeDescriptor.hpp"
#include "haylen/core/TypeRegistry.hpp"

namespace haylen::io {
class Package;
class PackageReader;
} // namespace haylen::io

namespace haylen::core {
class Engine;
class EventBus;
} // namespace haylen::core

namespace haylen::assets {

class AssetsService;
class ContractAsset;
class TypesService;

// Loads, caches and preloads assets by their path inside the package content folder. Cached assets stay alive while anything, including a preload group, still holds them. The manager publishes `assetLoaded` when an asset enters the cache, `assetReloaded` when a changed file updates it in place, `assetChanged` when a changed file leaves a live asset of a type that cannot update in place behind, and `assetUnloaded` when its last holder lets go, queued on the event bus with the type and path of the asset.
class Manager final {
  public:
    // An asset that loads again within this time after the load before it, because nothing held it in between, stays until no load asked for it for this long.
    static constexpr std::chrono::seconds kReturnTime{5};

    // The most assets that stay this way, past which the one that a load asked for longest ago goes.
    static constexpr std::size_t kMaxReturned = 32;

    // The entries that the cache holds before it first looks for those whose assets left.
    static constexpr std::size_t kFirstSweep = 256;

    struct Request;

    // Turns the bytes of a request into the bytes of a file that the reader of an asset type takes, on the thread that decodes the asset.
    using Converter = std::function<std::vector<std::uint8_t>(Request&)>;

    // What a loader receives: the bytes of the file, or a reader of it for an asset that streams. Decoders may read companion files, such as the image of an atlas, through the package from their worker thread, and the asset loads again when one of them changes. The bytes of a request in memory come from the app instead of a file, and its path only names them, while a request that restores makes an asset again for one that lives, outside the cache. The bytes of a file that a converter of `addConverter` reads are those that it made by the time a decoder takes them.
    struct Request {
        std::string type;
        std::string path;
        core::Json options;
        std::vector<std::uint8_t> bytes{};
        std::shared_ptr<io::PackageReader> reader{};
        std::shared_ptr<const io::Package> package{};
        bool inMemory = false;
        bool restores = false;

        // The converter that the bytes of the file go through first, until it ran, and whether it ran.
        std::shared_ptr<const Converter> converter{};
        bool converted = false;

        // Names files beside its own that the decoder reads later, as paths of assets, so the ones that are not on the device come down in one download. A decoder that names none reads its files all the same, and each one comes down once the decoder asked for it.
        void expect(const std::vector<std::string>& paths) const;

        // Whether the asset stays out of the cache and its events, as one from memory, one that restores another and a read of `readAsync`, which has no type.
        [[nodiscard]] bool isApart() const noexcept {
            return inMemory || restores || type.empty();
        }
    };

    // An asset that another asset needs before its finalizer runs, such as the image that an effect file names.
    struct Dependency {
        std::string type;
        std::string path;
        core::Json options;
    };

    // What an asset uses: another asset, or a file that its decoder read beside its own, which has an empty type.
    struct Use {
        std::string type;
        std::string path;

        friend bool operator==(const Use&, const Use&) = default;
    };

    // The names of options that every type leaves to the loads themselves, such as the owner of a load of Lua, so no type declares them.
    static constexpr std::array<std::string_view, 2> kReservedOptions{"owner", "cancel"};

    // How the assets of one type load, which the plugin that owns the kind of object adds, such as the textures of the graphics plugin. A load hands out `T`, which `view` makes from the `Resource` that the cache keeps alive, such as a `graphics::Texture` around its `graphics::TextureResource`, so every load of one asset shares one resource. A type whose `T` is `std::shared_ptr<Resource>` needs no `view`.
    //
    // The manager accepts only the options that `options` names, and `normalize` validates their values and returns their canonical form, so equal options share one cached asset. The function `decode` runs on a worker thread with the file bytes and builds plain data that only its result holds, and `finalize` and `reload` run on the frame thread, where GPU resources may be created and the asset may reach the graphics device. An asset for whose normalized options `streams` returns true never has its file read whole: its decoder receives a reader of the file instead and runs on the I/O pool, since it reads as it decodes, so files of any size, such as long music, load in bounded memory.
    //
    // A decoder reads the files beside its own, such as the tilesets of a map, through the package of the request. An asynchronous load brings the files that the decoder asked for and that are not on the device, and decodes again until the decoder asks for no new one, while a synchronous load fails with the name of the file. A decoder may therefore run several times for one load, so it leaves the bytes of its request as they are when it reads other files.
    template <typename T, typename Decoded, typename Resource> struct Type {
        std::string name;
        std::vector<std::string> extensions{};
        std::vector<std::string> options{};

        // The options among these that only refuse a file and never change what it makes, such as the most bytes that it may hold, so loads that differ in them alone share the asset. A reload reads the file with those of the load that made it.
        std::vector<std::string> guards{};
        std::function<core::Json(const core::Json&)> normalize{};
        std::function<Decoded(Request&)> decode{};
        std::function<std::shared_ptr<Resource>(Decoded, const Request&)> finalize{};
        std::function<T(std::shared_ptr<Resource>)> view{};
        std::function<bool(const core::Json&)> streams{};

        // Updates a live resource in place from the fresh bytes of its file, so every value that a load handed out shows the new content. Types without it leave the cache on reload, so the next load reads the file again, and the live asset announces with `assetChanged` that it is stale.
        std::function<void(const std::shared_ptr<Resource>&, Request&)> reload{};

        // Gives a live resource what the GPU held of it, from one that a load of the same file just made, once another GPU device replaced a lost one. A type names it when its files bring back content that is too large to keep a copy of, such as textures, and makes its objects without a copy. A resource of a type without it keeps copies of what it needs.
        std::function<void(const std::shared_ptr<Resource>&, const std::shared_ptr<Resource>&)> restore{};

        // Names the assets a decoded asset needs, such as the textures of the files it names, which load through the cache like any other load before `finalize` runs, so assets that need the same file share one load and one object, and `finalize` takes them with `load`, which finds them cached. A decoder of a type with dependencies never decodes them itself, so loading many assets that share a large image decodes that image once.
        std::function<std::vector<Dependency>(const Decoded&, const Request&)> dependencies{};

        // Creates the GPU resources of a decoded asset one step at a time on the frame thread, such as one texture or one mesh of a model, and returns true once no step is left, and true again for every later call, so a large asset spreads its uploads over the frames that follow within the upload budget of each frame, and `finalize` runs after the last step. A synchronous load runs every step at once.
        std::function<bool(Decoded&, const Request&)> upload{};
    };

    // An asset of a group that did not load, with the reason of its load. The path and the type are empty for a group that was unloaded while it loaded, whose problem is `LoadError::Problem::Cancelled`.
    struct GroupFailure {
        std::string type;
        std::string path;
        LoadError error;

        // The sentence of the reason after the path.
        [[nodiscard]] std::string describe() const;
    };

    using GroupProgress = std::function<void(float)>;
    using GroupCompletion = std::function<void(const std::vector<GroupFailure>&)>;

    // The events of the assets, which carry the asset type and the path of the asset. Assets load and go on any thread, so these events reach their listeners at the end of the frame.
    struct AssetLoaded {
        std::string type;
        std::string path;

        static void describe(core::TypeBuilder<AssetLoaded>& builder) {
            builder.name("AssetLoaded").category(core::TypeDescriptor::Category::Event).field<&AssetLoaded::type>("type").field<&AssetLoaded::path>("path");
        }
    };
    struct AssetUnloaded {
        std::string type;
        std::string path;

        static void describe(core::TypeBuilder<AssetUnloaded>& builder) {
            builder.name("AssetUnloaded").category(core::TypeDescriptor::Category::Event).field<&AssetUnloaded::type>("type").field<&AssetUnloaded::path>("path");
        }
    };
    struct AssetReloaded {
        std::string type;
        std::string path;

        static void describe(core::TypeBuilder<AssetReloaded>& builder) {
            builder.name("AssetReloaded").category(core::TypeDescriptor::Category::Event).field<&AssetReloaded::type>("type").field<&AssetReloaded::path>("path");
        }
    };
    struct AssetChanged {
        std::string type;
        std::string path;

        static void describe(core::TypeBuilder<AssetChanged>& builder) {
            builder.name("AssetChanged").category(core::TypeDescriptor::Category::Event).field<&AssetChanged::type>("type").field<&AssetChanged::path>("path");
        }
    };

    static void addEvents(core::TypeRegistry& types);

    Manager(io::Package& contentPackage, core::JobSystem& jobSystem, core::EventBus& eventBus);
    ~Manager();

    Manager(const Manager&) = delete;
    Manager& operator=(const Manager&) = delete;

    // Adds a type of asset whose loads hand out `T`, until the owner ends or the connection is disconnected. Throws `std::invalid_argument` for a type without a name, an option normalizer, a decoder, a finalizer or the view of its value, for an option that `kReservedOptions` names, for an extension that is not one dot followed by a name, and for a name that another type has.
    template <typename T, typename Decoded, typename Resource> core::Connection addType(Type<T, Decoded, Resource> type, core::Lifetime owner) {
        return addLoader(erase(std::move(type)), typeid(T), std::move(owner), false);
    }

    // Replaces how a type of asset loads, until the owner ends or the connection is disconnected, when the type it replaced loads again. A type without extensions takes those of the type it replaces. Throws `std::invalid_argument` for a name that no type has and for a type whose loads hand out another kind of value than the type it replaces.
    template <typename T, typename Decoded, typename Resource> core::Connection replaceType(Type<T, Decoded, Resource> type, core::Lifetime owner) {
        return addLoader(erase(std::move(type)), typeid(T), std::move(owner), true);
    }

    // The registered type of what the loads of a type hand out: the value itself, or the object that a shared pointer holds, such as a terrain.
    template <typename T> struct Registered {
        using Type = T;
    };
    template <typename T> struct Registered<std::shared_ptr<T>> {
        using Type = T;
    };
    template <typename T> using KindValue = typename Registered<T>::Type;

    // Lets the types of plugins hand out the value of a type of the engine, such as a `graphics::Texture` of the type `texture`, for as long as that type stays, so every part of the engine and every script takes the assets of a plugin as it takes those of the type. The registry holds `KindValue<T>`, whose name a type of a plugin gives as its `value` through `haylen.assets.Types`, and `resource` returns the resource behind a value that a plugin made for a request, or nothing for a value that holds none. A load that names the type of the engine for a file whose extension belongs to a type of a plugin with the same value loads through that type. A changed file of a type of a plugin makes its resource again, and `renew` gives the live one its contents, or the `restore` of the type of the engine when it is empty. Throws `std::invalid_argument` for a name that no type has and for a type that hands out another kind of value than `T`.
    template <typename T, typename Resource> void addKind(std::string_view type, const core::TypeRegistry& registry, std::function<std::shared_ptr<Resource>(KindValue<T>&, const Request&)> resource, std::function<void(const std::shared_ptr<Resource>&, const std::shared_ptr<Resource>&, const Request&)> renew = {}) {
        const core::TypeDescriptor& described = registry.get<KindValue<T>>();
        Kind kind{.type = std::string(type), .value = std::string(described.getName()), .valueId = described.getId()};
        // clang-format off
        kind.adopt = [resource = std::move(resource)](std::shared_ptr<void> keeper, void* value, const Request& request) -> std::shared_ptr<void> {
            // The resource goes before the asset of the plugin that made it.
            struct Kept {
                std::shared_ptr<void> keeper;
                std::shared_ptr<Resource> resource;
            };

            auto kept = std::make_shared<Kept>(Kept{.keeper = std::move(keeper), .resource = resource(*static_cast<KindValue<T>*>(value), request)});
            Resource* made = kept->resource.get();
            return made == nullptr ? nullptr : std::shared_ptr<void>(std::move(kept), made);
        };
        kind.view = [](const std::shared_ptr<const void>& view, const std::shared_ptr<void>& asset) -> std::shared_ptr<const void> {
            T handed = (*std::static_pointer_cast<const View<T>>(view))(asset);
            if constexpr (std::is_same_v<KindValue<T>, T>) {
                return std::make_shared<const T>(std::move(handed));
            } else {
                return handed;
            }
        };
        if (renew) {
            kind.renew = [renew = std::move(renew)](const std::shared_ptr<void>& live, const std::shared_ptr<void>& made, const Request& request) {
                renew(std::static_pointer_cast<Resource>(live), std::static_pointer_cast<Resource>(made), request);
            };
        }
        // clang-format on
        enterKind(std::move(kind), typeid(T));
    }

    // Returns the type of the engine whose value the loads of a type hand out, such as `texture` for the type of a plugin whose loads hand out a texture, or the type itself. Throws `LoadError` for a name that no type has.
    [[nodiscard]] std::string getKind(std::string_view type) const;

    // Makes the files of more extensions load as a type when a load names no type, until the owner ends or the connection is disconnected, such as the files of a format that the decoder of a plugin reads as `sound`. The extensions added last answer first, before the extensions of the types. Throws `std::invalid_argument` for a type that does not exist and for an extension that is not one dot followed by a name.
    core::Connection addExtensions(std::string_view type, std::vector<std::string> added, core::Lifetime owner);

    // Makes the files of the extensions load as an existing type through a converter, which turns their bytes into those of a file that the type reads, such as an image of a studio into a KTX2 texture, until the owner ends or the connection is disconnected. A load, a reload, a load from memory and the return of a lost GPU device all convert first, and the options, the cache, the files beside the asset, which resolve from the folder of its own file, and the value stay those of the type. The converted bytes count as input like any file, so they hold at most `io::Package::kMaxReadSize` bytes and the reader of the type checks them, which finds the format by the bytes and never by the path. The extensions and converters added last answer first. Once a converter left, the assets that it made stay with whoever holds them, and a new load of its files, which nothing else reads, fails with the extension that lost its converter. Throws `std::invalid_argument` for what `addExtensions` refuses, for no extension and for an empty converter.
    core::Connection addConverter(std::string_view type, std::vector<std::string> added, Converter converter, core::Lifetime owner);

    [[nodiscard]] bool hasType(std::string_view name) const noexcept;

    // Whether the loads of a type hand out `T`, such as the `ContractAsset` of every type that a plugin adds through `haylen.assets.Types`. Throws `LoadError` for a name that no type has.
    template <typename T> [[nodiscard]] bool handsOut(std::string_view type) const {
        return getType(type)->held == typeid(T);
    }

    // Returns the type that loads a path by its extension, the last one added when several load the same extension. The function `findTypeForPath` answers an empty text for an extension that no type handles, where `getTypeForPath` throws `LoadError`.
    [[nodiscard]] std::string findTypeForPath(std::string_view path) const;
    [[nodiscard]] std::string getTypeForPath(std::string_view path) const;

    [[nodiscard]] core::Json normalizeOptions(std::string_view type, const core::Json& options) const;

    // Load an asset as the value that its type hands out, such as a `graphics::Texture` of the type `texture`. A load that fails throws a `LoadError` with its reason, such as `LoadError::Problem::OtherKind` for a type that hands out another kind of value.
    template <typename T> [[nodiscard]] T load(std::string_view type, std::string_view path, const core::Json& options = core::Json::object()) {
        const std::shared_ptr<const View<T>> view = getView<T>(type);
        return (*view)(loadResource(type, path, options));
    }

    // Returns the asset with the default options of its type while something keeps it loaded, without loading it, or nothing, such as the pixels of an image that a tool reads only when the app already holds them.
    template <typename T> [[nodiscard]] std::optional<T> find(std::string_view type, std::string_view path) const {
        const std::shared_ptr<const View<T>> view = getView<T>(type);
        const std::shared_ptr<void> cached = findResource(type, path, core::Json::object());
        return cached ? std::optional<T>((*view)(cached)) : std::nullopt;
    }

    // Whether something keeps the asset loaded that a load with the same options hands out, so that load answers at once. Throws a `LoadError` for a type or options that cannot load.
    [[nodiscard]] bool isLoaded(std::string_view type, std::string_view path, const core::Json& options = core::Json::object()) const {
        return findResource(type, path, options) != nullptr;
    }

    // The options of a load in the background: the options of its type, and a cancellation, the lifetime of an owner whose end gives the load up and fails its handle with `LoadError::Problem::Cancelled` on the frame thread at once.
    struct AsyncOptions {
        core::Json options = core::Json::object();
        core::Lifetime cancellation{};
    };

    // Loads in the background as the value that the type hands out, with the defaults of its type and without a cancellation, and returns the handle of the load.
    template <typename T> [[nodiscard]] Handle<T> loadAsync(std::string_view type, std::string_view path) {
        return loadAsync<T>(type, path, AsyncOptions{});
    }

    // Loads in the background as the value that the type hands out, and returns the handle of the load. Throws a `LoadError` at once for a type or options that cannot load.
    template <typename T> [[nodiscard]] Handle<T> loadAsync(std::string_view type, std::string_view path, AsyncOptions options) {
        std::shared_ptr<const View<T>> view = getView<T>(type);
        return follow<T>(makeRequest(type, path, options.options), options.cancellation, std::move(view));
    }

    // Holds an asset of any type without the value that its type hands out, such as an asset that a plugin loads through `haylen.assets.Assets`, which stays loaded while the pointer lives. A load that fails throws a `LoadError` with its reason.
    [[nodiscard]] std::shared_ptr<void> hold(std::string_view type, std::string_view path, const core::Json& options = core::Json::object()) {
        return loadResource(type, path, options);
    }

    // Holds an asset of any type in the background, as `hold` does, and returns the handle of the load. Throws a `LoadError` at once for a type or options that cannot load.
    [[nodiscard]] Handle<std::shared_ptr<void>> holdAsync(std::string_view type, std::string_view path, AsyncOptions options) {
        auto view = std::make_shared<const View<std::shared_ptr<void>>>([](const std::shared_ptr<void>& resource) { return resource; });
        return follow<std::shared_ptr<void>>(makeRequest(type, path, options.options), options.cancellation, std::move(view));
    }

    // Makes an asset of a type from bytes in memory, such as a download or a file that the person picked, through the decoder and the finalizer of the type, outside the cache and its events, so every type, the types of plugins too, takes bytes as it takes a file. The name stands for the path of the file: messages name it, the decoders that read the extension read it there, such as `downloads/level.tmj`, and the files that the asset names, such as the tilesets of a map, load from its folder in the package. A load that fails throws a `LoadError` with its reason.
    template <typename T> [[nodiscard]] T decode(std::string_view type, std::string_view name, std::vector<std::uint8_t> bytes, const core::Json& options = core::Json::object()) {
        const std::shared_ptr<const View<T>> view = getView<T>(type);
        return (*view)(decodeResource(makeMemoryRequest(type, name, std::move(bytes), options)));
    }

    // Makes an asset of any type from bytes in memory, as `decode` does, without the value that its type hands out, such as an asset that a plugin decodes through `haylen.assets.Assets`.
    [[nodiscard]] std::shared_ptr<void> holdDecoded(std::string_view type, std::string_view name, std::vector<std::uint8_t> bytes, const core::Json& options = core::Json::object()) {
        return decodeResource(makeMemoryRequest(type, name, std::move(bytes), options));
    }

    // Makes an asset of a type from bytes in memory in the background, as `decode` does, and returns the handle of the load.
    template <typename T> [[nodiscard]] Handle<T> decodeAsync(std::string_view type, std::string_view name, std::vector<std::uint8_t> bytes, AsyncOptions options) {
        std::shared_ptr<const View<T>> view = getView<T>(type);
        return follow<T>(makeMemoryRequest(type, name, std::move(bytes), options.options), options.cancellation, std::move(view));
    }

    [[nodiscard]] std::string text(std::string_view path) const;
    [[nodiscard]] std::vector<std::uint8_t> bytes(std::string_view path) const;

    // Reads at most `size` bytes of a file at an offset, fewer when the file ends first, so files of any size are read in parts.
    [[nodiscard]] std::vector<std::uint8_t> bytes(std::string_view path, std::uint64_t offset, std::size_t size) const;

    // Read a whole file or a range of it on the I/O pool, after the bytes that are not on the device came down, and call back on the frame thread with the bytes or the error. A file whose source sends its bytes later, such as one of the network on a page, is read on as they arrive.
    using BytesCallback = std::function<void(core::Result<std::vector<std::uint8_t>, LoadError>)>;
    void bytesAsync(std::string_view path, BytesCallback callback, core::Lifetime owner = {});
    void bytesAsync(std::string_view path, std::uint64_t offset, std::size_t size, BytesCallback callback, core::Lifetime owner = {});
    [[nodiscard]] std::uint64_t getFileSize(std::string_view path) const;
    [[nodiscard]] bool exists(std::string_view path) const;

    // Returns the normalized path of an asset that a path or a reference `id:<id>` names, which every function of the manager that takes a path reads it through. Throws `LoadError` with `LoadError::Problem::NotFound` for an id that no asset has.
    [[nodiscard]] std::string locate(std::string_view path) const;

    // The ids of the assets of the package, which the manager reads as it starts.
    [[nodiscard]] const AssetIds& getIds() const noexcept {
        return ids;
    }

    // Reads the ids of the assets of the package again, such as after hot reload changed them. Throws `std::invalid_argument` for a damaged index.
    void readIds();
    [[nodiscard]] std::vector<std::string> list(std::string_view folder) const;

    // Groups name a set of assets that load together and are released together. A path ending with a slash includes every file under that folder. A group that is defined again with the same entries stays as it is. With other entries a loaded group counts as not loaded, keeps what it holds and loads the new entries at its next preload, and a group that loads goes on with the new entries, which the preloads that wait for it receive.
    void defineGroup(std::string name, std::vector<GroupManifest::Entry> entries);
    void defineGroups(const core::JsonReader& manifest);

    // Loads a group and calls back on the frame thread with its progress from 0 to 1 and, once every asset arrived or failed, with the failures. The end of the owner drops both calls, and the group still loads. A group that failed in part loads what failed again. Throws `std::invalid_argument` for a group that is not defined.
    void preload(std::string_view group, GroupProgress progress = {}, GroupCompletion completion = {}, core::Lifetime owner = {});
    void unloadGroup(std::string_view group);
    [[nodiscard]] float getGroupProgress(std::string_view group) const;
    [[nodiscard]] bool isGroupLoaded(std::string_view group) const;
    [[nodiscard]] std::vector<std::string> getGroups() const;

    // The paths of the assets of a group, with its folders expanded. Throws `std::invalid_argument` for a group that is not defined.
    [[nodiscard]] std::vector<std::string> getGroupPaths(std::string_view group) const;

    [[nodiscard]] std::size_t getCachedCount() const noexcept;
    [[nodiscard]] std::size_t getPendingCount() const noexcept;
    std::size_t releaseUnused();

    // What a reload did with the live assets of a file: the ones that changed in place and the stale ones of types that cannot, which left the cache and announced `assetChanged`.
    struct Reload {
        std::size_t inPlace = 0;
        std::size_t stale = 0;

        friend bool operator==(const Reload&, const Reload&) = default;
    };

    // Reloads every live asset read from a changed file, a path relative to the content folder, and the assets that use it: the ones whose decoder read the file beside their own, and up the chain the ones that took an asset that went stale. An asset that took one which changed in place stays as it is, since it shows the new content already. An asset that still loads reads the changed file once more before anyone gets it. Assets nobody holds anymore just leave the cache. Throws the failure of the first asset that did not reload, which stays as it was.
    Reload reload(std::string_view path);

    // What the reload of several files did with one of them, with the failure of the first asset that did not reload.
    struct FileReload {
        std::string path;
        Reload reload{};
        std::optional<LoadError> error{};
    };

    // Reloads the assets that the files of one save reach, such as a model with its buffer and its images, as `reload` does for one, each asset once, and returns what it did for each file in their order. An asset that several of the files reach counts for the first of them alone. A failure stays with its file and holds no other one back.
    std::vector<FileReload> reload(std::span<const std::string> paths);

    // Lists what an asset used as it loaded, each type and path once: the assets that its load took and the files that its decoder read beside its own. Answers nothing for an asset that nothing holds loaded, and loads none.
    [[nodiscard]] std::optional<std::vector<Use>> getDependencies(std::string_view type, std::string_view path, const core::Json& options = core::Json::object()) const;

    // Loads the files of the live assets whose types name `restore` again in the background, and gives each asset what the GPU held of it, once another GPU device replaced a lost one. A load that was making its asset in steps starts again. The engine draws nothing of the app while `isRestoring` answers `true`, which waits only for the assets that are on the device, and the others come back as they arrive. An asset whose file no longer loads, or whose type left with its plugin, stays empty and tells the log.
    void restore();
    [[nodiscard]] bool isRestoring() const noexcept {
        return !restoring.empty();
    }

    // The paths of the assets that the frames still wait for since `restore`.
    [[nodiscard]] const std::vector<std::string>& getRestoring() const noexcept {
        return restoring;
    }

    // Reads a file in the background with a function of the caller instead of the decoder of a type, such as a tool that walks through a document, outside the cache and its events. The function runs on the I/O pool as the decoder of a type that streams does, with a reader of the file, and the files beside it come down as for any asset. Calls back on the frame thread with what the function returned, or with the error that ended the read, and never after the owner ended.
    template <typename T> void readAsync(std::string_view path, std::function<std::shared_ptr<T>(Request&)> read, std::function<void(core::Result<std::shared_ptr<T>, LoadError>)> callback, core::Lifetime owner = {}) {
        auto source = std::make_shared<TypeEntry>();
        // clang-format off
        source->type.streams = [](const core::Json&) { return true; };
        source->type.decode = [read = std::move(read)](Request& request) -> std::shared_ptr<void> { return read(request); };
        source->type.finalize = [](std::shared_ptr<void> decoded, const Request&) { return decoded; };
        const auto done = [callback = std::move(callback), owner](const Loaded& decoded) {
            if (!owner.isEnded()) {
                using Read = core::Result<std::shared_ptr<T>, LoadError>;
                callback(decoded.isOk() ? Read(std::static_pointer_cast<T>(decoded.getValue())) : Read(decoded.getFailure()));
            }
        };
        // clang-format on
        Request request;
        request.path = locate(path);
        startApart(std::move(request), source, {.done = done, .isWanted = [owner] { return !owner.isEnded(); }});
    }

    // Brings the files of the content folder that are not on the device, such as the files that a model names beside it, and calls back on the frame thread with the error of a file that did not come down, or with none once every file is on the device. Files that are all on the device call back at once.
    void acquireAsync(std::vector<std::string> paths, std::function<void(core::Result<void, LoadError>)> callback, core::Lifetime owner = {});

    // Throws for an asset whose bytes are not on the device, which a synchronous read never waits for.
    void requireLocal(std::string_view path) const;

    // Makes loads ask the source before they read, so a synchronous load of an asset that is not on the device fails at once and an asynchronous load or a preload brings it first. The last source added whose connection and owner live answers, as for asset types, so a plugin that adds its own takes over from the content plugin, and once it ends the source before it answers again. Without a source every asset is on the device.
    core::Connection addSource(std::shared_ptr<Source> value, core::Lifetime owner = {});

    // Finalizes the assets that finished decoding in the background, creating their GPU resources, until the upload budget of the frame runs out, and at least one asset or one step of the upload of an asset per call so loading always moves on, and returns whether it finished any. An asset whose type uploads in steps and whose steps outlast the budget goes on from its next step in the next call, ahead of the assets behind it. The engine calls it once per frame, and while the app is in the background only when the app plays there, as `core::Engine::isBackgroundAudio` tells.
    bool finalizePending();
    void setUploadBudget(double seconds);
    [[nodiscard]] double getUploadBudget() const noexcept {
        return uploadBudget;
    }
    [[nodiscard]] std::size_t getUploadCount() const noexcept {
        return uploads.size();
    }

  private:
    // The engine drops the callbacks of the loads when it shuts down, which no app does, and the services of the plugin contract add the types of plugins and read the values of the engine.
    friend class core::Engine;
    friend class AssetsService;
    friend class TypesService;

    static constexpr double kDefaultUploadBudget = 0.004;

    // The moment that ends the upload budget of a frame, in seconds as a floating point number, so a budget of any size, such as an endless one, has one.
    using Deadline = std::chrono::time_point<std::chrono::steady_clock, std::chrono::duration<double>>;

    template <typename T> using View = std::function<T(const std::shared_ptr<void>&)>;

    // A type with its decoded data and its resource behind one pointer each, so the cache and the queues of the manager keep the assets of every type alike.
    struct Loader {
        std::string name;
        std::vector<std::string> extensions{};
        std::vector<std::string> options{};
        std::vector<std::string> guards{};
        std::function<core::Json(const core::Json&)> normalize{};
        std::function<std::shared_ptr<void>(Request&)> decode;
        std::function<std::shared_ptr<void>(std::shared_ptr<void>, const Request&)> finalize;
        std::shared_ptr<const void> view{};
        std::function<bool(const core::Json&)> streams{};
        std::function<void(const std::shared_ptr<void>&, Request&)> reload{};
        std::function<void(const std::shared_ptr<void>&, const std::shared_ptr<void>&)> restore{};

        // Tells a resource that shares itself the pointer that the cache holds it through.
        std::function<void(const std::shared_ptr<void>&)> hold{};
        std::function<std::vector<Dependency>(const std::shared_ptr<void>&, const Request&)> dependencies{};
        std::function<bool(const std::shared_ptr<void>&, const Request&)> upload{};
    };

    template <typename T, typename Decoded, typename Resource> static Loader erase(Type<T, Decoded, Resource> type) {
        if (!type.view) {
            if constexpr (std::is_same_v<T, std::shared_ptr<Resource>>) {
                type.view = [](std::shared_ptr<Resource> resource) { return resource; };
            }
        }

        Loader loader;
        loader.name = std::move(type.name);
        loader.extensions = std::move(type.extensions);
        loader.options = std::move(type.options);
        loader.guards = std::move(type.guards);
        loader.normalize = std::move(type.normalize);
        loader.streams = std::move(type.streams);
        // clang-format off
        if (type.decode) {
            loader.decode = [decode = std::move(type.decode)](Request& request) -> std::shared_ptr<void> {
                return std::make_shared<Decoded>(decode(request));
            };
        }
        if (type.finalize) {
            loader.finalize = [finalize = std::move(type.finalize)](std::shared_ptr<void> decoded, const Request& request) -> std::shared_ptr<void> {
                return finalize(std::move(*std::static_pointer_cast<Decoded>(decoded)), request);
            };
        }
        if (type.view) {
            loader.view = std::make_shared<const View<T>>([view = std::move(type.view)](const std::shared_ptr<void>& resource) {
                return view(std::static_pointer_cast<Resource>(resource));
            });
        }
        if (type.reload) {
            loader.reload = [reload = std::move(type.reload)](const std::shared_ptr<void>& resource, Request& request) {
                reload(std::static_pointer_cast<Resource>(resource), request);
            };
        }
        if (type.restore) {
            loader.restore = [restore = std::move(type.restore)](const std::shared_ptr<void>& live, const std::shared_ptr<void>& made) {
                restore(std::static_pointer_cast<Resource>(live), std::static_pointer_cast<Resource>(made));
            };
        }
        if constexpr (std::is_base_of_v<SharedAsset<Resource>, Resource>) {
            loader.hold = [](const std::shared_ptr<void>& asset) {
                static_cast<Resource*>(asset.get())->addHolder(asset);
            };
        }
        if (type.dependencies) {
            loader.dependencies = [dependencies = std::move(type.dependencies)](const std::shared_ptr<void>& decoded, const Request& request) {
                return dependencies(*std::static_pointer_cast<Decoded>(decoded), request);
            };
        }
        if (type.upload) {
            loader.upload = [upload = std::move(type.upload)](const std::shared_ptr<void>& decoded, const Request& request) {
                return upload(*std::static_pointer_cast<Decoded>(decoded), request);
            };
        }
        // clang-format on
        return loader;
    }

    // A value of a type of the engine that the types of plugins hand out too, with how the type of the engine reads its options, hands out its resource and gives a live one new contents.
    struct Kind {
        std::string type;
        std::string value;
        std::uint32_t valueId = 0;

        // Makes the resource of a load from the value that a plugin made, which keeps the asset of the plugin, or nothing for a value that holds none.
        std::function<std::shared_ptr<void>(std::shared_ptr<void>, void*, const Request&)> adopt{};

        // Makes the value of an asset with the view of its type.
        std::function<std::shared_ptr<const void>(const std::shared_ptr<const void>&, const std::shared_ptr<void>&)> view{};

        // Gives a live resource the contents of one that a changed file made, or empty for a kind whose `restore` does.
        std::function<void(const std::shared_ptr<void>&, const std::shared_ptr<void>&, const Request&)> renew{};
        Loader loader{};
        std::type_index held = typeid(void);
    };

    // The assets of the types of plugins, which `haylen.assets.Types` adds.
    using ContractLoader = Type<std::shared_ptr<ContractAsset>, std::shared_ptr<ContractAsset>, ContractAsset>;

    // The value of an asset as the type registry names it, with what keeps it, or an empty one for an asset whose type hands out no registered value.
    struct Value {
        std::uint32_t type = 0;
        std::shared_ptr<const void> object{};
    };

    // A type that a plugin added, which ends with its owner, when the type that it replaced loads again.
    struct TypeEntry final : core::Connection::Link {
        Loader type;
        // The place of the type among those added, so the last one answers for an extension that several load.
        std::uint64_t order = 0;
        std::type_index held = typeid(void);

        // The kind whose value the loads hand out, if any, and whether the type makes each asset again for a changed file and gives the live one its contents.
        std::shared_ptr<const Kind> kind{};
        bool renews = false;
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    // An asset that another one took, with its key in the cache.
    struct Taken {
        std::string key;
        std::string type;
        std::string path;
    };

    // What an asset used as it loaded, by names alone, so nothing lives longer because another asset used it.
    struct Uses {
        std::vector<Taken> assets{};
        std::vector<std::string> files{};

        void take(const std::string& key, const Request& request);
    };

    // Makes the loads that run on the frame thread while it lives count as uses of the asset being made.
    class Recording final {
      public:
        Recording(std::vector<Uses*>& active, Uses& uses);
        ~Recording();

        Recording(const Recording&) = delete;
        Recording& operator=(const Recording&) = delete;

      private:
        std::vector<Uses*>& recordings;
    };

    // What a reload did with the assets of one changed file, with the failure of the first one that did not reload.
    struct Outcome {
        Reload reload{};
        std::exception_ptr failure{};
    };

    // A decoded asset waiting on the frame thread for its finalizer, or the error that ended its load, with the dependencies it holds in the cache until it is finalized.
    struct Upload {
        std::string key;
        std::shared_ptr<Request> request;
        std::shared_ptr<const TypeEntry> source;
        std::shared_ptr<void> decoded{};
        std::optional<LoadError> error{};
        std::vector<std::shared_ptr<void>> held{};
        Uses uses{};

        // Whether steps of the upload ran in earlier frames, whose GPU objects wait in the decoded data for the last one.
        bool begun = false;
    };

    // An asynchronous load whose file has not answered or whose bytes have not arrived, where reads cannot wait, which goes on once the reader has the bytes at the offset, or opens the file again in a later frame while it has no reader.
    struct Parked {
        std::string key;
        std::shared_ptr<Request> request;
        std::shared_ptr<const TypeEntry> source;
        std::uint64_t offset = 0;
        std::chrono::steady_clock::time_point deadline;
    };

    // A read of bytes in the background, which keeps its reader and the bytes that arrived where reads cannot wait, so it goes on from the offset that it stopped at.
    struct Reading {
        std::string path;
        std::optional<std::pair<std::uint64_t, std::size_t>> range{};
        BytesCallback done;
        std::shared_ptr<io::PackageReader> reader{};
        std::vector<std::uint8_t> bytes{};
        std::uint64_t offset = 0;
        std::chrono::steady_clock::time_point deadline{};
    };

    struct Group {
        std::vector<GroupManifest::Entry> entries;
        std::vector<std::shared_ptr<void>> held;

        // What the group held before the load that runs, which leaves once the load ends.
        std::vector<std::shared_ptr<void>> leaving;
        std::vector<GroupFailure> failures;
        std::vector<GroupProgress> progressListeners;
        std::vector<GroupCompletion> completionListeners;
        std::size_t completed = 0;
        std::size_t total = 0;

        // The share of the progress that the download of assets that are not on the device takes, and how far it got.
        float downloadShare = 0.0F;
        float downloaded = 0.0F;
        std::uint64_t generation = 0;
        bool loading = false;
        bool loaded = false;
    };

    // What a load hands the parts of the manager that wait for it: the asset, or the error that ended the load.
    using Loaded = core::Result<std::shared_ptr<void>, LoadError>;
    using Done = std::function<void(const Loaded&)>;

    // A part that waits for a load, and whether it still wants it, which a handle that went away or a group that unloaded no longer does. A waiter without `isWanted` always wants the load.
    struct Waiter {
        Done done;
        std::function<bool()> isWanted{};
    };

    // A load that has not finished, with the parts that wait for it, the keys of the loads that it waits for itself, the files beside its own that were on the device or came down before its decoder last ran and the files that changed since it began.
    struct Pending {
        std::vector<Waiter> waiters{};
        std::vector<std::string> needs{};
        std::vector<std::string> companions{};
        std::vector<std::string> changed{};
    };

    // A cached asset with the type, path and options it was loaded with and what it used, so a changed file finds every asset that it reaches.
    struct Cached {
        std::weak_ptr<void> asset;
        std::string type;
        std::string path;
        core::Json options;
        Uses uses{};

        // Whether the type that made the asset brings it back after a lost GPU device, which tells of an asset whose type left before one.
        bool restores = false;

        // How many reloads gave the asset new contents, which a restore that read the file before one of them leaves in place.
        std::uint32_t reloads = 0;

        // When a load last asked for the asset, and the asset itself while the cache keeps it.
        std::chrono::steady_clock::time_point asked{};
        std::shared_ptr<void> kept{};
    };

    // A live asset whose file loads again for the GPU device that replaced a lost one, with the reloads that it had before.
    struct Restore {
        std::string key;
        std::string type;
        std::string path;
        std::shared_ptr<void> asset;
        std::uint32_t reloads = 0;

        // Whether the frames wait for it, which only an asset on the device asks for.
        bool holds = false;
    };

    // Publishes the asset events from any thread for as long as the manager lives, because the last holder of an asset may let go anywhere.
    struct Publisher;

    // Lets the assets of plugins whose loads handed out an object of the engine go on the frame thread, where a plugin releases the handles of that object, whatever thread let go of the object last.
    struct Releases;

    // A source as the manager holds it, which stops answering once it is disconnected or its owner ends.
    class SourceLink final : public core::Connection::Link {
      public:
        SourceLink(std::shared_ptr<Source> value, core::Lifetime sourceOwner) : source(std::move(value)), owner(std::move(sourceOwner)) {}

        void disconnect() override {
            source.reset();
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return source != nullptr && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }

        std::shared_ptr<Source> source;
        core::Lifetime owner;
        bool blocked = false;
    };

    // The key of the loads that stay out of the cache, from memory or for an asset that restores, starts with a mark that no type name holds, so they never meet another load of a file in the cache or among the pending loads.
    static constexpr std::string_view kApartKey = "#apart|";

    // How long an asynchronous load waits for bytes of its file that a reader cannot wait for, such as a file of the network on a page, before it fails.
    static constexpr std::chrono::seconds kArrivalWait{30};

    // Starts a load in the background, from the package or from the bytes that the request holds, and settles its handle on the frame thread with the value that the view makes of the asset.
    template <typename T> [[nodiscard]] Handle<T> follow(Request request, core::Lifetime cancellation, std::shared_ptr<const View<T>> view) {
        auto shared = std::make_shared<typename Handle<T>::Shared>();
        shared->jobs = &jobs;
        const std::weak_ptr<typename Handle<T>::Shared> weak = shared;
        const std::string loaded = request.path;

        // clang-format off
        const auto isWaiting = [weak] {
            const auto state = weak.lock();
            return state != nullptr && state->state == LoadState::Loading;
        };
        const auto done = [weak, view](const Loaded& asset) {
            const auto state = weak.lock();
            if (state == nullptr || state->state != LoadState::Loading) {
                return;
            }

            const Handle<T> handle(state);
            handle.settle(asset.isOk() ? core::Result<T, LoadError>((*view)(asset.getValue())) : core::Result<T, LoadError>(asset.getFailure()));
        };
        const auto cancel = [weak, loaded] {
            const auto state = weak.lock();
            if (state != nullptr && state->state == LoadState::Loading) {
                Handle<T>(state).settle(LoadError(LoadError::Problem::Cancelled, "The load of the asset \"" + loaded + "\" was cancelled before it finished."));
            }
        };
        // clang-format on
        shared->cancelling = core::ScopedConnection(cancellation.onEnd([frame = &jobs, cancel] { frame->postToFrame(cancel); }));
        startLoad(std::move(request), {.done = done, .isWanted = isWaiting});
        return Handle<T>(std::move(shared));
    }

    [[nodiscard]] Request makeMemoryRequest(std::string_view type, std::string_view name, std::vector<std::uint8_t> bytes, const core::Json& options) const;

    // Decodes and finalizes the asset of a request from memory on the frame thread.
    [[nodiscard]] std::shared_ptr<void> decodeResource(Request request);

    // Decodes and finalizes the asset of a request that holds its bytes, with the files that it names loaded through the cache first, and records what it used.
    [[nodiscard]] std::shared_ptr<void> makeResource(Request& request, const Loader& loader, Uses& uses);

    // Counts an asset as a use of the one being made, if any.
    void recordUse(const std::string& key, const Request& request);

    // The files that the decoder of a request read or expects beside its own, as paths of assets.
    [[nodiscard]] static std::vector<std::string> listCompanions(const Request& request);

    // The first of those files that is not on the device, or nothing.
    [[nodiscard]] std::optional<std::string> findLacking(const Request& request) const;

    // Throws for a file beside an asset that is not on the device, which a synchronous load never waits for.
    void requireCompanions(const Request& request) const;

    // Reloads what the changed files reach, the used assets before the ones that use them, and returns what it did for each file.
    [[nodiscard]] std::vector<Outcome> reloadFiles(std::span<const std::string> changed);

    // Puts the keys of the assets that an asset uses, and then its own, at the end of the order, each once.
    void orderByUses(const std::string& key, std::unordered_set<std::string>& seen, std::vector<std::string>& order) const;

    // The place of the first changed file that reaches a cached asset: its own, one that its decoder read, one of a used asset that left the cache, or the file whose reload made a used asset leave.
    [[nodiscard]] std::optional<std::size_t> findChange(const Cached& entry, std::span<const std::string> changed, const std::unordered_map<std::string, std::size_t>& gone) const;

    // Reads the file of a live asset again and changes the asset in place. A failure leaves the asset as it was and adds what the attempt used to its record, so the next change of a file that failed reaches it.
    void reloadInPlace(const std::string& key, const std::shared_ptr<void>& asset, const TypeEntry& source, const std::string& changed);

    // Names the asset that a request loads, which the options that only refuse files leave alone.
    [[nodiscard]] std::string assetKey(const Request& request) const;
    [[nodiscard]] static std::string assetKey(const Request& request, const Loader& loader);

    // Names a load that runs, which other loads join only with every option alike, so one with narrower limits never fails another.
    [[nodiscard]] static std::string loadKey(const Request& request);

    core::Connection addLoader(Loader type, std::type_index held, core::Lifetime owner, bool replacing);
    std::shared_ptr<TypeEntry> enterLoader(Loader type, std::type_index held, core::Lifetime owner, bool replacing);
    void enterKind(Kind kind, std::type_index held);

    // The kind whose value the type registry names so, or nothing.
    [[nodiscard]] std::shared_ptr<const Kind> findKind(std::string_view value) const;

    // Adds a type of a plugin whose loads hand out a value of the type registry that a kind names, or its own assets for an empty name.
    core::Connection addContractType(ContractLoader type, std::string_view value, core::Lifetime owner, bool replacing);

    // Makes the loader of a type of a plugin hand out the value of a kind, with the options of the kind besides its own.
    void shareKind(Loader& loader, const std::shared_ptr<const Kind>& kind) const;
    [[nodiscard]] Value getValue(std::string_view type, const std::shared_ptr<void>& asset) const;

    // The type that loads a file for a load that names a type: the type itself, or the type of a plugin with the same kind that the extension of the file belongs to.
    [[nodiscard]] std::string resolveType(std::string_view type, std::string_view path) const;

    // Whether the pending load of a key waits for the load of another one, itself or through the loads that it waits for.
    [[nodiscard]] bool waitsFor(const std::string& key, const std::string& other) const;

    // The error of an asset that reaches itself through the files that it names.
    [[nodiscard]] static LoadError makeCycleError(std::string_view path);

    // Loads the resource of an asset, or finds it in the cache, on the frame thread.
    [[nodiscard]] std::shared_ptr<void> loadResource(std::string_view type, std::string_view path, const core::Json& options);

    // Extensions that load as a type besides those of the type itself, with the converter that their files go through first, if any.
    struct ExtensionEntry final : core::Connection::Link {
        std::string type;
        std::vector<std::string> extensions;
        std::shared_ptr<const Converter> converter;
        core::Lifetime owner;
        bool connected = true;
        bool blocked = false;

        void disconnect() override {
            connected = false;
        }
        [[nodiscard]] bool isConnected() const noexcept override {
            return connected && !owner.isEnded();
        }
        void setBlocked(bool value) override {
            blocked = value;
        }
        [[nodiscard]] bool isBlocked() const noexcept override {
            return blocked;
        }
    };

    // An extension whose files loaded as a type through a converter, which a load names once the converter left.
    struct Conversion {
        std::string type;
        std::string extension;

        friend bool operator==(const Conversion&, const Conversion&) = default;
    };

    core::Connection enterExtensions(std::string_view type, std::vector<std::string> added, std::shared_ptr<const Converter> converter, core::Lifetime owner);

    // The converter of a file that loads as a type, nothing for a file that the type reads as it is, or one that fails with the extension that lost its converter.
    [[nodiscard]] std::shared_ptr<const Converter> findConverter(std::string_view type, std::string_view path) const;

    // Runs the converter of a request, if any, and gives the request the converted bytes, or a reader of them for an asset that streams.
    static void convert(Request& request, const Loader& loader);

    // Converts the bytes of a request and runs the step that reads them, whose failure tells which converter made the bytes that it refused.
    static void readConverted(Request& request, const Loader& loader, const std::function<void()>& step);

    // Returns an extension of an asset type in lowercase. Throws `std::invalid_argument` for one that is not one dot followed by a name.
    [[nodiscard]] static std::string readExtension(std::string_view type, std::string_view extension);

    // Returns the type that loads the files of an extension, the last one added of several, or an empty name.
    [[nodiscard]] std::string findTypeForExtension(std::string_view extension) const;

    // The type of a name that loads now, the last one added whose owner lives, or nothing for a name that no type has.
    [[nodiscard]] std::shared_ptr<const TypeEntry> findType(std::string_view name) const;
    [[nodiscard]] std::shared_ptr<const TypeEntry> getType(std::string_view name) const;

    template <typename T> [[nodiscard]] std::shared_ptr<const View<T>> getView(std::string_view name) const {
        const std::shared_ptr<const TypeEntry> entry = getType(name);
        requireHeld(*entry, typeid(T));
        return std::static_pointer_cast<const View<T>>(entry->type.view);
    }

    static void requireHeld(const TypeEntry& entry, std::type_index held);
    [[nodiscard]] Request makeRequest(std::string_view typeName, std::string_view path, const core::Json& options) const;
    [[nodiscard]] std::shared_ptr<void> findCached(const std::string& key) const;

    // Finds the asset for a load, which counts as one that asks for it.
    [[nodiscard]] std::shared_ptr<void> askCached(const std::string& key);
    void addCached(const std::string& key, Cached made, const std::shared_ptr<void>& asset);

    // Lets go of the assets that the cache keeps and that no load asked for lately.
    void releaseKept();
    [[nodiscard]] std::shared_ptr<void> findResource(std::string_view type, std::string_view path, const core::Json& options) const;
    [[nodiscard]] std::vector<GroupManifest::Entry> expand(const std::vector<GroupManifest::Entry>& entries) const;
    void readBytes(std::string path, std::optional<std::pair<std::uint64_t, std::size_t>> range, BytesCallback callback);
    void startReading(std::shared_ptr<Reading> reading);
    void readRange(Reading& reading) const;
    void resumeReadings();

    // Adds the bytes that a range of a file still lacks, and throws `io::PackageReader::Waiting` where a reader that cannot wait stops.
    static void readMissing(io::PackageReader& reader, std::string_view path, std::uint64_t offset, std::size_t size, std::vector<std::uint8_t>& bytes);
    [[nodiscard]] static std::string describeLate(std::string_view path);
    void startLoad(Request request, Waiter waiter);

    // Starts a load that stays out of the cache, so no other load ever waits for it.
    void startApart(Request request, const std::shared_ptr<const TypeEntry>& source, Waiter waiter);

    // Whether a part still waits for the load of the key, so a load that nothing wants is given up before its asset is made.
    [[nodiscard]] bool isWanted(const std::string& key) const;
    void bringAndDecode(const std::shared_ptr<Request>& loading, const std::string& key, const std::shared_ptr<const TypeEntry>& source);

    // Brings files that a load needs, its own or those beside it, and then decodes its asset.
    void bringFiles(const std::shared_ptr<Request>& loading, const std::string& key, const std::shared_ptr<const TypeEntry>& source, const std::vector<std::string>& files);
    void restartUpload();

    // Tells the log of an asset that a lost GPU device left empty because its type left with its plugin.
    static void reportLeft(std::string_view type, std::string_view path);
    void finishRestore(const Restore& restore, const Loaded& made) const;
    void readAndDecode(const std::shared_ptr<Request>& loading, const std::string& key, const std::shared_ptr<const TypeEntry>& source);

    // Takes what a decoder made to its finalizer, or brings the files that it lacked and decodes again.
    void finishDecode(Upload upload);

    // Whether the decoder asked for files that it may have lacked, so the load goes on to bring them and to decode again.
    [[nodiscard]] bool bringCompanions(const Upload& upload);

    // Loads a decoded asset again when a file that it read changed meanwhile, and returns whether it does.
    [[nodiscard]] bool readAgain(const Upload& upload);

    // Queues a decoded asset for its finalizer once the assets it needs are loaded.
    void queueUpload(Upload upload);

    // The failure of a load at once that met bytes which had not arrived.
    [[nodiscard]] static LoadError makeWaitingError(const Request& request);

    // Gives the request the bytes of its file, or a reader of it for an asset that streams.
    void readFile(Request& request, bool streamed) const;

    // Gives the request of an asynchronous load what `readFile` gives, keeping the reader and the bytes it read, so a reader that cannot wait throws `io::PackageReader::Waiting` and the load goes on from there.
    void readArrived(Request& request, bool streamed) const;
    [[nodiscard]] LoadError::Problem findReadProblem(std::string_view path) const;

    // Parks a load until its bytes arrived, and goes on with the loads whose bytes arrived, once in each frame.
    void park(const std::shared_ptr<Request>& loading, const std::string& key, const std::shared_ptr<const TypeEntry>& source, std::uint64_t offset);
    void resumeParked();
    [[nodiscard]] static bool isStreamed(const Request& request, const Loader& assetType);

    // Run the decoder and the finalizer of an asset inside the trace spans that name them by the path of the asset, and turn a failure of the JSON reader into a sentence that names the asset.
    [[nodiscard]] static std::shared_ptr<void> decode(Request& request, const Loader& loader);
    [[nodiscard]] static std::shared_ptr<void> finalize(std::shared_ptr<void> decoded, const Request& request, const Loader& loader);

    // Runs the upload steps of a decoded asset, at least one, until none is left or the deadline passes, and returns whether none is left.
    [[nodiscard]] static bool advanceUpload(const std::shared_ptr<void>& decoded, const Request& request, const Loader& loader, Deadline deadline);

    // Runs a step of the creation of an asset and turns its failure into a `LoadError` that names the asset.
    static void create(const Request& request, const std::function<void()>& step);

    // The text of a failure, with the name of the asset before a text that names nothing, such as that of a device without memory left.
    [[nodiscard]] static std::string explain(const std::exception& failure, std::string_view path);

    // A failure of the JSON reader in a file of an asset, in plain words that name the asset.
    [[nodiscard]] static std::string describeJson(const core::Json::exception& failure, const Request& request);

    [[nodiscard]] bool isLocal(std::string_view path) const;

    // The source that answers now, or nothing when every asset is on the device.
    [[nodiscard]] Source* findSource() const;
    void acquire(std::vector<std::string> paths, Source::Progress progress, Source::Completion done) const;
    [[nodiscard]] std::vector<Request> makeGroupRequests(const std::vector<GroupManifest::Entry>& entries) const;
    void startGroup(const std::string& groupName, std::vector<Request> requests);
    void loadGroup(const std::string& groupName, std::uint64_t generation, std::vector<Request> requests);
    [[nodiscard]] static float getProgress(const Group& group) noexcept;
    void reportGroupProgress(Group& group) const;
    // Hands the end of a load to every part that waits for it, even when one fails, and then throws the first failure.
    void finish(const std::string& key, const Loaded& asset);

    // Drops every pending callback and group listener without running them, before the systems they point into shut down.
    void cancelAll() noexcept;

    // Wraps a new asset so the manager learns when its last holder lets go, and announces it.
    [[nodiscard]] std::shared_ptr<void> track(std::shared_ptr<void> asset, const Request& request, const Loader& loader) const;
    void completeGroup(const std::string& name, std::uint64_t generation);

    io::Package& package;
    AssetIds ids;
    core::JobSystem& jobs;
    std::unordered_map<std::string, std::vector<std::shared_ptr<TypeEntry>>> types;
    std::vector<std::shared_ptr<ExtensionEntry>> extensions;
    std::vector<Conversion> conversions;
    std::unordered_map<std::string, Cached> cache;

    // The keys of the assets that the cache keeps.
    std::vector<std::string> keptKeys;

    // The entries past which the cache lets go of those whose assets left, so a feed that loads pictures for days keeps no more than twice the entries of the ones it shows.
    std::size_t sweepSize = kFirstSweep;
    std::unordered_map<std::string, Pending> pending;

    // The keys of the synchronous loads that run, each inside the one before it.
    std::vector<std::string> running;

    // The records of the assets being made on the frame thread, each inside the one before it.
    std::vector<Uses*> recordings;
    std::unordered_map<std::string, Group> groups;
    std::vector<std::shared_ptr<SourceLink>> sources;
    std::deque<Upload> uploads;
    std::vector<Parked> parked;
    std::vector<Parked> resuming;
    std::vector<std::shared_ptr<Reading>> parkedReadings;
    std::uint64_t typesAdded = 0;

    // Whether a type of a plugin hands out the value of a kind, before which no load looks for one.
    bool kindsShared = false;
    std::uint64_t loadsApart = 0;
    std::vector<std::string> restoring;
    double uploadBudget = kDefaultUploadBudget;
    core::LifetimeSource lifetime;
    std::shared_ptr<Publisher> publisher;
    std::shared_ptr<Releases> releases;
};

} // namespace haylen::assets
