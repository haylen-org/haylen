// The command "haylen engine contract" generates this file from `engine/contract/procedural3d.json`, and the digest of the rest of the file is `c7286109f7690031f5861fa2ff752446b5e9b50a3b4463bdee510fa3083ef330`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/procedural/Boolean3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.procedural3d.Boolean3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeProcedural3DBoolean3D final : public haylen::procedural3d::Boolean3DProvider {
  public:
    struct Answers {
        std::function<void(const haylen::procedural3d::Boolean3DClient::Solid& first, const haylen::procedural3d::Boolean3DClient::Solid& second, haylen::procedural3d::Boolean3DClient::Operation operation, HaylenSink points, HaylenSink faces)> combine;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void combine(const haylen::procedural3d::Boolean3DClient::Solid& first, const haylen::procedural3d::Boolean3DClient::Solid& second, haylen::procedural3d::Boolean3DClient::Operation operation, HaylenSink points, HaylenSink faces) override {
        calls.emplace_back("combine");
        if (answers.combine) {
            answers.combine(first, second, operation, points, faces);
        }
    }
};

} // namespace haylen::test
