// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `26ffd31688ce7b07348de18908850cb7df78146f5e1a95dcc6530a23c4ba8295`.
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
        }
    }

    void finalize() override {
        calls.emplace_back("finalize");
        if (answers.finalize) {
            answers.finalize();
        }
    }

    void reload(haylen::io::PackageReaderClient file, const haylen::assets::AssetClient::Request& request) override {
        calls.emplace_back("reload");
        if (answers.reload) {
            answers.reload(file, request);
        }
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
