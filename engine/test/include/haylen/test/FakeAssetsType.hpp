// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `9837ba95cc1bffbc6724111ee6f41b0bffd37e969098eda06f3d06dde602cafc`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/assets/TypeProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.assets.Type`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAssetsType final : public haylen::assets::TypeProvider {
  public:
    struct Answers {
        std::function<haylen::assets::TypeClient::Description()> describe;
        std::function<void(HaylenSink extensions)> listExtensions;
        std::function<void(HaylenSink options)> listOptions;
        std::function<haylen::assets::AssetClient(haylen::io::PackageReaderClient file, const haylen::assets::AssetClient::Request& request)> decode;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::assets::TypeClient::Description describe() noexcept override {
        calls.emplace_back("describe");
        if (answers.describe) {
            return answers.describe();
        }
        return {};
    }

    void listExtensions(HaylenSink extensions) noexcept override {
        calls.emplace_back("listExtensions");
        if (answers.listExtensions) {
            answers.listExtensions(extensions);
            return;
        }
        haylen::assets::TypeProvider::listExtensions(extensions);
    }

    void listOptions(HaylenSink options) noexcept override {
        calls.emplace_back("listOptions");
        if (answers.listOptions) {
            answers.listOptions(options);
            return;
        }
        haylen::assets::TypeProvider::listOptions(options);
    }

    [[nodiscard]] haylen::assets::AssetClient decode(haylen::io::PackageReaderClient file, const haylen::assets::AssetClient::Request& request) override {
        calls.emplace_back("decode");
        if (answers.decode) {
            return answers.decode(file, request);
        }
        return {};
    }
};

} // namespace haylen::test
