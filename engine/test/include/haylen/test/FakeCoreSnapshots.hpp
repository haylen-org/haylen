// The command "haylen engine contract" generates this file from `engine/contract/core.json`, and the digest of the rest of the file is `1a23380dc8e3076f1457a6d78739f22e2df02ee64cca08f18d819c275463c298`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/core/SnapshotsProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.core.Snapshots`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeCoreSnapshots final : public haylen::core::SnapshotsProvider {
  public:
    struct Answers {
        std::function<HaylenHandle(std::string_view name, haylen::core::SnapshotPartClient part, HaylenOwner owner)> add;
        std::function<void(HaylenHandle part)> remove;
        std::function<std::uint64_t(std::uint64_t step)> save;
        std::function<void(std::uint64_t step)> restore;
        std::function<void(std::uint64_t before)> discard;
        std::function<std::uint64_t(std::uint64_t step)> getHash;
        std::function<void(std::uint64_t step, HaylenSink hashes)> getHashes;
        std::function<void(bool value)> setResimulating;
        std::function<bool()> isResimulating;
        std::function<void(bool value)> setSimulating;
        std::function<bool()> isSimulating;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] HaylenHandle add(std::string_view name, haylen::core::SnapshotPartClient part, HaylenOwner owner) override {
        calls.emplace_back("add");
        if (answers.add) {
            return answers.add(name, part, owner);
        }
        return {};
    }

    void remove(HaylenHandle part) override {
        calls.emplace_back("remove");
        if (answers.remove) {
            answers.remove(part);
        }
    }

    [[nodiscard]] std::uint64_t save(std::uint64_t step) override {
        calls.emplace_back("save");
        if (answers.save) {
            return answers.save(step);
        }
        return {};
    }

    void restore(std::uint64_t step) override {
        calls.emplace_back("restore");
        if (answers.restore) {
            answers.restore(step);
        }
    }

    void discard(std::uint64_t before) override {
        calls.emplace_back("discard");
        if (answers.discard) {
            answers.discard(before);
        }
    }

    [[nodiscard]] std::uint64_t getHash(std::uint64_t step) override {
        calls.emplace_back("getHash");
        if (answers.getHash) {
            return answers.getHash(step);
        }
        return {};
    }

    void getHashes(std::uint64_t step, HaylenSink hashes) override {
        calls.emplace_back("getHashes");
        if (answers.getHashes) {
            answers.getHashes(step, hashes);
        }
    }

    void setResimulating(bool value) override {
        calls.emplace_back("setResimulating");
        if (answers.setResimulating) {
            answers.setResimulating(value);
        }
    }

    [[nodiscard]] bool isResimulating() noexcept override {
        calls.emplace_back("isResimulating");
        if (answers.isResimulating) {
            return answers.isResimulating();
        }
        return {};
    }

    void setSimulating(bool value) noexcept override {
        calls.emplace_back("setSimulating");
        if (answers.setSimulating) {
            answers.setSimulating(value);
        }
    }

    [[nodiscard]] bool isSimulating() noexcept override {
        calls.emplace_back("isSimulating");
        if (answers.isSimulating) {
            return answers.isSimulating();
        }
        return {};
    }
};

} // namespace haylen::test
