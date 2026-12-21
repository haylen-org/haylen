// The command "haylen engine contract" generates this file from `engine/contract/ui.json`, and the digest of the rest of the file is `8c4f18018c02879fcb0151d1d469d9de06e5aa389945c9b3a09550bcb3fc04cc`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"
#include "haylen/math/Color.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/ui/PainterClient.hpp"

namespace haylen::ui {

// The base of an implementation of `haylen.ui.Painter`, whose object fills the table of the contract with the functions of the class.
class PainterProvider {
  public:
    virtual ~PainterProvider() = default;

    PainterProvider(const PainterProvider&) = delete;
    PainterProvider& operator=(const PainterProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] PainterClient getClient() noexcept {
        return PainterClient(getObject());
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void fillRect(math::Rect2D bounds, float radius, math::Color color) noexcept = 0;
    virtual void strokeRect(math::Rect2D bounds, float radius, float width, math::Color color) noexcept = 0;
    virtual void fillCircle(math::Vec2 center, float radius, math::Color color) noexcept = 0;
    virtual void drawLine(math::Vec2 from, math::Vec2 to, float width, math::Color color) noexcept = 0;
    virtual void drawText(math::Rect2D bounds, std::string_view text, math::Color color) = 0;
    virtual void drawImage(std::string_view path, math::Rect2D bounds, math::Color tint) = 0;
    virtual void pushClip(math::Rect2D bounds, float radius) noexcept = 0;
    virtual void popClip() = 0;

  protected:
    PainterProvider() = default;

  private:
    static void fillRectEntry(void* self, HaylenRect bounds, float radius, HaylenColor color) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, PainterClient::kName, "fillRect", {}}, [&]() noexcept { static_cast<PainterProvider*>(self)->fillRect(core::ContractValues::fromC(bounds), radius, core::ContractValues::fromC(color)); });
    }

    static void strokeRectEntry(void* self, HaylenRect bounds, float radius, float width, HaylenColor color) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, PainterClient::kName, "strokeRect", {}}, [&]() noexcept { static_cast<PainterProvider*>(self)->strokeRect(core::ContractValues::fromC(bounds), radius, width, core::ContractValues::fromC(color)); });
    }

    static void fillCircleEntry(void* self, HaylenVec2 center, float radius, HaylenColor color) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, PainterClient::kName, "fillCircle", {}}, [&]() noexcept { static_cast<PainterProvider*>(self)->fillCircle(core::ContractValues::fromC(center), radius, core::ContractValues::fromC(color)); });
    }

    static void drawLineEntry(void* self, HaylenVec2 from, HaylenVec2 to, float width, HaylenColor color) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, PainterClient::kName, "drawLine", {}}, [&]() noexcept { static_cast<PainterProvider*>(self)->drawLine(core::ContractValues::fromC(from), core::ContractValues::fromC(to), width, core::ContractValues::fromC(color)); });
    }

    static HaylenResult drawTextEntry(void* self, HaylenRect bounds, HaylenString text, HaylenColor color, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, PainterClient::kName, "drawText", {}}, [&] { static_cast<PainterProvider*>(self)->drawText(core::ContractValues::fromC(bounds), core::ContractValues::fromC(text), core::ContractValues::fromC(color)); });
    }

    static HaylenResult drawImageEntry(void* self, HaylenString path, HaylenRect bounds, HaylenColor tint, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, PainterClient::kName, "drawImage", {}}, [&] { static_cast<PainterProvider*>(self)->drawImage(core::ContractValues::fromC(path), core::ContractValues::fromC(bounds), core::ContractValues::fromC(tint)); });
    }

    static void pushClipEntry(void* self, HaylenRect bounds, float radius) noexcept {
        core::ContractGuard::call({core::ContractChecks::Thread::Frame, PainterClient::kName, "pushClip", {}}, [&]() noexcept { static_cast<PainterProvider*>(self)->pushClip(core::ContractValues::fromC(bounds), radius); });
    }

    static HaylenResult popClipEntry(void* self, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, PainterClient::kName, "popClip", {}}, [&] { static_cast<PainterProvider*>(self)->popClip(); });
    }

    [[nodiscard]] static const HaylenUiPainterTable& getTable() noexcept {
        static constexpr HaylenUiPainterTable table{.fillRect = &PainterProvider::fillRectEntry, .strokeRect = &PainterProvider::strokeRectEntry, .fillCircle = &PainterProvider::fillCircleEntry, .drawLine = &PainterProvider::drawLineEntry, .drawText = &PainterProvider::drawTextEntry, .drawImage = &PainterProvider::drawImageEntry, .pushClip = &PainterProvider::pushClipEntry, .popClip = &PainterProvider::popClipEntry};
        return table;
    }
};

} // namespace haylen::ui
