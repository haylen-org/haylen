#pragma once

#include <string>

namespace haylen::net {

// The PEM files with the certificate of a server and its private key.
class CertificateFiles final {
  public:
    CertificateFiles() = delete;

    // Fails with a sentence that names the first of the two files that the server cannot read, such as a key that belongs to another user of the machine.
    static void check(const std::string& certificateFile, const std::string& keyFile);

  private:
    static void checkFile(const char* option, const std::string& file);
};

} // namespace haylen::net
