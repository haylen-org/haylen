#include "graphics/ContractVectorFormat.hpp"

#include <format>
#include <stdexcept>

#include "graphics/ContractVectorPicture.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::graphics {

ContractVectorFormat::ContractVectorFormat(VectorFormatClient format) : client(format) {
    client.listExtensions(HaylenSink{.write = &ContractVectorFormat::collect, .user = &extensions});
    views.assign(extensions.begin(), extensions.end());
}

std::span<const std::string_view> ContractVectorFormat::getExtensions() const noexcept {
    return views;
}

bool ContractVectorFormat::recognizes(std::span<const std::uint8_t> encoded) const {
    return calls->ask([&] { return client.recognizes(std::as_bytes(encoded)); });
}

// The plugin never hears the name of the file, so the reason that it gives follows the name here.
std::unique_ptr<const VectorPicture> ContractVectorFormat::open(std::span<const std::uint8_t> encoded, std::string_view file) const {
    try {
        // clang-format off
        return calls->run([&] { return std::make_unique<ContractVectorPicture>(client.open(std::as_bytes(encoded))); });
        // clang-format on
    } catch (const core::ContractError& failure) {
        throw std::runtime_error(std::format("{} could not be read. {}", Image::describe(file), failure.what()));
    }
}

void ContractVectorFormat::collect(void* user, const void* item) {
    // clang-format off
    platform::BoundaryGuard::run(__func__, [user, item] {
        const VectorFormatClient::Extension extension = core::ContractStruct::read<VectorFormatClient::Extension>(item);
        static_cast<std::vector<std::string>*>(user)->emplace_back(extension.text);
    });
    // clang-format on
}

} // namespace haylen::graphics
