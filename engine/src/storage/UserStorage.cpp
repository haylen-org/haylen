#include "haylen/storage/UserStorage.hpp"

#include <algorithm>
#include <format>
#include <fstream>
#include <mutex>
#include <optional>
#include <random>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <system_error>

#include "content/StoreFile.hpp"
#include "core/SinkCollector.hpp"
#include "haylen/content/Error.hpp"
#include "haylen/core/JsonValidator.hpp"
#include "haylen/io/MemoryReader.hpp"
#include "haylen/io/PackageReader.hpp"
#include "haylen/io/Path.hpp"
#include "haylen/storage/UnavailableError.hpp"
#include "storage/FileLocks.hpp"
#include "storage/StorageFileReader.hpp"

namespace haylen::storage {

// A storage without the user data leaves the folder as it is, since the platform keeps it from the app.
UserStorage::UserStorage(core::JobSystem& owningJobs, std::filesystem::path folder, std::function<void()> onFlush, std::string refusal) : jobs(owningJobs), root(std::move(folder)), persist(std::move(onFlush)), refusalReason(std::move(refusal)), locks(std::make_unique<FileLocks>()), operations(owningJobs, core::JobSystem::Pool::Io) {
    if (!isAvailable()) {
        return;
    }

    std::filesystem::create_directories(root);
    removeTemporaryFiles();
}

UserStorage::~UserStorage() = default;

std::string UserStorage::makeWriter() {
    std::random_device random;
    return std::format("{:08x}{:08x}", random(), random());
}

const std::filesystem::path& UserStorage::getRoot() const {
    requireAvailable();
    return root;
}

void UserStorage::requireAvailable() const {
    if (!isAvailable()) {
        throw UnavailableError(refusalReason);
    }
}

// A write that a crash interrupted leaves its temporary sibling, which nothing reads, so the storage drops them when it opens, while a young one may belong to a write of another process.
void UserStorage::removeTemporaryFiles() noexcept {
    std::error_code error;
    std::vector<std::filesystem::path> stale;
    const std::filesystem::file_time_type oldest = std::filesystem::file_time_type::clock::now() - kStaleAge;
    for (auto iterator = std::filesystem::recursive_directory_iterator(root, error); !error && iterator != std::filesystem::recursive_directory_iterator(); iterator.increment(error)) {
        std::error_code status;
        if (!iterator->is_regular_file(status) || iterator->path().extension() != ".tmp") {
            continue;
        }

        const std::filesystem::file_time_type written = std::filesystem::last_write_time(iterator->path(), status);
        if (!status && written < oldest) {
            stale.push_back(iterator->path());
        }
    }

    for (const std::filesystem::path& file : stale) {
        std::filesystem::remove(file, error);
    }
}

std::filesystem::path UserStorage::resolve(std::string_view path) const {
    const std::string relative = io::Path::normalize(path);
    if (relative.empty()) {
        throw std::invalid_argument("A storage path cannot be empty.");
    }

    // Writes go through temporary files with this extension, which the storage removes when it opens.
    if (relative.ends_with(".tmp")) {
        throw std::invalid_argument("The storage path \"" + relative + "\" ends with \".tmp\", which the storage keeps for the temporary files of its writes.");
    }

    return root / relative;
}

bool UserStorage::exists(std::string_view path) const {
    const std::filesystem::path file = resolve(path);
    std::error_code error;
    return isAvailable() && std::filesystem::is_regular_file(file, error);
}

std::vector<std::uint8_t> UserStorage::read(std::string_view path) const {
    requireAvailable();
    const std::filesystem::path file = resolve(path);
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) {
        throw NotFoundError(path);
    }

    const std::shared_ptr<std::shared_mutex> kept = locks->get(file);
    const std::shared_lock lock(*kept);
    std::ifstream stream(file, std::ios::binary | std::ios::ate);
    const std::streamoff size = stream.tellg();
    std::vector<std::uint8_t> bytes(static_cast<std::size_t>(std::max<std::streamoff>(0, size)));
    stream.seekg(0, std::ios::beg);
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!stream) {
        throw std::runtime_error("The storage file \"" + std::string(path) + "\" could not be read.");
    }

    if (!codec.isPresent()) {
        return bytes;
    }

    return convert([&](HaylenSink output) { codec.decode(io::Path::normalize(path), std::as_bytes(std::span(bytes)), output); });
}

