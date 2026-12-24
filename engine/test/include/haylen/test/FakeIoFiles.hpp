// The command "haylen engine contract" generates this file from `engine/contract/io.json`, and the digest of the rest of the file is `009ebd6551a2da429974ded772bc2c40ef6100b50c4cbeeb675bfa7b4960c63b`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/io/FilesProvider.hpp"

namespace haylen::test {

// A fake of the service `haylen.io.Files`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakeIoFiles final : public haylen::io::FilesProvider {
  public:
    struct Answers {
        std::function<bool(std::string_view path)> exists;
        std::function<std::uint64_t(std::string_view path)> getSize;
        std::function<haylen::io::PackageReaderClient(std::string_view path)> open;
        std::function<void(std::string_view folder, HaylenSink files)> list;
        std::function<haylen::io::PackageClient()> getPackage;
    };

    Answers answers;
    std::vector<std::string_view> calls;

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

    void list(std::string_view folder, HaylenSink files) override {
        calls.emplace_back("list");
        if (answers.list) {
            answers.list(folder, files);
        }
    }

    [[nodiscard]] haylen::io::PackageClient getPackage() override {
        calls.emplace_back("getPackage");
        if (answers.getPackage) {
            return answers.getPackage();
        }
        return {};
    }
};

} // namespace haylen::test
