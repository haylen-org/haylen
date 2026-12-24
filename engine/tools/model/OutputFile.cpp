#include "model/OutputFile.hpp"

#include <format>
#include <fstream>
#include <ios>
#include <stdexcept>
#include <system_error>

namespace haylen::tools::model {

void OutputFile::write(const std::filesystem::path& path, std::span<const std::uint8_t> bytes) {
    std::error_code failure;
    if (path.has_parent_path()) {
        std::filesystem::create_directories(path.parent_path(), failure);
    }

    std::filesystem::path temporary = path;
    temporary += ".writing";
    std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
    file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));

    // The last bytes reach the disk as the file closes, which a full disk refuses.
    file.close();
    if (file) {
        std::filesystem::rename(temporary, path, failure);
    }

    if (!file || failure) {
        std::error_code leftover;
        std::filesystem::remove(temporary, leftover);
        throw std::runtime_error(std::format("The file \"{}\" could not be written. Check that its folder takes files, that the disk has room and that no other program holds the file.", path.generic_string()));
    }
}

} // namespace haylen::tools::model
