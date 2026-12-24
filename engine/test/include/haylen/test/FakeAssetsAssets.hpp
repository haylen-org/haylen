// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `22a6d37388314380bbdd838fd2beef3b8bd185d6cc38db0dbf0f507e151770b3`.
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
};

} // namespace haylen::test
