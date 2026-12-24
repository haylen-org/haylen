// The command "haylen engine contract" generates this file from `engine/contract/assets.json`, and the digest of the rest of the file is `478d15a71133a9390f866b339f0a63b7e77963d261b1165c64df929d73d151c4`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/assets/ConverterProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.assets.Converter`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeAssetsConverter final : public haylen::assets::ConverterProvider {
  public:
    struct Answers {
        std::function<void(haylen::io::PackageReaderClient file, const haylen::assets::AssetClient::Request& request, HaylenSink chunks)> convert;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void convert(haylen::io::PackageReaderClient file, const haylen::assets::AssetClient::Request& request, HaylenSink chunks) override {
        calls.emplace_back("convert");
        if (answers.convert) {
            answers.convert(file, request, chunks);
        }
    }
};

} // namespace haylen::test
