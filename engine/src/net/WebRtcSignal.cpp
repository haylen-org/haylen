#include "net/WebRtcSignal.hpp"

#include <algorithm>

#include "haylen/core/JsonReader.hpp"
#include "net/NetworkAddress.hpp"

namespace haylen::net {

// A signal of a platform in another form reaches the connection of the other player too, which fails with its own sentence.
std::optional<std::string> WebRtcSignal::write(std::string_view text, std::uint32_t attempt, bool localAddresses) {
    core::Json signal = core::Json::parse(text, nullptr, false);
    if (!signal.is_object()) {
        signal = core::Json::object();
    }

    if (!localAddresses && !apply(signal, &WebRtcSignal::hideOwn)) {
        return std::nullopt;
    }

    signal[kAttempt] = attempt;
    return signal.dump();
}

WebRtcSignal::Received WebRtcSignal::read(std::string_view text, bool localAddresses) {
    static constexpr std::string_view kSubject = "signal of a WebRTC connection";
    core::Json signal = core::JsonReader::parseSubject(text, kSubject);
    const core::JsonReader root = core::JsonReader::fromSubject(signal, std::string(kSubject));
    root.requireObject();

    Received received{.attempt = root.at(kAttempt).readWhole<std::uint32_t>()};
    signal.erase(kAttempt);
    const auto description = signal.find("description");
    received.offers = description != signal.end() && description->is_object() && description->value("type", core::Json()) == "offer";
    if (localAddresses || apply(signal, &WebRtcSignal::refusePrivate)) {
        received.text = signal.dump();
    }

    return received;
}

bool WebRtcSignal::apply(core::Json& signal, Rule rule) {
    if (std::string* const candidate = findText(signal, "candidate", "candidate"); candidate != nullptr) {
        const std::optional<std::string> kept = rule(*candidate);
        if (!kept) {
            return false;
        }

        *candidate = *kept;
    }

    if (std::string* const description = findText(signal, "description", "sdp"); description != nullptr) {
        *description = applyToLines(*description, rule);
    }

    return true;
}

// A browser turns a value that is no text into one, which nothing checked, so such a value leaves the signal.
std::string* WebRtcSignal::findText(core::Json& signal, const char* part, const char* field) {
    const auto found = signal.find(part);
    if (found == signal.end() || !found->is_object()) {
        return nullptr;
    }

    const auto value = found->find(field);
    if (value == found->end()) {
        return nullptr;
    }

    if (!value->is_string()) {
        found->erase(value);
        return nullptr;
    }

    return value->get_ptr<std::string*>();
}

std::string WebRtcSignal::applyToLines(std::string_view description, Rule rule) {
    std::string result;
    while (!description.empty()) {
        const std::size_t size = std::min(description.find('\n'), description.size() - 1) + 1;
        const std::string_view line = description.substr(0, size);
        description.remove_prefix(size);
        const bool isCandidate = line.starts_with(kLinePrefix) && line.substr(kLinePrefix.size()).starts_with(kPrefix);
        result += isCandidate ? rule(line).value_or(std::string()) : std::string(line);
    }

    return result;
}

// The browser marks the end of its candidates with an empty one, which names no address.
std::optional<std::string> WebRtcSignal::hideOwn(std::string_view candidate) {
    if (candidate.empty()) {
        return std::string();
    }

    const std::array<std::string_view, kWords> words = split(candidate);
    if (words[kTypeMark] != "typ" || (words[kType] == "host" && !isBrowserName(words[kAddress]))) {
        return std::nullopt;
    }

    // An address that a server saw names the one of the device behind it, which the other side needs for nothing.
    if (words[kBehind] != "raddr" || words[kBehindPort].empty()) {
        return std::string(candidate);
    }

    std::string result(candidate.substr(0, static_cast<std::size_t>(words[kBehindAddress].data() - candidate.data())));
    result += "0.0.0.0 rport 0";
    const char* const rest = words[kBehindPort].data() + words[kBehindPort].size();
    result += candidate.substr(static_cast<std::size_t>(rest - candidate.data()));
    return result;
}

// An address in another form or a name that a system may look up in the network of the player stays out too.
std::optional<std::string> WebRtcSignal::refusePrivate(std::string_view candidate) {
    if (candidate.empty()) {
        return std::string();
    }

    const std::array<std::string_view, kWords> words = split(candidate);
    const std::string_view text = words[kAddress];
    const std::optional<NetworkAddress> address = NetworkAddress::parse(text);
    const bool allowed = address ? address->isHost() && !address->isPrivate() : isBrowserName(text);
    return allowed && words[kTypeMark] == "typ" ? std::optional(std::string(candidate)) : std::nullopt;
}

std::array<std::string_view, WebRtcSignal::kWords> WebRtcSignal::split(std::string_view candidate) noexcept {
    constexpr std::string_view kSpaces = " \t\r\n\v\f";
    for (const std::string_view prefix : {kLinePrefix, kPrefix}) {
        candidate.remove_prefix(candidate.starts_with(prefix) ? prefix.size() : 0);
    }

    std::array<std::string_view, kWords> words;
    for (std::string_view& word : words) {
        candidate.remove_prefix(std::min(candidate.find_first_not_of(kSpaces), candidate.size()));
        word = candidate.substr(0, candidate.find_first_of(kSpaces));
        candidate.remove_prefix(word.size());
    }

    return words;
}

// The name is a random UUID, such as `1f4712db-ea17-4bcf-a596-105139dfd8bf.local`.
bool WebRtcSignal::isBrowserName(std::string_view address) noexcept {
    if (address.size() != kBrowserNameSize + kBrowserSuffix.size() || !address.ends_with(kBrowserSuffix)) {
        return false;
    }

    for (std::size_t index = 0; index < kBrowserNameSize; ++index) {
        const char letter = address[index];
        const bool dash = index == 8 || index == 13 || index == 18 || index == 23;
        const bool digit = (letter >= '0' && letter <= '9') || (letter >= 'a' && letter <= 'f') || (letter >= 'A' && letter <= 'F');
        if (dash ? letter != '-' : !digit) {
            return false;
        }
    }

    return true;
}

} // namespace haylen::net
