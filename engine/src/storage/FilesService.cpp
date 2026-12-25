#include "storage/FilesService.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractFailure.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/Owners.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::storage {

void FilesService::start(UserStorage& files, const core::Owners& value) noexcept {
    storage = &files;
    owners = value;
}

void FilesService::stop() {
    alive.end();
    callbacks.clear();
}

void FilesService::read(std::string_view path, HaylenOwner owner, HaylenCallback answer) {
    using Bytes = std::optional<std::vector<std::uint8_t>>;
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        const auto work = [files = storage, file = readPath(path)] { return files->exists(file) ? Bytes(files->read(file)) : std::nullopt; };
        static_cast<void>(storage->queue(work, [this, pending](const core::Result<Bytes>& result) {
            const auto failure = core::ContractFailure::of(result);
            const bool found = result.isOk() && result.getValue().has_value();
            const std::span<const std::byte> bytes = found ? std::as_bytes(std::span(*result.getValue())) : std::span<const std::byte>{};
            callbacks.answer(pending, FilesClient::Content{.found = found, .bytes = bytes, .code = failure.code, .message = failure.message});
        }, UserStorage::Durability::Atomic, alive.getLifetime()));
    });
    // clang-format on
}

void FilesService::write(std::string_view path, std::span<const std::byte> bytes, const FilesClient::WriteOptions& options, HaylenCallback answer) {
    const UserStorage::Durability durability = options.durable ? UserStorage::Durability::Durable : UserStorage::Durability::Atomic;
    // clang-format off
    callbacks.begin(answer, *owners, options.owner, [&](HaylenHandle pending) {
        const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
        const auto work = [files = storage, file = readPath(path), copied = std::vector<std::uint8_t>(first, first + bytes.size()), durability] {
            files->write(file, copied, durability);
        };
        static_cast<void>(storage->queue(work, [this, pending](const core::Result<void>& result) {
            const auto failure = core::ContractFailure::of(result);
            callbacks.answer(pending, FilesClient::Written{.code = failure.code, .message = failure.message});
        }, durability, alive.getLifetime()));
    });
    // clang-format on
}

void FilesService::remove(std::string_view path, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        static_cast<void>(storage->removeAsync(readPath(path), [this, pending](const core::Result<bool>& result) {
            const auto failure = core::ContractFailure::of(result);
            callbacks.answer(pending, FilesClient::Removed{.removed = result.isOk() && result.getValue(), .code = failure.code, .message = failure.message});
        }, alive.getLifetime()));
    });
    // clang-format on
}

void FilesService::list(std::string_view folder, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *owners, owner, [&](HaylenHandle pending) {
        static_cast<void>(storage->listAsync(readFolder(folder), [this, pending](const core::Result<std::vector<std::string>>& result) {
            const auto failure = core::ContractFailure::of(result);
            std::vector<HaylenString> paths;
            if (result.isOk()) {
                std::ranges::transform(result.getValue(), std::back_inserter(paths), [](const std::string& path) { return core::ContractValues::toC(path); });
            }

            callbacks.answer(pending, FilesClient::Listing{.paths = paths, .code = failure.code, .message = failure.message});
        }, alive.getLifetime()));
    });
    // clang-format on
}

std::string FilesService::readPath(std::string_view path) {
    std::string file = readFolder(path);
    if (file.empty()) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A file of the storage needs a path, such as \"replays/last.bin\".");
    }

    return file;
}

std::string FilesService::readFolder(std::string_view folder) {
    return ContractRefusal::run([folder] { return io::Path::normalize(folder); });
}

} // namespace haylen::storage
