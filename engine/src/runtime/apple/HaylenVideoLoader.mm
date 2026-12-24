#import "runtime/apple/HaylenVideoLoader.h"

#import <UniformTypeIdentifiers/UniformTypeIdentifiers.h>

#include <algorithm>
#include <cstdint>
#include <exception>
#include <span>
#include <utility>
#include <vector>

#include "haylen/core/ExceptionText.hpp"
#include "haylen/platform/BoundaryGuard.hpp"
#import "runtime/apple/Strings.hpp"

using haylen::platform::BoundaryGuard;

@implementation HaylenVideoLoader {
    std::shared_ptr<haylen::io::PackageReader> file;
    std::vector<std::uint8_t> block;
    std::uint64_t blockStart;
    NSString* contentType;
}

- (instancetype)initWithFile:(std::shared_ptr<haylen::io::PackageReader>)reader extension:(NSString*)extension {
    self = [super init];
    file = std::move(reader);
    UTType* type = [UTType typeWithFilenameExtension:extension];
    contentType = type != nil ? type.identifier : UTTypeMPEG4Movie.identifier;
    return self;
}

// AVFoundation reads the header of a video a few bytes at a time, forward and back, so the loader reads whole blocks of the file and keeps the last one, since a compressed entry of a zip starts over for each read that goes back. A block that fails to read leaves none.
- (std::span<const std::uint8_t>)bytesAt:(std::uint64_t)offset until:(std::uint64_t)end {
    constexpr std::uint64_t kBlockSize = 1U << 20U;
    const std::uint64_t start = offset / kBlockSize * kBlockSize;
    if (block.empty() || blockStart != start) {
        std::vector<std::uint8_t> next = std::exchange(block, {});
        next.resize(static_cast<std::size_t>(kBlockSize));
        next.resize(file->read(start, next));
        block = std::move(next);
        blockStart = start;
    }

    const std::uint64_t stop = std::min(end, start + block.size());
    return offset < stop ? std::span<const std::uint8_t>(block).subspan(static_cast<std::size_t>(offset - start), static_cast<std::size_t>(stop - offset)) : std::span<const std::uint8_t>();
}

// The bytes of a package are there at any time, which the loader tells AVFoundation, so it asks only for what it reads next. Without it, it asks for the whole rest of the file and keeps it, so a long video would lie in memory whole.
- (BOOL)resourceLoader:(AVAssetResourceLoader*)resourceLoader shouldWaitForLoadingOfRequestedResource:(AVAssetResourceLoadingRequest*)request {
    // clang-format off
    return BoundaryGuard::run(__func__, NO, [&]() -> BOOL {
        const std::uint64_t size = file->getSize();
        if (AVAssetResourceLoadingContentInformationRequest* information = request.contentInformationRequest) {
            information.contentType = contentType;
            information.contentLength = static_cast<long long>(size);
            information.byteRangeAccessSupported = YES;
            information.entireLengthAvailableOnDemand = YES;
        }

        if (AVAssetResourceLoadingDataRequest* data = request.dataRequest) {
            const auto offset = static_cast<std::uint64_t>(std::max<long long>(data.requestedOffset, 0));
            const std::uint64_t end = data.requestsAllDataToEndOfResource ? size : std::min(size, offset + static_cast<std::uint64_t>(data.requestedLength));
            try {
                for (std::uint64_t at = offset; at < end && !request.isCancelled;) {
                    @autoreleasepool {
                        const std::span<const std::uint8_t> bytes = [self bytesAt:at until:end];
                        if (bytes.empty()) {
                            break;
                        }

                        [data respondWithData:[NSData dataWithBytes:bytes.data() length:bytes.size()]];
                        at += bytes.size();
                    }
                }
            } catch (const std::exception& error) {
                [request finishLoadingWithError:[NSError errorWithDomain:@"dev.haylen" code:1 userInfo:@{NSLocalizedDescriptionKey : haylen::platform::apple::Strings::toNSString(haylen::core::ExceptionText::describe(error))}]];
                return YES;
            }
        }

        [request finishLoading];
        return YES;
    });
    // clang-format on
}

@end
