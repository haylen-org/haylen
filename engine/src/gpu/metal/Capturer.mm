#include "gpu/metal/Capturer.hpp"

#include <format>
#include <stdexcept>
#include <string>

namespace haylen::gpu::metal {

std::unique_ptr<Capturer> Capturer::find(id<MTLDevice> device) {
    if (![[MTLCaptureManager sharedCaptureManager] supportsDestination:MTLCaptureDestinationGPUTraceDocument]) {
        return nullptr;
    }

    return std::unique_ptr<Capturer>(new Capturer(device));
}

void Capturer::start(const std::filesystem::path& path) {
    document = path;
    document += ".gputrace";
    const std::string text = document.string();
    MTLCaptureDescriptor* descriptor = [MTLCaptureDescriptor new];
    descriptor.captureObject = device;
    descriptor.destination = MTLCaptureDestinationGPUTraceDocument;
    descriptor.outputURL = [NSURL fileURLWithPath:[[NSString alloc] initWithBytes:text.data() length:text.size() encoding:NSUTF8StringEncoding]];

    NSError* error = nil;
    if (![[MTLCaptureManager sharedCaptureManager] startCaptureWithDescriptor:descriptor error:&error]) {
        throw std::runtime_error(std::format("Metal did not start the capture: {}", error == nil ? "it gave no reason." : error.localizedDescription.UTF8String));
    }
}

std::filesystem::path Capturer::finish() {
    [[MTLCaptureManager sharedCaptureManager] stopCapture];
    std::error_code error;
    if (!std::filesystem::exists(document, error)) {
        throw std::runtime_error(std::format("Metal wrote no GPU trace at \"{}\".", document.string()));
    }

    return document;
}

} // namespace haylen::gpu::metal
