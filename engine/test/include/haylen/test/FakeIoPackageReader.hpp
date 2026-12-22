// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `e408f624188512aa0ed513d23bcb154db1616892598b560a27f6066bf4ab0fe3`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/io/PackageReaderProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.io.PackageReader`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeIoPackageReader final : public haylen::io::PackageReaderProvider {
  public:
    struct Answers {
        std::function<std::uint64_t()> getSize;
        std::function<std::uint64_t(std::uint64_t offset, varn_dataview* target)> read;
        std::function<bool(std::uint64_t offset)> isWaiting;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    [[nodiscard]] std::uint64_t getSize() noexcept override {
        calls.emplace_back("getSize");
        if (answers.getSize) {
            return answers.getSize();
        }
        return {};
    }

    [[nodiscard]] std::uint64_t read(std::uint64_t offset, varn_dataview* target) override {
        calls.emplace_back("read");
        if (answers.read) {
            return answers.read(offset, target);
        }
        return {};
    }

    [[nodiscard]] bool isWaiting(std::uint64_t offset) noexcept override {
        calls.emplace_back("isWaiting");
        if (answers.isWaiting) {
            return answers.isWaiting(offset);
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
