#include "haylen/audio/Decoders.hpp"

#include <algorithm>
#include <cstddef>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/io/PackageReader.hpp"

namespace haylen::audio {

core::Connection Decoders::add(std::shared_ptr<const Decoder> decoder, core::Lifetime owner) {
    if (!decoder || decoder->getExtensions().empty()) {
        throw std::invalid_argument("A sound decoder needs the extensions of the files of its format.");
    }

    for (const std::string_view extension : decoder->getExtensions()) {
        if (!extension.starts_with('.') || extension.size() < 2) {
            throw std::invalid_argument("The sound decoder names the extension \"" + std::string(extension) + "\". Name each extension with its dot, such as \".opus\".");
        }
    }

    return decoders.add(std::move(decoder), std::move(owner));
}

std::shared_ptr<const Decoder> Decoders::find(io::PackageReader& reader) const {
    if (std::shared_ptr<const Decoder> decoder = decoders.findLast([&](const Decoder& added) { return added.recognizes(reader); })) {
        return decoder;
    }

    std::string extensions;
    for (const std::string& extension : getExtensions()) {
        extensions += (extensions.empty() ? "" : ", ") + extension;
    }

    if (extensions.empty()) {
        throw std::runtime_error("Audio data cannot play, because no decoder of sounds runs. Take \"haylen.audio.vorbis\", \"haylen.audio.opus\" and \"haylen.audio.miniaudio\" out of \"engine.remove\" in \"haylen.json\", or add a plugin that decodes sounds.");
    }

    throw std::runtime_error("Audio data is not a file of a sound format that the engine or a plugin decodes, which are " + extensions + ".");
}

std::unique_ptr<Decoder::Stream> Decoders::open(std::shared_ptr<io::PackageReader> reader) const {
    const std::shared_ptr<const Decoder> decoder = find(*reader);
    return decoder->open(std::move(reader));
}

std::vector<std::string> Decoders::getExtensions() const {
    std::vector<std::string> extensions;
    // clang-format off
    decoders.forEachFromLast([&extensions](const Decoder& decoder) {
        for (const std::string_view extension : decoder.getExtensions()) {
            if (std::ranges::find(extensions, extension) == extensions.end()) {
                extensions.emplace_back(extension);
            }
        }
    });
    // clang-format on

    return extensions;
}

} // namespace haylen::audio
