#include "audio/VorbisDecoder.hpp"

#include <memory>
#include <utility>

#include "audio/VorbisStream.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::audio {

bool VorbisDecoder::recognizes(io::PackageReader& reader) const {
    return VorbisStream::isVorbis(reader);
}

std::unique_ptr<Decoder::Stream> VorbisDecoder::open(std::shared_ptr<io::PackageReader> reader) const {
    return std::make_unique<VorbisStream>(std::move(reader));
}

} // namespace haylen::audio
