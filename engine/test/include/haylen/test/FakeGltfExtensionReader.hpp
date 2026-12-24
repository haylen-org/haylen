// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `9416390fd4bb51aa6ecda275c89c1693d395cae882cff8b9bf06b447da606e0d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/ExtensionReaderProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gltf.ExtensionReader`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGltfExtensionReader final : public haylen::gltf::ExtensionReaderProvider {
  public:
    struct Answers {
        std::function<void(const haylen::gltf::ExtensionReaderClient::Use& use, haylen::gltf::ExtensionDocumentClient document)> read;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void read(const haylen::gltf::ExtensionReaderClient::Use& use, haylen::gltf::ExtensionDocumentClient document) override {
        calls.emplace_back("read");
        if (answers.read) {
            answers.read(use, document);
        }
    }
};

} // namespace haylen::test
