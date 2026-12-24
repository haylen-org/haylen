// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `f78473b1a1f0940d032ac90a7dd3d80c988f15fb3d05664b89aed15fbc76977b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/assets/AssetProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.assets.Asset`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAssetsAsset final : public haylen::assets::AssetProvider {
  public:
    struct Answers {
        std::function<void(HaylenSink dependencies)> listDependencies;
        std::function<void()> finalize;
        std::function<void(haylen::io::PackageReaderClient file, const haylen::assets::AssetClient::Request& request)> reload;
        std::function<HaylenInstance()> getValue;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void listDependencies(HaylenSink dependencies) override {
        calls.emplace_back("listDependencies");
        if (answers.listDependencies) {
            answers.listDependencies(dependencies);
            return;
        }
        haylen::assets::AssetProvider::listDependencies(dependencies);
    }

    void finalize() override {
        calls.emplace_back("finalize");
        if (answers.finalize) {
            answers.finalize();
            return;
        }
        haylen::assets::AssetProvider::finalize();
    }

    void reload(haylen::io::PackageReaderClient file, const haylen::assets::AssetClient::Request& request) override {
        calls.emplace_back("reload");
        if (answers.reload) {
            answers.reload(file, request);
            return;
        }
        haylen::assets::AssetProvider::reload(file, request);
    }

    [[nodiscard]] HaylenInstance getValue() noexcept override {
        calls.emplace_back("getValue");
        if (answers.getValue) {
            return answers.getValue();
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
