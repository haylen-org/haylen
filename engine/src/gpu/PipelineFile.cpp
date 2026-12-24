#include "haylen/gpu/PipelineFile.hpp"

#include <algorithm>
#include <condition_variable>
#include <exception>
#include <format>
#include <fstream>
#include <mutex>
#include <span>
#include <string_view>
#include <system_error>
#include <utility>

#include "gpu/PipelineKey.hpp"
#include "haylen/core/ExceptionText.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/SerialQueue.hpp"

namespace haylen::gpu {

// The paths, the identity and the write that runs, which a write on a worker shares with the file, so the file may end while its queue still holds a write that never started.
struct PipelineFile::State {
    std::filesystem::path file;
    std::filesystem::path record;
    std::string identity;
    std::mutex mutex;
    std::condition_variable idle;
    bool writing = false;
    bool closed = false;

    [[nodiscard]] static std::vector<std::byte> readFile(const std::filesystem::path& path, std::size_t limit);
    static bool writeFile(const std::filesystem::path& path, std::span<const std::byte> bytes);
    [[nodiscard]] static std::filesystem::path getPartial(const std::filesystem::path& path);

    [[nodiscard]] std::string describe(std::span<const std::byte> bytes) const;
    [[nodiscard]] std::vector<std::byte> readChecked() const;
    void remove() const;
    void replace(std::span<const std::byte> bytes) const;
    [[nodiscard]] bool begin();
    void end() noexcept;
    template <typename Work> void run(Work&& work);
};

// A file that does not exist, that is larger than the limit or that another program holds reads as none.
std::vector<std::byte> PipelineFile::State::readFile(const std::filesystem::path& path, std::size_t limit) {
    std::error_code error;
    const std::uintmax_t size = std::filesystem::file_size(path, error);
    if (error || size == 0 || size > limit) {
        return {};
    }

    std::vector<std::byte> bytes(static_cast<std::size_t>(size));
    std::ifstream stream(path, std::ios::binary);
    stream.read(reinterpret_cast<char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    if (!stream) {
        return {};
    }

    return bytes;
}

std::filesystem::path PipelineFile::State::getPartial(const std::filesystem::path& path) {
    std::filesystem::path partial = path;
    partial += ".partial";
    return partial;
}

// The file takes its name only once it is whole.
bool PipelineFile::State::writeFile(const std::filesystem::path& path, std::span<const std::byte> bytes) {
    const std::filesystem::path partial = getPartial(path);
    std::ofstream stream(partial, std::ios::binary | std::ios::trunc);
    stream.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
    stream.close();
    if (!stream) {
        return false;
    }

    std::error_code error;
    std::filesystem::rename(partial, path, error);
    return !error;
}

// The record holds this text alone, so reading it is comparing it, and nothing parses what a file says of itself.
std::string PipelineFile::State::describe(std::span<const std::byte> bytes) const {
    PipelineKey checksum;
    checksum.mix(bytes);
    return std::format("{}\n{} bytes\n{}\n", identity, bytes.size(), checksum.toText());
}

std::vector<std::byte> PipelineFile::State::readChecked() const {
    std::vector<std::byte> bytes = readFile(file, kMaxSize);
    if (bytes.empty()) {
        return {};
    }

    const std::string expected = describe(bytes);
    const std::vector<std::byte> kept = readFile(record, expected.size());
    if (!std::ranges::equal(kept, std::as_bytes(std::span(expected)))) {
        return {};
    }

    return bytes;
}

void PipelineFile::State::remove() const {
    std::error_code error;
    std::filesystem::remove(record, error);
    std::filesystem::remove(file, error);
}

// The record goes first and comes back last, so a run that ends in between leaves a file without a record, which reads as none.
void PipelineFile::State::replace(std::span<const std::byte> bytes) const {
    if (bytes.size() > kMaxSize) {
        remove();
        return;
    }

    std::error_code error;
    std::filesystem::create_directories(file.parent_path(), error);
    std::filesystem::remove(record, error);
    const std::string text = describe(bytes);
    if (!writeFile(file, bytes) || !writeFile(record, std::as_bytes(std::span(text)))) {
        core::Log::warning("The compiled pipelines of the app could not be saved in \"{}\", so the next start compiles them again. Check that the folder can be written and that the device has free storage.", file.parent_path().generic_string());
    }
}

bool PipelineFile::State::begin() {
    const std::scoped_lock lock(mutex);
    if (closed) {
        return false;
    }

    writing = true;
    return true;
}

void PipelineFile::State::end() noexcept {
    const std::scoped_lock lock(mutex);
    writing = false;
    idle.notify_all();
}

// One write runs at a time, since the writes of a device go through one queue. An app draws the same without its file, so a driver that fails to hand over its pipelines leaves a warning and no error of the app.
template <typename Work> void PipelineFile::State::run(Work&& work) {
    if (!begin()) {
        return;
    }

    try {
        work();
    } catch (const std::exception& error) {
        core::Log::warning("The compiled pipelines of the app were not saved, so the next start compiles them again: {}", core::ExceptionText::describe(error));
    }

    end();
}

PipelineFile::PipelineFile(const std::optional<Location>& location, const Driver& driver, Content content) {
    if (!location || location->folder.empty()) {
        return;
    }

    const std::string_view name = core::EnumNames<Api>::name(driver.api);
    const std::string_view kind = content == Content::Code ? "code" : "pipelines";
    state = std::make_shared<State>();
    state->file = location->folder / std::format("{}.{}", name, kind);
    state->record = location->folder / std::format("{}.{}.record", name, kind);
    state->identity = std::format("{}\n{}\n{}\n{}", name, driver.adapter, driver.version, location->build);
}

PipelineFile::~PipelineFile() {
    close();
}

bool PipelineFile::isEnabled() const noexcept {
    return state != nullptr;
}

std::vector<std::byte> PipelineFile::read() const {
    return state ? state->readChecked() : std::vector<std::byte>{};
}

void PipelineFile::write(core::SerialQueue& queue, std::function<std::vector<std::byte>()> make) {
    if (!state) {
        return;
    }

    // clang-format off
    queue.post([held = state, make = std::move(make)] {
        held->run([&] {
            const std::vector<std::byte> bytes = make();
            if (!bytes.empty() && bytes != held->readChecked()) {
                held->replace(bytes);
            }
        });
    });
    // clang-format on
}

void PipelineFile::close() noexcept {
    if (!state) {
        return;
    }

    std::unique_lock lock(state->mutex);
    state->closed = true;
    state->idle.wait(lock, [this] { return !state->writing; });
}

} // namespace haylen::gpu
