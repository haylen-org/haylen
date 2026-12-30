#include "net/CertificateFiles.hpp"

#include <format>
#include <fstream>
#include <stdexcept>

namespace haylen::net {

void CertificateFiles::check(const std::string& certificateFile, const std::string& keyFile) {
    checkFile("certificateFile", certificateFile);
    checkFile("keyFile", keyFile);
}

void CertificateFiles::checkFile(const char* option, const std::string& file) {
    std::ifstream stream(file, std::ios::binary);
    if (stream.peek() == std::ifstream::traits_type::eof()) {
        throw std::runtime_error(std::format("The server cannot read the file \"{}\" of \"{}\". Check that it exists, that it is not empty and that the user who runs the server may read it.", file, option));
    }
}

} // namespace haylen::net
