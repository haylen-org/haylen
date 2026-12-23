#include "platform/DataViewsService.hpp"

#include <algorithm>
#include <new>
#include <utility>

#include "haylen/core/ContractError.hpp"
#include "varn/dataview/DataView.h"
#include "varn/dataview/DataViewJson.h"

namespace haylen::platform {

void DataViewsService::require(const varn_dataview* view) {
    if (view == nullptr) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A function of the data views needs a view.");
    }
}

varn_dataview* DataViewsService::allocate(std::uint64_t size) {
    try {
        // A size past the address space of the platform, which has 32 bits on the web, is memory that no allocation gives.
        if (!std::in_range<std::size_t>(size)) {
            throw std::bad_alloc();
        }

        return varn::dataview::DataView::allocate(static_cast<std::size_t>(size)).detach();
    } catch (const std::bad_alloc&) {
        throw core::ContractError(HAYLEN_RESULT_OUT_OF_MEMORY, "The memory of a data view of that size could not be allocated.");
    }
}

void DataViewsService::retain(varn_dataview* view) {
    require(view);
    static_cast<void>(varn::dataview::DataView::share(view).detach());
}

void DataViewsService::release(varn_dataview* view) {
    require(view);
    varn::dataview::DataView::adopt(view).reset();
}

std::span<const std::byte> DataViewsService::read(varn_dataview* view) {
    require(view);
    const varn::dataview::DataView shared = varn::dataview::DataView::share(view);
    return {shared.data(), shared.size()};
}

void DataViewsService::write(varn_dataview* view, std::uint64_t offset, std::span<const std::byte> bytes) {
    require(view);
    const varn::dataview::DataView shared = varn::dataview::DataView::share(view);
    if (offset > shared.size() || bytes.size() > shared.size() - offset) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "The bytes written into a data view end past the end of the view.");
    }

    std::ranges::copy(bytes, shared.data() + offset);
}

std::string_view DataViewsService::getToken(varn_dataview* view) {
    require(view);
    token = varn::dataview::DataViewJson::write(varn::dataview::DataView::share(view)).dump();
    return token;
}

} // namespace haylen::platform
