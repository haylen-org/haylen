// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `741d2b8709cea3c67a6589b8a43acc3ff8c7b08182fa2964f3c5fe8ce2632d6b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/ExtensionReader3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.gltf.ExtensionReader3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGltfExtensionReader3D final : public haylen::gltf::ExtensionReader3DProvider {
  public:
    struct Answers {
        std::function<void(const haylen::gltf::ExtensionReader3DClient::Use& use, haylen::gltf::ExtensionDocument3DClient document)> read;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void read(const haylen::gltf::ExtensionReader3DClient::Use& use, haylen::gltf::ExtensionDocument3DClient document) override {
        calls.emplace_back("read");
        if (answers.read) {
            answers.read(use, document);
        }
    }
};

} // namespace haylen::test
