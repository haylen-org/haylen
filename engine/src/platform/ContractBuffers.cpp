#include "platform/ContractBuffers.hpp"

#include "haylen/core/ContractValues.hpp"

namespace haylen::platform {

std::vector<HaylenBytes> ContractBuffers::toC(std::span<const std::vector<std::byte>> buffers) {
    std::vector<HaylenBytes> result;
    result.reserve(buffers.size());
    for (const std::vector<std::byte>& buffer : buffers) {
        result.push_back(core::ContractValues::toC(std::span<const std::byte>(buffer)));
    }

    return result;
}

std::vector<varn_dataview*> ContractBuffers::toC(std::span<const varn::dataview::DataView> views) {
    std::vector<varn_dataview*> result;
    result.reserve(views.size());
    for (const varn::dataview::DataView& view : views) {
        result.push_back(view.handle());
    }

    return result;
}

std::vector<HaylenString> ContractBuffers::toC(std::span<const std::string> texts) {
    std::vector<HaylenString> result;
    result.reserve(texts.size());
    for (const std::string& text : texts) {
        result.push_back(core::ContractValues::toC(text));
    }

    return result;
}

std::vector<std::vector<std::byte>> ContractBuffers::copy(std::span<const HaylenBytes> buffers) {
    std::vector<std::vector<std::byte>> result;
    result.reserve(buffers.size());
    for (const HaylenBytes buffer : buffers) {
        const std::span<const std::byte> bytes = core::ContractValues::fromC(buffer);
        result.emplace_back(bytes.begin(), bytes.end());
    }

    return result;
}

std::vector<varn::dataview::DataView> ContractBuffers::share(std::span<varn_dataview* const> views) {
    std::vector<varn::dataview::DataView> result;
    result.reserve(views.size());
    for (varn_dataview* view : views) {
        result.push_back(varn::dataview::DataView::share(view));
    }

    return result;
}

} // namespace haylen::platform
