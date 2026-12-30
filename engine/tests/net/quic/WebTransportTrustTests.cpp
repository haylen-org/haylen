#include <gtest/gtest.h>

#include <openssl/evp.h>
#include <openssl/pem.h>
#include <openssl/x509.h>
#include <openssl/x509v3.h>

#include <chrono>
#include <cstdint>
#include <cstdlib>
#include <filesystem>
#include <functional>
#include <memory>
#include <string>
#include <thread>
#include <tuple>
#include <utility>

#include "haylen/core/JobSystem.hpp"
#include "haylen/net/Peer.hpp"
#include "haylen/net/WebTransport.hpp"
#include "haylen/net/WebTransportServer.hpp"
#include "net/quic/QuicWebTransports.hpp"
#include "support/TemporaryDirectory.hpp"

namespace haylen::net {

// A client of WebTransport that trusts what the system trusts, against a server with a certificate of an authority.
class WebTransportTrustTest : public ::testing::Test {
  protected:
    struct Release {
        void operator()(X509* certificate) const noexcept {
            X509_free(certificate);
        }

        void operator()(EVP_PKEY* key) const noexcept {
            EVP_PKEY_free(key);
        }
    };

    struct Identity {
        std::unique_ptr<X509, Release> certificate;
        std::unique_ptr<EVP_PKEY, Release> key;
    };

    // The roots that the process trusts, which it reads once, so they stand before the first test of the program runs. Their folder names a root in a way that OpenSSL does not look for, as Android does.
    class Roots final : public ::testing::Environment {
      public:
        void SetUp() override {
            folder = std::make_unique<test::TemporaryDirectory>();
            known = issue("The Known Authority", nullptr);
            writeCertificate(folder->getPath() / "6187b673.0", known);
            setenv("SSL_CERT_FILE", folder->getPath().c_str(), 1);
        }

        void TearDown() override {
            known = {};
            folder.reset();
        }

        static inline Identity known;

      private:
        std::unique_ptr<test::TemporaryDirectory> folder;
    };

    // Issues the certificate of a server at the loopback address, or the one of an authority without an issuer.
    [[nodiscard]] static Identity issue(const std::string& name, const Identity* issuer) {
        Identity made;
        made.certificate.reset(X509_new());
        made.key.reset(EVP_EC_gen("P-256"));
        X509* certificate = made.certificate.get();
        X509_set_version(certificate, X509_VERSION_3);
        ASN1_INTEGER_set(X509_get_serialNumber(certificate), issuer != nullptr ? 2 : 1);
        X509_gmtime_adj(X509_getm_notBefore(certificate), -kHourSeconds);
        X509_gmtime_adj(X509_getm_notAfter(certificate), kHourSeconds);
        X509_set_pubkey(certificate, made.key.get());
        X509_NAME* subject = X509_get_subject_name(certificate);
        X509_NAME_add_entry_by_txt(subject, "CN", MBSTRING_ASC, reinterpret_cast<const unsigned char*>(name.c_str()), -1, -1, 0);
        X509_set_issuer_name(certificate, issuer != nullptr ? X509_get_subject_name(issuer->certificate.get()) : subject);

        const int kind = issuer != nullptr ? NID_subject_alt_name : NID_basic_constraints;
        const std::unique_ptr<X509_EXTENSION, decltype(&X509_EXTENSION_free)> extension(X509V3_EXT_conf_nid(nullptr, nullptr, kind, issuer != nullptr ? "IP:127.0.0.1" : "critical,CA:TRUE"), &X509_EXTENSION_free);
        EXPECT_EQ(X509_add_ext(certificate, extension.get(), -1), 1);
        EXPECT_NE(X509_sign(certificate, issuer != nullptr ? issuer->key.get() : made.key.get(), EVP_sha256()), 0);
        return made;
    }

    static void writeCertificate(const std::filesystem::path& file, const Identity& identity) {
        const std::unique_ptr<BIO, decltype(&BIO_free)> output(BIO_new_file(file.string().c_str(), "w"), &BIO_free);
        ASSERT_TRUE(output);
        ASSERT_EQ(PEM_write_bio_X509(output.get(), identity.certificate.get()), 1);
    }

    // Connects a client without hashes to a server with the identity and answers the state that the connection settles in.
    [[nodiscard]] static WebTransport::State connect(const Identity& identity) {
        const test::TemporaryDirectory folder;
        const std::filesystem::path certificateFile = folder.getPath() / "server.pem";
        const std::filesystem::path keyFile = folder.getPath() / "server.key";
        writeCertificate(certificateFile, identity);
        const std::unique_ptr<BIO, decltype(&BIO_free)> output(BIO_new_file(keyFile.string().c_str(), "w"), &BIO_free);
        EXPECT_EQ(PEM_write_bio_PrivateKey(output.get(), identity.key.get(), nullptr, nullptr, 0, nullptr, nullptr), 1);
        EXPECT_EQ(BIO_flush(output.get()), 1);

        core::JobSystem jobs([](const std::string& error) { ADD_FAILURE() << error; });
        QuicWebTransports transports;
        transports.attach(jobs, {});
        const std::shared_ptr<WebTransportServer> server = WebTransportServer::create(jobs, {.host = "127.0.0.1", .port = 0, .certificateFile = certificateFile.string(), .keyFile = keyFile.string()});
        const Peer peer = server->addPeer();
        std::shared_ptr<WebTransport> client;

        // clang-format off
        const auto stepUntil = [&](const std::function<bool()>& done) {
            const auto deadline = std::chrono::steady_clock::now() + kBound;
            while (!done() && std::chrono::steady_clock::now() < deadline) {
                std::ignore = jobs.poll(std::chrono::milliseconds(5));
                std::ignore = server->pump();
                std::ignore = transports.pump();
                if (client) {
                    client->pump();
                }

                server->flush();
                transports.flush();
                std::this_thread::sleep_for(std::chrono::milliseconds(1));
            }
        };
        // clang-format on
        stepUntil([&server] { return server->getPort() != 0; });
        client = WebTransport::connect(transports.getClient(), "https://127.0.0.1:" + std::to_string(server->getPort()) + "/match", {});
        stepUntil([&client] { return client->getState() != WebTransport::State::Connecting; });

        const WebTransport::State state = client->getState();
        client.reset();
        server->detach();
        transports.detach();
        return state;
    }

    static constexpr long kHourSeconds = 3600;
    static constexpr std::chrono::seconds kBound{10};

    static inline ::testing::Environment* const kRoots = ::testing::AddGlobalTestEnvironment(new Roots());
};

// The handshake waits while a worker asks whether the system trusts the server, and goes on with its answer.
TEST_F(WebTransportTrustTest, OpensASessionWithAServerThatTheSystemTrusts) {
    EXPECT_EQ(connect(issue("The Server", &Roots::known)), WebTransport::State::Open);
}

TEST_F(WebTransportTrustTest, RefusesAServerOfAnUnknownAuthority) {
    const Identity stranger = issue("The Unknown Authority", nullptr);
    EXPECT_EQ(connect(issue("The Server", &stranger)), WebTransport::State::Closed);
}

} // namespace haylen::net
