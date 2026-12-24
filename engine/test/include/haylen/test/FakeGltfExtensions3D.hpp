// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `107dfeadd865959e8da752f17c8f626f08def8a8f9d4a6de46f7ba0a5351f73a`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/gltf/Extensions3DProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.gltf.Extensions3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGltfExtensions3D final : public haylen::gltf::Extensions3DProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::gltf::ExtensionReader3DClient reader, HaylenOwner owner)> add;
        std::function<void(HaylenHandle extension)> remove;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    HaylenHandle add(std::string_view name, haylen::gltf::ExtensionReader3DClient reader, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, reader, owner);
        }
        return {};
    }

    void remove(HaylenHandle extension) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(extension);
        }
    }
};

} // namespace haylen::test
