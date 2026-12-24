// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `3d66b1099ca519c1414e18669d28ad505b82d383cfdc8961f4303c39d732b379`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/SnapshotStoresProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.SnapshotStores`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreSnapshotStores final : public haylen::core::SnapshotStoresProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(HaylenOwner owner, const haylen::core::SnapshotStoresClient::Options& options)> create;
        std::function<void(HaylenHandle store)> release;
        std::function<HaylenHandle(HaylenHandle store, std::string_view name, haylen::core::SnapshotPartClient part, HaylenOwner owner)> add;
        std::function<void(HaylenHandle store, HaylenHandle part)> remove;
        std::function<std::uint64_t(HaylenHandle store, std::uint64_t step)> save;
        std::function<void(HaylenHandle store, std::uint64_t step)> restore;
        std::function<void(HaylenHandle store, std::uint64_t before)> discard;
        std::function<std::uint64_t(HaylenHandle store, std::uint64_t step)> getHash;
        std::function<void(HaylenHandle store, std::uint64_t step, HaylenSink hashes)> getHashes;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle create(HaylenOwner owner, const haylen::core::SnapshotStoresClient::Options& options) override {
        calls.emplace_back("create");
        if (answers.create) {
            return answers.create(owner, options);
        }
        return {};
    }

    void release(HaylenHandle store) override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release(store);
        }
    }

    [[nodiscard]] HaylenHandle add(HaylenHandle store, std::string_view name, haylen::core::SnapshotPartClient part, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(store, name, part, owner);
        }
        return {};
    }

    void remove(HaylenHandle store, HaylenHandle part) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(store, part);
        }
    }

    [[nodiscard]] std::uint64_t save(HaylenHandle store, std::uint64_t step) override {
        calls.emplace_back("save");
        if (answers.save) {
            return answers.save(store, step);
        }
        return {};
    }

    void restore(HaylenHandle store, std::uint64_t step) override {
        calls.emplace_back("restore");
        if (answers.restore) {
            answers.restore(store, step);
        }
    }

    void discard(HaylenHandle store, std::uint64_t before) override {
        calls.emplace_back("discard");
        if (answers.discard) {
            answers.discard(store, before);
        }
    }

    [[nodiscard]] std::uint64_t getHash(HaylenHandle store, std::uint64_t step) override {
        calls.emplace_back("getHash");
        if (answers.getHash) {
            return answers.getHash(store, step);
        }
        return {};
    }

    void getHashes(HaylenHandle store, std::uint64_t step, HaylenSink hashes) override {
        calls.emplace_back("getHashes");
        if (answers.getHashes) {
            answers.getHashes(store, step, hashes);
        }
    }
};

} // namespace haylen::test
