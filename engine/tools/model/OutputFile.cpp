#include "model/OutputFile.hpp"

#include <format>
#include <fstream>
#include <ios>
#include <stdexcept>

namespace haylen::tools::model {

void OutputFile::write(const std::filesystem::path& path, std::span<const std::uint8_t> bytes) {
    const std::filesystem::path temporary = path.parent_path() / (path.filename().string() + ".writing");
    {
        std::ofstream file(temporary, std::ios::binary | std::ios::trunc);
        file.write(reinterpret_cast<const char*>(bytes.data()), static_cast<std::streamsize>(bytes.size()));
        if (!file) {
            throw std::runtime_error(std::format("The file \"{}\" could not be written.", path.generic_string()));
        }
    }

    std::filesystem::rename(temporary, path);
}

} // namespace haylen::tools::model
