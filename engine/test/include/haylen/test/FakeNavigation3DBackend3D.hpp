// The command "haylen engine contract" generates this file from `engine/contract/navigation3d.json`, and the digest of the rest of the file is `44f2d5e2ad67311ff4b88b8e22000db9c805b3f7bb7dffceac471a8af7f0a2ea`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/navigation/Backend3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.navigation3d.Backend3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeNavigation3DBackend3D final : public haylen::navigation3d::Backend3DProvider {
  public:
    struct Answers {
        std::function<std::string_view()> getName;
        std::function<haylen::navigation3d::NavigationCapabilities3D()> getCapabilities;
        std::function<haylen::navigation3d::NavMesh3DClient(const haylen::navigation3d::NavGeometry3D& geometry, const haylen::navigation3d::BakeSettings3D& settings)> bake;
        std::function<haylen::navigation3d::NavMesh3DClient(std::span<const std::byte> bytes, std::string_view file)> decode;
    };

    FakeNavigation3DBackend3D() : Backend3DProvider(this) {}

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::string_view getName() noexcept override {
        calls.emplace_back("getName");
        if (answers.getName) {
            return answers.getName();
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::NavigationCapabilities3D getCapabilities() noexcept override {
        calls.emplace_back("getCapabilities");
        if (answers.getCapabilities) {
            return answers.getCapabilities();
        }
        return haylen::navigation3d::Backend3DProvider::getCapabilities();
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient bake(const haylen::navigation3d::NavGeometry3D& geometry, const haylen::navigation3d::BakeSettings3D& settings) override {
        calls.emplace_back("bake");
        if (answers.bake) {
            return answers.bake(geometry, settings);
        }
        return {};
    }

    [[nodiscard]] haylen::navigation3d::NavMesh3DClient decode(std::span<const std::byte> bytes, std::string_view file) override {
        calls.emplace_back("decode");
        if (answers.decode) {
            return answers.decode(bytes, file);
        }
        return haylen::navigation3d::Backend3DProvider::decode(bytes, file);
    }
};

} // namespace haylen::test
