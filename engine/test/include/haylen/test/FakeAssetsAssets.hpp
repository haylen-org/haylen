// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `0e80c368e137b711e0d254feb98a6f38aab64e88e9beeba56eeae6ddcba9f09d`.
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
