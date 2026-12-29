// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `f2a04f308ea436d0be55078f7353ca573b49863f54c5cd8806674601e347b727`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/ui/FilePreviewsClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.FilePreviews`, whose object fills the table of the contract with the functions of the class.
class FilePreviewsProvider {
  public:
    virtual ~FilePreviewsProvider() = default;

    FilePreviewsProvider(const FilePreviewsProvider&) = delete;
    FilePreviewsProvider& operator=(const FilePreviewsProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] FilePreviewsClient getClient() noexcept {
        return FilePreviewsClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static FilePreviewsProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<FilePreviewsProvider*>(object.self) : nullptr;
    }

    // Where the host writes the object that the provider stands in front of, once `PluginDefinition::wrap` wraps the service with it.
    [[nodiscard]] HaylenObject& getInnerObject() noexcept {
        return inner;
    }

    // The client of the object that the provider stands in front of, which also answers every function that may be left out and that the class does not override.
    [[nodiscard]] FilePreviewsClient getInner() const noexcept {
        return FilePreviewsClient(inner);
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual HaylenHandle add(std::string_view type, const FilePreviewsClient::View& view, HaylenOwner owner) = 0;
    virtual void remove(HaylenHandle view) = 0;

  protected:
    FilePreviewsProvider() = default;

  private:
    HaylenObject inner{};

    static HaylenResult addEntry(void* self, HaylenString type, const HaylenUiFilePreviewsView* view, HaylenOwner owner, HaylenHandle* result, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FilePreviewsClient::kName, "add", {{view == nullptr ? nullptr : &view->header, HAYLEN_UI_FILE_PREVIEWS_VIEW_TYPE, "haylen.ui.FilePreviews.View"}}}, [&] {
            haylen::core::ContractChain::requireKnown(view->header.next, static_cast<FilePreviewsProvider*>(self)->getKnownChains(), FilePreviewsClient::kName, "add");
            haylen::core::ContractArguments::requireOwner(owner, FilePreviewsClient::kName, "add", "owner");
            *result = static_cast<FilePreviewsProvider*>(self)->add(haylen::core::ContractValues::fromC(type), FilePreviewsClient::View::fromC(*view), owner);
        });
        // clang-format on
    }

    static HaylenResult removeEntry(void* self, HaylenHandle view, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, FilePreviewsClient::kName, "remove", {}}, [&] { static_cast<FilePreviewsProvider*>(self)->remove(view); });
    }

    [[nodiscard]] static const HaylenUiFilePreviewsTable& getTable() noexcept {
        static constexpr HaylenUiFilePreviewsTable table{.add = &FilePreviewsProvider::addEntry, .remove = &FilePreviewsProvider::removeEntry};
        return table;
    }
};

} // namespace haylen::ui
