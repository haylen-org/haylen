#include "net/quic/QuicTls.hpp"

#include <openssl/err.h>
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <algorithm>
#include <charconv>
#include <format>
#include <stdexcept>

#include "net/NetworkAddress.hpp"
#include "platform/BoundaryGuard.hpp"
#include "varn/tls/SystemTrust.h"

namespace haylen::net {

QuicTls::QuicTls(SSL_CTX* value, bool isClient) : context(value, &SSL_CTX_free), client(isClient) {}

QuicTls::~QuicTls() = default;

// The crypto backend of ngtcp2 fetches its ciphers from OpenSSL once for the process.
void QuicTls::initialize() {
    static const int initialized = ngtcp2_crypto_ossl_init();
    if (initialized != 0) {
        throw std::runtime_error("The TLS of QUIC could not start, since OpenSSL lacks a cipher that QUIC needs.");
    }
}

// The queue of errors of OpenSSL holds the wording of the library, which the sentence leaves out, so the next failure starts from an empty queue.
std::string QuicTls::describeFailure(std::string_view step) {
    ERR_clear_error();
    return std::format("The TLS of QUIC could not {}.", step);
}

std::unique_ptr<QuicTls> QuicTls::makeClient(std::span<const std::string> certificateHashes) {
    initialize();
    std::vector<Hash> trusted;
    for (const std::string& text : certificateHashes) {
        Hash hash{};
        bool valid = text.size() == hash.size() * 2;
        for (std::size_t index = 0; valid && index < hash.size(); ++index) {
            const char* first = text.data() + index * 2;
            const auto [next, error] = std::from_chars(first, first + 2, hash[index], 16);
            valid = error == std::errc{} && next == first + 2;
        }

        if (!valid) {
            throw std::invalid_argument(std::format("The certificate hash \"{}\" is not the SHA-256 hash of a certificate in 64 hexadecimal digits.", text));
        }

        trusted.push_back(hash);
    }

    SSL_CTX* raw = SSL_CTX_new(TLS_client_method());
    if (raw == nullptr) {
        throw std::runtime_error(describeFailure("make the context of a client"));
    }

    std::unique_ptr<QuicTls> tls(new QuicTls(raw, true));
    tls->hashes = std::move(trusted);
    SSL_CTX_set_min_proto_version(raw, TLS1_3_VERSION);
    SSL_CTX_set_max_proto_version(raw, TLS1_3_VERSION);
    SSL_CTX_set_verify(raw, SSL_VERIFY_PEER, nullptr);

    // A client given hashes trusts those certificates alone, as a browser does, and any other client trusts the authorities of the system.
    if (tls->hashes.empty()) {
        varn::tls::SystemTrust::install(raw);
    } else {
        SSL_CTX_set_cert_verify_callback(raw, &QuicTls::verifyHashes, tls.get());
    }

    return tls;
}

std::unique_ptr<QuicTls> QuicTls::makeServer(const std::string& certificateFile, const std::string& keyFile) {
    std::unique_ptr<QuicTls> tls = makeServerContext();
    SSL_CTX* raw = tls->context.get();
    if (SSL_CTX_use_certificate_chain_file(raw, certificateFile.c_str()) != 1) {
        throw std::runtime_error(describeFailure(std::format("read the certificate chain of the PEM file \"{}\"", certificateFile)));
    }

    if (SSL_CTX_use_PrivateKey_file(raw, keyFile.c_str(), SSL_FILETYPE_PEM) != 1) {
        throw std::runtime_error(describeFailure(std::format("read the private key of the PEM file \"{}\"", keyFile)));
    }

    if (SSL_CTX_check_private_key(raw) != 1) {
        throw std::runtime_error(std::format("The key of \"{}\" does not belong to the certificate of \"{}\".", keyFile, certificateFile));
    }

    tls->readCertificateHash();
    return tls;
}

std::unique_ptr<QuicTls> QuicTls::makeDevelopmentServer() {
    std::unique_ptr<QuicTls> tls = makeServerContext();
    makeDevelopmentCertificate(tls->context.get());
    tls->readCertificateHash();
    return tls;
}

std::unique_ptr<QuicTls> QuicTls::makeServerContext() {
    initialize();
    SSL_CTX* raw = SSL_CTX_new(TLS_server_method());
    if (raw == nullptr) {
        throw std::runtime_error(describeFailure("make the context of a server"));
    }

    std::unique_ptr<QuicTls> tls(new QuicTls(raw, false));
    SSL_CTX_set_min_proto_version(raw, TLS1_3_VERSION);
    SSL_CTX_set_max_proto_version(raw, TLS1_3_VERSION);
    SSL_CTX_set_alpn_select_cb(raw, &QuicTls::selectProtocol, nullptr);
    return tls;
}

void QuicTls::readCertificateHash() {
    certificateHash = toHex(hashCertificate(SSL_CTX_get0_certificate(context.get())));
}

// A certificate that only a hash vouches for is short-lived and names this machine, as browsers ask of a server that they reach through its hash.
void QuicTls::makeDevelopmentCertificate(SSL_CTX* context) {
    const std::unique_ptr<EVP_PKEY, decltype(&EVP_PKEY_free)> key(EVP_EC_gen("P-256"), &EVP_PKEY_free);
    const std::unique_ptr<X509, decltype(&X509_free)> certificate(X509_new(), &X509_free);
    if (!key || !certificate) {
        throw std::runtime_error(describeFailure("make a certificate for development"));
    }

    std::uint64_t serial = 0;
    if (RAND_bytes(reinterpret_cast<unsigned char*>(&serial), sizeof(serial)) != 1) {
        throw std::runtime_error(describeFailure("make the serial number of a certificate for development"));
    }

    X509* raw = certificate.get();
    X509_set_version(raw, X509_VERSION_3);
    ASN1_INTEGER_set_uint64(X509_get_serialNumber(raw), serial >> 1U);
    X509_gmtime_adj(X509_getm_notBefore(raw), -kHourSeconds);
    X509_gmtime_adj(X509_getm_notAfter(raw), kDevelopmentDays * 24L * kHourSeconds);
    X509_set_pubkey(raw, key.get());

    X509_NAME* name = X509_get_subject_name(raw);
    X509_NAME_add_entry_by_txt(name, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char*>("localhost"), -1, -1, 0);
    X509_set_issuer_name(raw, name);

    X509V3_CTX extensions{};
    X509V3_set_ctx_nodb(&extensions);
    X509V3_set_ctx(&extensions, raw, raw, nullptr, nullptr, 0);
    const std::unique_ptr<X509_EXTENSION, decltype(&X509_EXTENSION_free)> names(X509V3_EXT_conf_nid(nullptr, &extensions, NID_subject_alt_name, "DNS:localhost,IP:127.0.0.1,IP:::1"), &X509_EXTENSION_free);
    if (!names || X509_add_ext(raw, names.get(), -1) != 1 || X509_sign(raw, key.get(), EVP_sha256()) == 0) {
        throw std::runtime_error(describeFailure("sign a certificate for development"));
    }

    if (SSL_CTX_use_certificate(context, raw) != 1 || SSL_CTX_use_PrivateKey(context, key.get()) != 1) {
        throw std::runtime_error(describeFailure("use a certificate for development"));
    }
}

QuicTls::Hash QuicTls::hashCertificate(X509* certificate) {
    Hash hash{};
    unsigned int size = 0;
    if (certificate == nullptr || X509_digest(certificate, EVP_sha256(), hash.data(), &size) != 1 || size != hash.size()) {
        throw std::runtime_error(describeFailure("hash a certificate"));
    }

    return hash;
}

std::string QuicTls::toHex(const Hash& hash) {
    std::string text;
    text.reserve(hash.size() * 2);
    for (const std::uint8_t byte : hash) {
        text += std::format("{:02x}", byte);
    }

    return text;
}

QuicTls::Session QuicTls::newSession(ngtcp2_crypto_conn_ref& reference, std::string_view serverName) const {
    ngtcp2_crypto_ossl_ctx* raw = nullptr;
    if (ngtcp2_crypto_ossl_ctx_new(&raw, nullptr) != 0) {
        throw std::runtime_error("The TLS of QUIC could not make the state of a connection.");
    }

    Session session(raw, &QuicTls::freeSession);
    SSL* ssl = SSL_new(context.get());
    if (ssl == nullptr) {
        throw std::runtime_error(describeFailure("make the TLS of a connection"));
    }

    ngtcp2_crypto_ossl_ctx_set_ssl(raw, ssl);
    const int configured = client ? ngtcp2_crypto_ossl_configure_client_session(ssl) : ngtcp2_crypto_ossl_configure_server_session(ssl);
    if (configured != 0) {
        throw std::runtime_error(describeFailure("prepare the TLS of a connection for QUIC"));
    }

    SSL_set_app_data(ssl, &reference);
    if (!client) {
        SSL_set_accept_state(ssl);
        return session;
    }

    // A client names the server it reaches and checks that the certificate names it too, by its name or by its address.
    SSL_set_connect_state(ssl);
    const std::string name(serverName);
    const bool numeric = NetworkAddress::parse(name).has_value();
    const bool named = numeric || SSL_set_tlsext_host_name(ssl, name.c_str()) == 1;
    const bool checked = numeric ? X509_VERIFY_PARAM_set1_ip_asc(SSL_get0_param(ssl), name.c_str()) == 1 : SSL_set1_host(ssl, name.c_str()) == 1;
    if (SSL_set_alpn_protos(ssl, kProtocols.data(), static_cast<unsigned int>(kProtocols.size())) != 0 || !named || !checked) {
        throw std::runtime_error(describeFailure(std::format("prepare a connection to \"{}\"", name)));
    }

    return session;
}

void QuicTls::freeSession(ngtcp2_crypto_ossl_ctx* session) {
    SSL* ssl = ngtcp2_crypto_ossl_ctx_get_ssl(session);
    if (ssl != nullptr) {
        SSL_set_app_data(ssl, nullptr);
        SSL_free(ssl);
    }

    ngtcp2_crypto_ossl_ctx_del(session);
}

// The certificate of the server is the first of its chain, and a client given hashes trusts it while it is valid and one of them.
int QuicTls::verifyHashes(X509_STORE_CTX* store, void* user) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, 0, [&] {
        const auto* tls = static_cast<const QuicTls*>(user);
        X509* certificate = X509_STORE_CTX_get0_cert(store);
        const bool current = certificate != nullptr && X509_cmp_current_time(X509_get0_notBefore(certificate)) < 0 && X509_cmp_current_time(X509_get0_notAfter(certificate)) > 0;
        const bool trusted = current && std::ranges::find(tls->hashes, hashCertificate(certificate)) != tls->hashes.end();
        if (!trusted) {
            X509_STORE_CTX_set_error(store, current ? X509_V_ERR_CERT_REJECTED : X509_V_ERR_CERT_HAS_EXPIRED);
            return 0;
        }

        return 1;
    });
    // clang-format on
}

int QuicTls::selectProtocol(SSL*, const unsigned char** out, unsigned char* outSize, const unsigned char* in, unsigned int inSize, void*) {
    // clang-format off
    return platform::BoundaryGuard::run(__func__, SSL_TLSEXT_ERR_ALERT_FATAL, [&] {
        unsigned char* selected = nullptr;
        unsigned char size = 0;
        if (SSL_select_next_proto(&selected, &size, kProtocols.data(), static_cast<unsigned int>(kProtocols.size()), in, inSize) != OPENSSL_NPN_NEGOTIATED) {
            return SSL_TLSEXT_ERR_ALERT_FATAL;
        }

        *out = selected;
        *outSize = size;
        return SSL_TLSEXT_ERR_OK;
    });
    // clang-format on
}

} // namespace haylen::net
