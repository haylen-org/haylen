// The command "haylen engine contract" generates this file from `engine/contract/graphics.json`, and the digest of the rest of the file is `b2e56714102de400ad00d039f9c24f9aea942ae437e139bef3dde1368bf1ff33`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/graphics/FrameSourcesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.graphics.FrameSources`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeGraphicsFrameSources final : public haylen::graphics::FrameSourcesProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(haylen::graphics::FrameSourceClient source, HaylenOwner owner)> add;
        std::function<void(HaylenHandle source)> remove;
        std::function<std::uint64_t(HaylenHandle source, std::uint64_t entry, std::int32_t order)> addEntry;
        std::function<void(HaylenHandle source, std::uint64_t entry)> addOffscreenEntry;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(haylen::graphics::FrameSourceClient source, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(source, owner);
        }
        return {};
    }

    void remove(HaylenHandle source) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(source);
        }
    }

    [[nodiscard]] std::uint64_t addEntry(HaylenHandle source, std::uint64_t entry, std::int32_t order) override {
        calls.emplace_back("addEntry");
        if (answers.addEntry) {
            return answers.addEntry(source, entry, order);
        }
        return {};
    }

    void addOffscreenEntry(HaylenHandle source, std::uint64_t entry) override {
        calls.emplace_back("addOffscreenEntry");
        if (answers.addOffscreenEntry) {
            answers.addOffscreenEntry(source, entry);
        }
    }
};

} // namespace haylen::test
