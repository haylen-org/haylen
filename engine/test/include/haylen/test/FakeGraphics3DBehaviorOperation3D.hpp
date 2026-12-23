// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `906d4ef83e114355b81197019e0f46dbd7737b972b243afd4ab4e59755e9a1c8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/graphics/BehaviorOperation3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.graphics3d.BehaviorOperation3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphics3DBehaviorOperation3D final : public haylen::graphics3d::BehaviorOperation3DProvider {
  public:
    struct Answers {
        std::function<haylen::graphics3d::BehaviorOperation3DClient::Node(HaylenSink sockets, const haylen::graphics3d::BehaviorOperation3DClient::Options& options)> create;
        std::function<void(std::uint64_t node, haylen::graphics3d::BehaviorCall3DClient call)> evaluate;
        std::function<void(std::uint64_t node, haylen::graphics3d::BehaviorCall3DClient call, const haylen::graphics3d::BehaviorOperation3DClient::Activation& activation)> activate;
        std::function<void(std::uint64_t node)> destroy;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] haylen::graphics3d::BehaviorOperation3DClient::Node create(HaylenSink sockets, const haylen::graphics3d::BehaviorOperation3DClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(sockets, options);
        }
        return {};
    }

    void evaluate(std::uint64_t node, haylen::graphics3d::BehaviorCall3DClient call) override {
        calls.emplace_back("evaluate");
        if (answers.evaluate) {
            answers.evaluate(node, call);
        }
    }

    void activate(std::uint64_t node, haylen::graphics3d::BehaviorCall3DClient call, const haylen::graphics3d::BehaviorOperation3DClient::Activation& activation) override {
        calls.emplace_back("activate");
        if (answers.activate) {
            answers.activate(node, call, activation);
        }
    }

    void destroy(std::uint64_t node) noexcept override {
        calls.emplace_back("destroy");
        if (answers.destroy) {
            answers.destroy(node);
        }
    }
};

} // namespace haylen::test
