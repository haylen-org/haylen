#include "ui/FilePreviewsService.hpp"

#include <format>
#include <stdexcept>
#include <string>
#include <utility>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/ui/ComponentRegistry.hpp"
#include "haylen/ui/Ui.hpp"
#include "haylen/ui/tools/FilePreviews.hpp"

namespace haylen::ui {

HaylenHandle FilePreviewsService::add(std::string_view type, const FilePreviewsClient::View& view, HaylenOwner owner) {
    const core::Lifetime lifetime = engine->getKernel().getLifetimes().toLifetime(owner);
    try {
        return handles.add(ui.getComponents().getFilePreviews().add(std::string(type), {.kind = std::string(view.kind), .property = std::string(view.property)}, lifetime));
    } catch (const std::invalid_argument& error) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, error.what());
    }
}

void FilePreviewsService::remove(HaylenHandle view) {
    handles.remove(view, std::format("The view of file previews {}", view));
}

} // namespace haylen::ui
