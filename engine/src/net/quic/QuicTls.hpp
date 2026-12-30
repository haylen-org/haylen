#pragma once

#include <array>
#include <cstdint>
#include <memory>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include <ngtcp2/ngtcp2_crypto.h>
#include <ngtcp2/ngtcp2_crypto_ossl.h>
#include <openssl/ssl.h>

#include "varn/tls/SystemTrust.h"

namespace haylen::net {

// The TLS of the QUIC connections of the engine, on the OpenSSL that Varn builds, whose connections speak TLS 1.3 and HTTP/3 through the protocol `h3`. A client trusts the certificate authorities of the system, or only the certificates whose SHA-256 hashes it was given, such as the one of a server for development. A server shows its certificate and key, or a certificate for development that it makes itself when the app asks for one, which a client trusts through its hash.
class QuicTls final {
  public:
    // The TLS of one connection, which ngtcp2 drives and which the connection ends with itself.
    using Session = std::unique_ptr<ngtcp2_crypto_ossl_ctx, void (*)(ngtcp2_crypto_ossl_ctx*)>;

    // The days that a certificate for development lasts, which keeps it within the two weeks that browsers take through a hash.
    static constexpr int kDevelopmentDays = 10;

    // Throws `std::invalid_argument` for a hash that is not 64 hexadecimal digits and `std::runtime_error` when OpenSSL fails.
    [[nodiscard]] static std::unique_ptr<QuicTls> makeClient(std::span<const std::string> certificateHashes);

    // Reads the certificate chain and the key of PEM files. Throws `std::runtime_error` with the reason when a file does not load.
    [[nodiscard]] static std::unique_ptr<QuicTls> makeServer(const std::string& certificateFile, const std::string& keyFile);

    // Makes a certificate for development of `localhost` and the loopback addresses, which a client trusts through its hash. Throws `std::runtime_error` when OpenSSL fails.
    [[nodiscard]] static std::unique_ptr<QuicTls> makeDevelopmentServer();

    QuicTls(const QuicTls&) = delete;
    QuicTls& operator=(const QuicTls&) = delete;
    ~QuicTls();

    // The SHA-256 hash in hexadecimal of the certificate of a server, which a client of the server trusts in `serverCertificateHashes`.
    [[nodiscard]] const std::string& getCertificateHash() const noexcept {
        return certificateHash;
    }

    // Makes the TLS of one connection, which finds its connection through the reference, with the name that a client checks the certificate of the server against. The handshake of a client that trusts the authorities of the system pauses for the work of the check, which outlives the session. Throws `std::runtime_error` when OpenSSL fails.
    [[nodiscard]] Session newSession(ngtcp2_crypto_conn_ref& reference, std::string_view serverName, varn::tls::TrustCheck& check) const;

  private:
    using Hash = std::array<std::uint8_t, 32>;

    // The protocols of ALPN that the connections speak, HTTP/3 alone, each after its length.
    static constexpr std::array<unsigned char, 3> kProtocols{2, 'h', '3'};
    // A certificate for development starts an hour back, so a clock of a client a little behind still takes it.
    static constexpr long kHourSeconds = 3600;

    QuicTls(SSL_CTX* value, bool isClient);

    static void initialize();
    static void freeSession(ngtcp2_crypto_ossl_ctx* session);
    [[nodiscard]] static std::string describeFailure(std::string_view step);
    [[nodiscard]] static Hash hashCertificate(X509* certificate);
    [[nodiscard]] static std::unique_ptr<QuicTls> makeServerContext();
    static void makeDevelopmentCertificate(SSL_CTX* context);
    void readCertificateHash();

    // The callbacks that OpenSSL calls, which check the certificate of a server against the hashes and pick `h3` among the protocols of a client.
    static int verifyHashes(X509_STORE_CTX* store, void* user);
    static int selectProtocol(SSL* ssl, const unsigned char** out, unsigned char* outSize, const unsigned char* in, unsigned int inSize, void* user);

    std::unique_ptr<SSL_CTX, decltype(&SSL_CTX_free)> context;
    bool client = false;
    std::vector<Hash> hashes;
    std::string certificateHash;
};

} // namespace haylen::net
