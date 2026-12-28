// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `20a81ce9cc26373303392317398d513052f58c594a2a317aab22d5eefdb02665`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenUi.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::ui {

// The client of the service `haylen.ui.FilePreviews`, which calls the table of its provider. The views that a `filePreview` shows a file of the package with, by the asset type of the file: the image view for textures and vector images, the sound view for sounds, the video view for videos, the model view for models, and those that apps and plugins add. The view added last for a type answers, and the one before it answers again once that one leaves.
class FilePreviewsClient final {
  public:
    // The node that shows a file.
    struct View {
        static constexpr std::uint64_t kType = HAYLEN_UI_FILE_PREVIEWS_VIEW_TYPE;
        static constexpr std::string_view kTypeName = "haylen.ui.FilePreviews.View";

        std::string_view kind{};
        std::string_view property{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenUiFilePreviewsView toC(const View& value) noexcept {
            HaylenUiFilePreviewsView result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.kind = haylen::core::ContractValues::toC(value.kind);
            result.property = haylen::core::ContractValues::toC(value.property);
            return result;
        }
        [[nodiscard]] static View fromC(const HaylenUiFilePreviewsView& value) noexcept {
            View result;
            result.kind = haylen::core::ContractValues::fromC(value.kind);
            result.property = haylen::core::ContractValues::fromC(value.property);
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.ui.FilePreviews";

    FilePreviewsClient() = default;
    explicit FilePreviewsClient(HaylenObject object) noexcept : table(static_cast<const HaylenUiFilePreviewsTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    HaylenHandle add(std::string_view type, const FilePreviewsClient::View& view, HaylenOwner owner) const {
        const HaylenUiFilePreviewsView viewValue = FilePreviewsClient::View::toC(view);
        HaylenHandle result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->add(self, haylen::core::ContractValues::toC(type), &viewValue, owner, &result, failure.getError());
        failure.check(code, kName, "add");
        return result;
    }

    void remove(HaylenHandle view) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->remove(self, view, failure.getError());
        failure.check(code, kName, "remove");
    }

  private:
    const HaylenUiFilePreviewsTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::ui
