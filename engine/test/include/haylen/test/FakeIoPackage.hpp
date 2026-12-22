// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `21956aec90efc173f704ee6211e8a70187c6f2af5b45bebaec32554435d3d43d`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/io/PackageProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.io.Package`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeIoPackage final : public haylen::io::PackageProvider {
  public:
    struct Answers {
        std::function<void(std::string_view directory, HaylenSink files)> list;
        std::function<bool(std::string_view path)> exists;
        std::function<std::uint64_t(std::string_view path)> getSize;
        std::function<haylen::io::PackageReaderClient(std::string_view path)> open;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void list(std::string_view directory, HaylenSink files) override {
        calls.emplace_back("list");
        if (answers.list) {
            answers.list(directory, files);
        }
    }

    [[nodiscard]] bool exists(std::string_view path) override {
        calls.emplace_back("exists");
        if (answers.exists) {
            return answers.exists(path);
        }
        return {};
    }

    [[nodiscard]] std::uint64_t getSize(std::string_view path) override {
        calls.emplace_back("getSize");
        if (answers.getSize) {
            return answers.getSize(path);
        }
        return {};
    }

    [[nodiscard]] haylen::io::PackageReaderClient open(std::string_view path) override {
        calls.emplace_back("open");
        if (answers.open) {
            return answers.open(path);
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
