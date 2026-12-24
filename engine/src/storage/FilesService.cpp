#include "storage/FilesService.hpp"

#include <algorithm>
#include <cstdint>
#include <iterator>
#include <optional>
#include <variant>
#include <vector>

#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/storage/UserStorage.hpp"
#include "storage/ContractRefusal.hpp"

namespace haylen::storage {

void FilesService::start(UserStorage& files, const core::LifetimesService& owners) noexcept {
    storage = &files;
    lifetimes = &owners;
}

void FilesService::stop() {
    alive.end();
    callbacks.clear();
}

void FilesService::read(std::string_view path, HaylenOwner owner, HaylenCallback answer) {
    using Bytes = std::optional<std::vector<std::uint8_t>>;
    // clang-format off
    callbacks.begin(answer, *lifetimes, owner, [&](HaylenHandle pending) {
        const auto work = [files = storage, file = readPath(path)] { return files->exists(file) ? Bytes(files->read(file)) : std::nullopt; };
        static_cast<void>(storage->queue(work, [this, pending](const core::JobSystem::Result<Bytes>& result) {
            const bool found = result.isOk() && result.value->has_value();
            const std::span<const std::byte> bytes = found ? std::as_bytes(std::span(**result.value)) : std::span<const std::byte>{};
            callbacks.answer(pending, FilesClient::Content{.found = found, .bytes = bytes, .message = result.error});
        }, UserStorage::Durability::Atomic, alive.getLifetime()));
    });
    // clang-format on
}

void FilesService::write(std::string_view path, std::span<const std::byte> bytes, const FilesClient::WriteOptions& options, HaylenCallback answer) {
    const UserStorage::Durability durability = options.durable ? UserStorage::Durability::Durable : UserStorage::Durability::Atomic;
    // clang-format off
    callbacks.begin(answer, *lifetimes, options.owner, [&](HaylenHandle pending) {
        const auto* first = reinterpret_cast<const std::uint8_t*>(bytes.data());
        const auto work = [files = storage, file = readPath(path), copied = std::vector<std::uint8_t>(first, first + bytes.size()), durability] {
            files->write(file, copied, durability);
            return std::monostate{};
        };
        static_cast<void>(storage->queue(work, [this, pending](const core::JobSystem::Result<std::monostate>& result) {
            callbacks.answer(pending, FilesClient::Written{.message = result.error});
        }, durability, alive.getLifetime()));
    });
    // clang-format on
}

void FilesService::remove(std::string_view path, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *lifetimes, owner, [&](HaylenHandle pending) {
        static_cast<void>(storage->removeAsync(readPath(path), [this, pending](const core::JobSystem::Result<bool>& result) {
            callbacks.answer(pending, FilesClient::Removed{.removed = result.value.value_or(false), .message = result.error});
        }, alive.getLifetime()));
    });
    // clang-format on
}

void FilesService::list(std::string_view folder, HaylenOwner owner, HaylenCallback answer) {
    // clang-format off
    callbacks.begin(answer, *lifetimes, owner, [&](HaylenHandle pending) {
        static_cast<void>(storage->listAsync(readFolder(folder), [this, pending](const core::JobSystem::Result<std::vector<std::string>>& result) {
            std::vector<HaylenString> paths;
            if (result.isOk()) {
                std::ranges::transform(*result.value, std::back_inserter(paths), [](const std::string& path) { return core::ContractValues::toC(path); });
            }

            callbacks.answer(pending, FilesClient::Listing{.paths = paths, .message = result.error});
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
