// The command "haylen engine contract" generates this file from `engine/contract/scenes.json`, and the digest of the rest of the file is `044c1a967dfdec734897c66d8b8715f33d5048ad0b8889c45679a091b8b2c5c2`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/scenes/LoadingViewClient.hpp"

namespace haylen::scenes {

// The base of an implementation of `haylen.scenes.LoadingView`, whose object fills the table of the contract with the functions of the class.
class LoadingViewProvider {
  public:
    virtual ~LoadingViewProvider() = default;

    LoadingViewProvider(const LoadingViewProvider&) = delete;
    LoadingViewProvider& operator=(const LoadingViewProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] LoadingViewClient getClient() noexcept {
        return LoadingViewClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static LoadingViewProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<LoadingViewProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void enter() = 0;
    virtual void exit() = 0;
    virtual void update(float delta, const LoadingViewClient::Progress& progress) = 0;
    virtual void render(const LoadingViewClient::Progress& progress) = 0;
    virtual void ui(const LoadingViewClient::Progress& progress) = 0;
    virtual void release() noexcept = 0;

  protected:
    LoadingViewProvider() = default;

  private:
    static HaylenResult enterEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LoadingViewClient::kName, "enter", {}}, [&] { static_cast<LoadingViewProvider*>(self)->enter(); });
    }

    static HaylenResult exitEntry(void* self, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LoadingViewClient::kName, "exit", {}}, [&] { static_cast<LoadingViewProvider*>(self)->exit(); });
    }

    static HaylenResult updateEntry(void* self, float delta, const HaylenScenesLoadingViewProgress* progress, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LoadingViewClient::kName, "update", {{progress == nullptr ? nullptr : &progress->header, HAYLEN_SCENES_LOADING_VIEW_PROGRESS_TYPE, "haylen.scenes.LoadingView.Progress"}}}, [&] {
            haylen::core::ContractChain::requireKnown(progress->header.next, static_cast<LoadingViewProvider*>(self)->getKnownChains(), LoadingViewClient::kName, "update");
            static_cast<LoadingViewProvider*>(self)->update(delta, LoadingViewClient::Progress::fromC(*progress));
        });
        // clang-format on
    }

    static HaylenResult renderEntry(void* self, const HaylenScenesLoadingViewProgress* progress, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LoadingViewClient::kName, "render", {{progress == nullptr ? nullptr : &progress->header, HAYLEN_SCENES_LOADING_VIEW_PROGRESS_TYPE, "haylen.scenes.LoadingView.Progress"}}}, [&] {
            haylen::core::ContractChain::requireKnown(progress->header.next, static_cast<LoadingViewProvider*>(self)->getKnownChains(), LoadingViewClient::kName, "render");
            static_cast<LoadingViewProvider*>(self)->render(LoadingViewClient::Progress::fromC(*progress));
        });
        // clang-format on
    }

    static HaylenResult uiEntry(void* self, const HaylenScenesLoadingViewProgress* progress, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, LoadingViewClient::kName, "ui", {{progress == nullptr ? nullptr : &progress->header, HAYLEN_SCENES_LOADING_VIEW_PROGRESS_TYPE, "haylen.scenes.LoadingView.Progress"}}}, [&] {
            haylen::core::ContractChain::requireKnown(progress->header.next, static_cast<LoadingViewProvider*>(self)->getKnownChains(), LoadingViewClient::kName, "ui");
            static_cast<LoadingViewProvider*>(self)->ui(LoadingViewClient::Progress::fromC(*progress));
        });
        // clang-format on
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, LoadingViewClient::kName, "release", {}}, [&]() noexcept { static_cast<LoadingViewProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenScenesLoadingViewTable& getTable() noexcept {
        static constexpr HaylenScenesLoadingViewTable table{.enter = &LoadingViewProvider::enterEntry, .exit = &LoadingViewProvider::exitEntry, .update = &LoadingViewProvider::updateEntry, .render = &LoadingViewProvider::renderEntry, .ui = &LoadingViewProvider::uiEntry, .release = &LoadingViewProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::scenes