template <typename Convert> std::vector<std::uint8_t> UserStorage::convert(const Convert& call) {
    std::vector<std::uint8_t> bytes;
    // clang-format off
    core::SinkCollector<FileCodecClient::Chunk> collector([&bytes](const FileCodecClient::Chunk& chunk) {
        const auto* first = reinterpret_cast<const std::uint8_t*>(chunk.bytes.data());
        bytes.insert(bytes.end(), first, first + chunk.bytes.size());
    });
    // clang-format on
    call(collector.getSink());
    collector.check();
    return bytes;
}

std::string UserStorage::readText(std::string_view path) const {
    const std::vector<std::uint8_t> bytes = read(path);
    return std::string(bytes.begin(), bytes.end());
}

std::unique_ptr<io::PackageReader> UserStorage::openReader(std::string_view path) const {
    requireAvailable();
    if (codec.isPresent()) {
        return std::make_unique<io::MemoryReader>(std::make_shared<const std::vector<std::uint8_t>>(read(path)));
    }

    const std::filesystem::path file = resolve(path);
    std::error_code error;
    if (!std::filesystem::is_regular_file(file, error)) {
        throw NotFoundError(path);
    }

    return std::make_unique<StorageFileReader>(file, std::string(path));
}

// A failed write leaves the previous file and no temporary file behind, and its error names the relative path rather than the folder of the user.
void UserStorage::write(std::string_view path, std::span<const std::uint8_t> bytes, Durability durability) {
    requireAvailable();
    const std::filesystem::path file = resolve(path);
    std::vector<std::uint8_t> encoded;
    if (codec.isPresent()) {
        encoded = convert([&](HaylenSink output) { codec.encode(io::Path::normalize(path), std::as_bytes(bytes), output); });
        bytes = encoded;
    }

    // The data goes to a sibling file first so a crash mid-write never leaves a truncated save behind, and each write has a sibling of its own, so writes of the same file on two threads never mix.
    std::filesystem::path temporary = file;
    temporary += std::format(".{}.{}.tmp", writer, ++writeCount);
    if (const std::optional<WriteError::Reason> refused = replace(file, temporary, bytes, durability)) {
        std::error_code ignored;
        std::filesystem::remove(temporary, ignored);
        throw WriteError(*refused, path);
    }
}

WriteError::Reason UserStorage::reasonOf(const std::error_code& error) {
    if (content::StoreFile::isFull(error)) {
        return WriteError::Reason::DiskFull;
    }

    if (error == std::errc::permission_denied || error == std::errc::operation_not_permitted || error == std::errc::read_only_file_system) {
        return WriteError::Reason::PermissionDenied;
    }

    if (error == std::errc::no_such_file_or_directory || error == std::errc::not_a_directory || error == std::errc::file_exists) {
        return WriteError::Reason::FolderNotFound;
    }

    return WriteError::Reason::Failed;
}

// The bytes of a durable write reach the disk before the file is renamed over the old one, and the rename reaches it through the folder.
std::optional<WriteError::Reason> UserStorage::writeWhole(const std::filesystem::path& file, std::span<const std::uint8_t> bytes, Durability durability) {
    try {
        content::StoreFile written(file, content::StoreFile::Mode::Replace);
        static_cast<void>(written.append(bytes));
        if (durability == Durability::Durable) {
            written.sync();
        }

        written.close();
        return std::nullopt;
    } catch (const content::Error& error) {
        switch (error.getCode()) {
        case content::Error::Code::DiskFull:
            return WriteError::Reason::DiskFull;
        case content::Error::Code::PermissionDenied:
            return WriteError::Reason::PermissionDenied;
        default:
            return WriteError::Reason::Failed;
        }
    }
}

std::optional<WriteError::Reason> UserStorage::replace(const std::filesystem::path& file, const std::filesystem::path& temporary, std::span<const std::uint8_t> bytes, Durability durability) {
    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    if (error) {
        return reasonOf(error);
    }

    if (const std::optional<WriteError::Reason> refused = writeWhole(temporary, bytes, durability)) {
        return refused;
    }

    // Windows refuses to replace or remove a file that another thread is replacing or reading whole, so those steps of one file wait for each other, while a reader of ranges keeps the file it opened. A file that another program holds fails the write.
    {
        const std::shared_ptr<std::shared_mutex> kept = locks->get(file);
        const std::scoped_lock lock(*kept);
        error = content::StoreFile::replace(temporary, file);
    }

    // The systems answer a folder in the place of the file each in its own way, as a missing right among them.
    if (error) {
        std::error_code status;
        return std::filesystem::is_directory(file, status) ? WriteError::Reason::Failed : reasonOf(error);
    }

    if (durability == Durability::Durable) {
        content::StoreFile::syncFolder(file.parent_path());
    }

    return std::nullopt;
}

