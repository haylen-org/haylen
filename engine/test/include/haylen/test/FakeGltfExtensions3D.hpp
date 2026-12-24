// The command "haylen engine contract" generates this file from `engine/contract/gltf.json`, and the digest of the rest of the file is `6a90359a4a3edd6efc46129284ec93fe226ed85818e0b3fef7db23694692cf6f`.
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

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::gltf::ExtensionReader3DClient reader, HaylenOwner owner) override {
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
