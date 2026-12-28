#include "audio/OpusDecoder.hpp"

#include <memory>
#include <utility>

#include "audio/OpusStream.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::audio {

bool OpusDecoder::recognizes(io::PackageReader& reader) const {
    return OpusStream::isOpus(reader);
}

std::unique_ptr<Decoder::Stream> OpusDecoder::open(std::shared_ptr<io::PackageReader> reader) const {
    return std::make_unique<OpusStream>(std::move(reader));
}

} // namespace haylen::audio
