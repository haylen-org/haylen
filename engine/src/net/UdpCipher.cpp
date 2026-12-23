#include "net/UdpCipher.hpp"

#include <algorithm>

#include "haylen/content/SecureMemory.hpp"

namespace haylen::net {

UdpCipher::UdpCipher(const Key& send, const Key& receive) noexcept : sendKey(send), receiveKey(receive) {}

UdpCipher::~UdpCipher() {
    content::SecureMemory::wipe(sendKey);
    content::SecureMemory::wipe(receiveKey);
}

std::span<const std::byte> UdpCipher::seal(std::span<const std::byte> packet) {
    const std::span<const std::byte> body = packet.subspan(UdpProtocol::kConnectionHeaderSize);
    sealed.resize(UdpProtocol::kSealedHeaderSize + body.size() + UdpProtocol::kTagSize);
    ++sent;

    const std::span<std::byte> header = std::span(sealed).first(UdpProtocol::kSealedHeaderSize);
    std::ranges::copy(packet.first(UdpProtocol::kConnectionHeaderSize), header.begin());
    for (std::size_t index = 0; index < 8; ++index) {
        header[UdpProtocol::kConnectionHeaderSize + index] = static_cast<std::byte>(sent >> (index * 8));
    }

    const std::span<std::byte> cipher = std::span(sealed).subspan(UdpProtocol::kSealedHeaderSize, body.size());
    const content::Aead::Tag tag = content::Aead::seal(sendKey, makeNonce(sent), toUnsigned(header), toUnsigned(body), toUnsigned(cipher));
    std::ranges::copy(std::as_bytes(std::span(tag)), sealed.end() - static_cast<std::ptrdiff_t>(UdpProtocol::kTagSize));
    return sealed;
}

std::optional<UdpCipher::Opened> UdpCipher::open(const UdpProtocol::Sealed& header, std::span<const std::byte> packet) {
    if (!isFresh(header.counter)) {
        return std::nullopt;
    }

    const std::span<const std::byte> cipher = packet.subspan(UdpProtocol::kSealedHeaderSize, packet.size() - UdpProtocol::kSealedHeaderSize - UdpProtocol::kTagSize);
    content::Aead::Tag tag{};
    std::ranges::copy(toUnsigned(packet.last(UdpProtocol::kTagSize)), tag.begin());

    opened.resize(UdpProtocol::kConnectionHeaderSize + cipher.size());
    const std::span<std::byte> body = std::span(opened).subspan(UdpProtocol::kConnectionHeaderSize);
    if (!content::Aead::open(receiveKey, makeNonce(header.counter), toUnsigned(packet.first(UdpProtocol::kSealedHeaderSize)), tag, toUnsigned(cipher), toUnsigned(body))) {
        return std::nullopt;
    }

    std::ranges::copy(packet.first(UdpProtocol::kConnectionHeaderSize), opened.begin());
    const bool newer = header.counter > newest;
    markReceived(header.counter);
    return Opened{.packet = opened, .newest = newer};
}

content::Aead::Nonce UdpCipher::makeNonce(std::uint64_t counter) noexcept {
    content::Aead::Nonce nonce{};
    for (std::size_t index = 0; index < 8; ++index) {
        nonce[index] = static_cast<std::uint8_t>(counter >> (index * 8));
    }

    return nonce;
}

std::span<const std::uint8_t> UdpCipher::toUnsigned(std::span<const std::byte> bytes) noexcept {
    return {reinterpret_cast<const std::uint8_t*>(bytes.data()), bytes.size()};
}

std::span<std::uint8_t> UdpCipher::toUnsigned(std::span<std::byte> bytes) noexcept {
    return {reinterpret_cast<std::uint8_t*>(bytes.data()), bytes.size()};
}

// The counter 0 seals the welcome of the handshake alone, and a counter that fell out of the window may have arrived already, so neither opens.
bool UdpCipher::isFresh(std::uint64_t counter) const noexcept {
    if (counter == 0) {
        return false;
    }

    if (counter > newest) {
        return true;
    }

    if (newest - counter >= kReplayWindow) {
        return false;
    }

    const auto slot = static_cast<std::size_t>(counter % kReplayWindow);
    return (received[slot / 64] & (std::uint64_t{1} << (slot % 64))) == 0;
}

// Moving the newest counter forward clears the bits of the counters that the window passes over, which belong to counters that it no longer takes.
void UdpCipher::markReceived(std::uint64_t counter) noexcept {
    if (counter > newest) {
        const std::uint64_t steps = std::min(counter - newest, kReplayWindow);
        for (std::uint64_t step = 1; step <= steps; ++step) {
            const auto slot = static_cast<std::size_t>((newest + step) % kReplayWindow);
            received[slot / 64] &= ~(std::uint64_t{1} << (slot % 64));
        }

        newest = counter;
    }

    const auto slot = static_cast<std::size_t>(counter % kReplayWindow);
    received[slot / 64] |= std::uint64_t{1} << (slot % 64);
}

} // namespace haylen::net
