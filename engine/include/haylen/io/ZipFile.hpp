#pragma once

#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <variant>
#include <vector>

#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/TaskHandle.hpp"

namespace haylen::io {

// Lists, extracts and writes zip files on the disk, such as a download with the maps of a level or a backup of the saves, while the package of the app reads its own through `io::Package`. The functions wait for the disk, so they belong on a worker, and any number of them runs at once on different files. Their forms with the suffix `Async` run on the I/O pool and answer on the frame thread with the value or the sentence of the failure, unless the owner ended first, whose end also drops work that no worker started. A function that fails throws `std::runtime_error` with a sentence that names the zip file.
class ZipFile final {
  public:
    // A file or, with a slash at the end of its name, a folder in a zip file, whose `safe` tells whether its path stays inside the folder that it extracts into.
    struct Entry {
        std::string name;
        std::uint64_t size = 0;
        std::uint64_t compressedSize = 0;
        bool safe = true;
    };

    // A file of the disk that goes into a zip file under a relative path with forward slashes, such as `maps/harbor.json`.
    struct Source {
        std::filesystem::path file;
        std::string name;
    };

    // The answer of an asynchronous function. One without a value answers with `std::monostate`.
    template <typename T> using Done = std::function<void(core::JobSystem::Result<T>)>;

    ZipFile() = delete;

    // Returns every entry in the order of the zip file, without extracting any, also those that `extract` refuses.
    [[nodiscard]] static std::vector<Entry> list(const std::filesystem::path& file);

    // Extracts every entry into the folder, which it makes when it is missing, over the files that are there already. The entries reach the folder only once all of them were written, so a failure before that leaves the folder as it was. It refuses a zip file with an entry whose path would leave the folder, with more than 100000 entries or with more than 2 GiB of them.
    static void extract(const std::filesystem::path& file, const std::filesystem::path& folder);

    // Writes a zip file with the sources, over the one that is there already, which stays as it was when the function fails. Throws `std::invalid_argument` for a name that is not a relative path or would leave the folder that it extracts into.
    static void create(const std::filesystem::path& file, const std::vector<Source>& sources);

    static core::TaskHandle listAsync(core::JobSystem& jobs, std::filesystem::path file, Done<std::vector<Entry>> done, core::Lifetime owner = {});
    static core::TaskHandle extractAsync(core::JobSystem& jobs, std::filesystem::path file, std::filesystem::path folder, Done<std::monostate> done, core::Lifetime owner = {});
    static core::TaskHandle createAsync(core::JobSystem& jobs, std::filesystem::path file, std::vector<Source> sources, Done<std::monostate> done, core::Lifetime owner = {});

  private:
    // Runs the work on a zip file and names the file in its failure, after what could not be done with it.
    static void attempt(const std::filesystem::path& file, std::string_view failure, const std::function<void(const std::string& path)>& work);
};

} // namespace haylen::io
