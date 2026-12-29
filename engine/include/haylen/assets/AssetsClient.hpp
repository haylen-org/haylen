// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `2e9eb3039e85c2cf99710430e0dbe080ba13ef9afefb43181f471ba71249fa22`.
#pragma once

#include <array>
#include <cstddef>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAssets.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Variant.hpp"

namespace haylen::assets {

// The client of the service `haylen.assets.Assets`, which calls the table of its provider. The loads of assets of every type by their paths relative to the content folder, which share the cache, the delivery of the content and the reloads of development with the loads of scripts and of the engine, so a plugin holds an asset that a script loaded as the same asset.
class AssetsClient final {
  public:
    // What a preload of a group tells.
    enum class GroupEventKind : std::uint32_t {
        Progress,
        Loaded,
    };

    // How a load in the background ended.
    struct Loaded {
        static constexpr std::uint64_t kType = HAYLEN_ASSETS_ASSETS_LOADED_TYPE;
        static constexpr std::string_view kTypeName = "haylen.assets.Assets.Loaded";

        HaylenHandle asset{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsAssetsLoaded toC(const Loaded& value) noexcept {
            HaylenAssetsAssetsLoaded result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.asset = value.asset;
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static Loaded fromC(const HaylenAssetsAssetsLoaded& value) noexcept {
            Loaded result;
            result.asset = value.asset;
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // What a group holds, one file or every file of a folder.
    struct GroupEntry {
        static constexpr std::uint64_t kType = HAYLEN_ASSETS_ASSETS_GROUP_ENTRY_TYPE;
        static constexpr std::string_view kTypeName = "haylen.assets.Assets.GroupEntry";

        std::string_view path{};
        std::string_view type{};
        haylen::core::Variant options{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsAssetsGroupEntry toC(const GroupEntry& value) {
            HaylenAssetsAssetsGroupEntry result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.path = haylen::core::ContractValues::toC(value.path);
            result.type = haylen::core::ContractValues::toC(value.type);
            result.options = haylen::core::ContractValues::toC(value.options);
            return result;
        }
        [[nodiscard]] static GroupEntry fromC(const HaylenAssetsAssetsGroupEntry& value) {
            GroupEntry result;
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.options = haylen::core::ContractValues::fromC(value.options);
            result.next = value.header.next;
            return result;
        }
    };

    // An asset of a group that did not load.
    struct GroupFailure {
        static constexpr std::uint64_t kType = HAYLEN_ASSETS_ASSETS_GROUP_FAILURE_TYPE;
        static constexpr std::string_view kTypeName = "haylen.assets.Assets.GroupFailure";

        std::string_view type{};
        std::string_view path{};
        std::string_view code{};
        std::string_view message{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsAssetsGroupFailure toC(const GroupFailure& value) noexcept {
            HaylenAssetsAssetsGroupFailure result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.type = haylen::core::ContractValues::toC(value.type);
            result.path = haylen::core::ContractValues::toC(value.path);
            result.code = haylen::core::ContractValues::toC(value.code);
            result.message = haylen::core::ContractValues::toC(value.message);
            return result;
        }
        [[nodiscard]] static GroupFailure fromC(const HaylenAssetsAssetsGroupFailure& value) noexcept {
            GroupFailure result;
            result.type = haylen::core::ContractValues::fromC(value.type);
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.code = haylen::core::ContractValues::fromC(value.code);
            result.message = haylen::core::ContractValues::fromC(value.message);
            result.next = value.header.next;
            return result;
        }
    };

    // One event of the preload of a group, which stays valid while the callback runs.
    struct GroupEvent {
        static constexpr std::uint64_t kType = HAYLEN_ASSETS_ASSETS_GROUP_EVENT_TYPE;
        static constexpr std::string_view kTypeName = "haylen.assets.Assets.GroupEvent";

        AssetsClient::GroupEventKind kind{};
        float progress{};
        std::span<const HaylenAssetsAssetsGroupFailure> failures{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsAssetsGroupEvent toC(const GroupEvent& value) noexcept {
            HaylenAssetsAssetsGroupEvent result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = static_cast<std::uint32_t>(value.kind);
            result.progress = value.progress;
            result.failures = value.failures.data();
            result.failuresCount = value.failures.size();
            return result;
        }
        [[nodiscard]] static GroupEvent fromC(const HaylenAssetsAssetsGroupEvent& value) noexcept {
            GroupEvent result;
            result.kind = static_cast<AssetsClient::GroupEventKind>(value.kind);
            result.progress = value.progress;
            result.failures = value.failuresCount == 0 ? std::span<const HaylenAssetsAssetsGroupFailure>() : std::span<const HaylenAssetsAssetsGroupFailure>(value.failures, value.failuresCount);
            result.next = value.header.next;
            return result;
        }
    };

    // A group of assets and how far it is.
    struct Group {
        static constexpr std::uint64_t kType = HAYLEN_ASSETS_ASSETS_GROUP_TYPE;
        static constexpr std::string_view kTypeName = "haylen.assets.Assets.Group";

        std::string_view name{};
        bool loaded{};
        float progress{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsAssetsGroup toC(const Group& value) noexcept {
            HaylenAssetsAssetsGroup result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.name = haylen::core::ContractValues::toC(value.name);
            result.loaded = value.loaded;
            result.progress = value.progress;
            return result;
        }
        [[nodiscard]] static Group fromC(const HaylenAssetsAssetsGroup& value) noexcept {
            Group result;
            result.name = haylen::core::ContractValues::fromC(value.name);
            result.loaded = value.loaded;
            result.progress = value.progress;
            result.next = value.header.next;
            return result;
        }
    };

    // The path of one asset of a group.
    struct GroupPath {
        static constexpr std::uint64_t kType = HAYLEN_ASSETS_ASSETS_GROUP_PATH_TYPE;
        static constexpr std::string_view kTypeName = "haylen.assets.Assets.GroupPath";

        std::string_view path{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenAssetsAssetsGroupPath toC(const GroupPath& value) noexcept {
            HaylenAssetsAssetsGroupPath result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.path = haylen::core::ContractValues::toC(value.path);
            return result;
        }
        [[nodiscard]] static GroupPath fromC(const HaylenAssetsAssetsGroupPath& value) noexcept {
            GroupPath result;
            result.path = haylen::core::ContractValues::fromC(value.path);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.assets.Assets";

    AssetsClient() = default;
    explicit AssetsClient(HaylenObject object) noexcept : table(static_cast<const HaylenAssetsAssetsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    [[nodiscard]] HaylenHandle load(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->load(self, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(path), haylen::core::ContractValues::toC(options), owner, &result, failure.getError());
        failure.check(code, kName, "load");
        return result;
    }

    void preload(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner, HaylenCallback loaded) const {
        // clang-format off
        haylen::core::ContractArguments::Handover handed([&]() noexcept {
            haylen::core::ContractArguments::release(loaded);
        });
        // clang-format on
        const auto optionsValue = haylen::core::ContractValues::toC(options);
        haylen::core::ContractGuard::Collector failure;
        handed.pass();
        const HaylenResult code = table->preload(self, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(path), optionsValue, owner, loaded, failure.getError());
        failure.check(code, kName, "preload");
    }

    [[nodiscard]] HaylenHandle decode(std::string_view type, std::string_view name, std::span<const std::byte> bytes, const haylen::core::Variant& options, HaylenOwner owner) const {
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->decode(self, haylen::core::ContractValues::toC(type), haylen::core::ContractValues::toC(name), haylen::core::ContractValues::toC(bytes), haylen::core::ContractValues::toC(options), owner, &result, failure.getError());
        failure.check(code, kName, "decode");
        return result;
    }

    void release(HaylenHandle asset) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->release(self, asset, failure.getError());
        failure.check(code, kName, "release");
    }

    [[nodiscard]] HaylenInstance getValue(HaylenHandle asset) const {
        HaylenInstance result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getValue(self, asset, &result, failure.getError());
        failure.check(code, kName, "getValue");
        return result;
    }

    void defineGroup(std::string_view group, std::span<const HaylenAssetsAssetsGroupEntry> entries) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->defineGroup(self, haylen::core::ContractValues::toC(group), entries.data(), entries.size(), failure.getError());
        failure.check(code, kName, "defineGroup");
    }

    void preloadGroup(std::string_view group, HaylenOwner owner, HaylenCallback events) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->preloadGroup(self, haylen::core::ContractValues::toC(group), owner, events, failure.getError());
        failure.check(code, kName, "preloadGroup");
    }

    void unloadGroup(std::string_view group) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->unloadGroup(self, haylen::core::ContractValues::toC(group), failure.getError());
        failure.check(code, kName, "unloadGroup");
    }

    void listGroups(HaylenSink groups) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listGroups(self, groups, failure.getError());
        failure.check(code, kName, "listGroups");
    }

    [[nodiscard]] AssetsClient::Group getGroup(std::string_view group) const {
        HaylenAssetsAssetsGroup result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getGroup(self, haylen::core::ContractValues::toC(group), &result, failure.getError());
        failure.check(code, kName, "getGroup");
        return AssetsClient::Group::fromC(result);
    }

    void listGroupPaths(std::string_view group, HaylenSink paths) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->listGroupPaths(self, haylen::core::ContractValues::toC(group), paths, failure.getError());
        failure.check(code, kName, "listGroupPaths");
    }

  private:
    const HaylenAssetsAssetsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::assets

namespace haylen::core {

template <> struct EnumNames<haylen::assets::AssetsClient::GroupEventKind> : EnumTable<haylen::assets::AssetsClient::GroupEventKind> {
    static constexpr std::array<Entry, 2> kNames{{{"progress", Value::Progress}, {"loaded", Value::Loaded}}};
};

} // namespace haylen::core
