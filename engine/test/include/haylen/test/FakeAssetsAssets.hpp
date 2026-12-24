// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `28c8093aa8e52bffb79199b6485bd6b0e09c5725e47332c60a15353ff91f3024`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/assets/AssetsProvider.hpp"
#include "haylen/core/ContractCallback.hpp"

namespace haylen::test {

// A fake of the service `haylen.assets.Assets`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAssetsAssets final : public haylen::assets::AssetsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner)> load;
        std::function<void(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner, HaylenCallback loaded)> preload;
        std::function<HaylenHandle(std::string_view type, std::string_view name, std::span<const std::byte> bytes, const haylen::core::Variant& options, HaylenOwner owner)> decode;
        std::function<void(HaylenHandle asset)> release;
        std::function<HaylenInstance(HaylenHandle asset)> getValue;
        std::function<void(std::string_view group, std::span<const HaylenAssetsAssetsGroupEntry> entries)> defineGroup;
        std::function<void(std::string_view group, HaylenOwner owner, HaylenCallback events)> preloadGroup;
        std::function<void(std::string_view group)> unloadGroup;
        std::function<void(HaylenSink groups)> listGroups;
        std::function<haylen::assets::AssetsClient::Group(std::string_view group)> getGroup;
        std::function<void(std::string_view group, HaylenSink paths)> listGroupPaths;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle load(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner) override {
        calls.emplace_back("load");
        if (answers.load) {
            return answers.load(type, path, options, owner);
        }
        return {};
    }

    void preload(std::string_view type, std::string_view path, const haylen::core::Variant& options, HaylenOwner owner, HaylenCallback loaded) override {
        calls.emplace_back("preload");
        if (answers.preload) {
            answers.preload(type, path, options, owner, loaded);
            return;
        }
        haylen::core::ContractCallback(loaded).release();
    }

    [[nodiscard]] HaylenHandle decode(std::string_view type, std::string_view name, std::span<const std::byte> bytes, const haylen::core::Variant& options, HaylenOwner owner) override {
        calls.emplace_back("decode");
        if (answers.decode) {
            return answers.decode(type, name, bytes, options, owner);
        }
        return {};
    }

    void release(HaylenHandle asset) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(asset);
        }
    }

    [[nodiscard]] HaylenInstance getValue(HaylenHandle asset) override {
        calls.emplace_back("getValue");
        if (answers.getValue) {
            return answers.getValue(asset);
        }
        return {};
    }

    void defineGroup(std::string_view group, std::span<const HaylenAssetsAssetsGroupEntry> entries) override {
        calls.emplace_back("defineGroup");
        if (answers.defineGroup) {
            answers.defineGroup(group, entries);
        }
    }

    void preloadGroup(std::string_view group, HaylenOwner owner, HaylenCallback events) override {
        calls.emplace_back("preloadGroup");
        if (answers.preloadGroup) {
            answers.preloadGroup(group, owner, events);
            return;
        }
        haylen::core::ContractCallback(events).release();
    }

    void unloadGroup(std::string_view group) override {
        calls.emplace_back("unloadGroup");
        if (answers.unloadGroup) {
            answers.unloadGroup(group);
        }
    }

    void listGroups(HaylenSink groups) override {
        calls.emplace_back("listGroups");
        if (answers.listGroups) {
            answers.listGroups(groups);
        }
    }

    [[nodiscard]] haylen::assets::AssetsClient::Group getGroup(std::string_view group) override {
        calls.emplace_back("getGroup");
        if (answers.getGroup) {
            return answers.getGroup(group);
        }
        return {};
    }

    void listGroupPaths(std::string_view group, HaylenSink paths) override {
        calls.emplace_back("listGroupPaths");
        if (answers.listGroupPaths) {
            answers.listGroupPaths(group, paths);
        }
    }
};

} // namespace haylen::test