void UserStorage::writeText(std::string_view path, std::string_view text, Durability durability) {
    write(path, std::span(reinterpret_cast<const std::uint8_t*>(text.data()), text.size()), durability);
}

bool UserStorage::remove(std::string_view path) {
    requireAvailable();
    const std::filesystem::path file = resolve(path);
    std::error_code error;
    const std::shared_ptr<std::shared_mutex> kept = locks->get(file);
    const std::scoped_lock lock(*kept);
    const bool removed = std::filesystem::remove(file, error);
    std::error_code status;
    if (error && std::filesystem::is_regular_file(file, status)) {
        throw std::runtime_error("The storage file \"" + std::string(path) + "\" could not be removed.");
    }

    return removed;
}

std::vector<std::string> UserStorage::list(std::string_view folder) const {
    const std::string relative = io::Path::normalize(folder);
    const std::filesystem::path start = root / relative;
    std::vector<std::string> files;

    std::error_code error;
    if (!isAvailable() || !std::filesystem::is_directory(start, error)) {
        return files;
    }

    // A folder that cannot be read fails the listing, so no caller mistakes a part of the files for all of them.
    for (auto iterator = std::filesystem::recursive_directory_iterator(start, error); !error && iterator != std::filesystem::recursive_directory_iterator(); iterator.increment(error)) {
        std::error_code status;
        if (iterator->is_regular_file(status) && iterator->path().extension() != ".tmp") {
            files.push_back(iterator->path().lexically_relative(root).generic_string());
        }
    }

    if (error) {
        const std::string subject = relative.empty() ? std::string("The user storage") : "The storage folder \"" + relative + "\"";
        throw std::runtime_error(subject + " could not be listed, and the file system reported \"" + error.message() + "\".");
    }

    std::sort(files.begin(), files.end());
    return files;
}

void UserStorage::flush() {
    requireAvailable();
    if (persist) {
        persist();
    }
}

core::TaskHandle UserStorage::readAsync(std::string path, Done<std::vector<std::uint8_t>> done, core::Lifetime owner) {
    return queue([this, path = std::move(path)] { return read(path); }, std::move(done), Durability::Atomic, std::move(owner));
}

core::TaskHandle UserStorage::readTextAsync(std::string path, Done<std::string> done, core::Lifetime owner) {
    return queue([this, path = std::move(path)] { return readText(path); }, std::move(done), Durability::Atomic, std::move(owner));
}

core::TaskHandle UserStorage::readJsonAsync(std::string path, Done<core::Json> done, core::Lifetime owner) {
    return queue([this, path = std::move(path)] { return core::JsonValidator::parse(readText(path), path); }, std::move(done), Durability::Atomic, std::move(owner));
}

core::TaskHandle UserStorage::writeAsync(std::string path, std::vector<std::uint8_t> bytes, Done<void> done, core::Lifetime owner) {
    // clang-format off
    return queue([this, path = std::move(path), bytes = std::move(bytes)] {
        write(path, bytes);
    }, std::move(done), Durability::Atomic, std::move(owner));
    // clang-format on
}

core::TaskHandle UserStorage::writeTextAsync(std::string path, std::string text, Done<void> done, core::Lifetime owner) {
    // clang-format off
    return queue([this, path = std::move(path), text = std::move(text)] {
        writeText(path, text);
    }, std::move(done), Durability::Atomic, std::move(owner));
    // clang-format on
}

// The value is checked on the calling thread, so a value that JSON cannot hold fails where it was handed over, and its text is made on the I/O pool.
core::TaskHandle UserStorage::writeJsonAsync(std::string path, core::Json value, Done<void> done, core::Lifetime owner) {
    core::JsonValidator::requireWritable(value);
    // clang-format off
    return queue([this, path = std::move(path), value = std::move(value)] {
        writeText(path, value.dump(2));
    }, std::move(done), Durability::Atomic, std::move(owner));
    // clang-format on
}

core::TaskHandle UserStorage::removeAsync(std::string path, Done<bool> done, core::Lifetime owner) {
    return queue([this, path = std::move(path)] { return remove(path); }, std::move(done), Durability::Atomic, std::move(owner));
}

core::TaskHandle UserStorage::listAsync(std::string folder, Done<std::vector<std::string>> done, core::Lifetime owner) {
    return queue([this, folder = std::move(folder)] { return list(folder); }, std::move(done), Durability::Atomic, std::move(owner));
}

std::exception_ptr UserStorage::drain() {
    return operations.drain();
}

} // namespace haylen::storage
