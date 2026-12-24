// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `3bb413cd6db4ce6b4f9cc183f65ea3320931092dd3a7c21f12ca320d483f09cd`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/test/PainterClient.hpp"

namespace haylen::test {

// The base of an implementation of `haylen.test.Painter`, whose object fills the table of the contract with the functions of the class.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PainterProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PainterProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t paint(std::uint32_t strokes) = 0;
    virtual void drawOutline() noexcept {}
    virtual void fillArea() noexcept {}
    [[nodiscard]] virtual bool isWet() noexcept {
        return false;
    }
    [[nodiscard]] virtual float getThinning() noexcept {
        return 1.0F;
    }
    [[nodiscard]] virtual PainterClient::Finish getFinish() noexcept {
        return PainterClient::Finish::Gloss;
    }
    virtual void save(HaylenSink /*strokes*/) noexcept {}
    virtual void restore(std::uint32_t /*strokes*/) {}
    virtual void dry(HaylenCallback done) {
        haylen::core::ContractArguments::release(done);
        throw haylen::core::ContractError(HAYLEN_RESULT_UNSUPPORTED, "The painter dries no paint.");
    }

  protected:
    PainterProvider() = default;

  private:
    static HaylenResult paintEntry(void* self, uint32_t strokes, uint32_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "paint", {}}, [&] { *result = static_cast<PainterProvider*>(self)->paint(strokes); });
    }

    static void drawOutlineEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "drawOutline", {}}, [&]() noexcept { static_cast<PainterProvider*>(self)->drawOutline(); });
    }

    static void fillAreaEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "fillArea", {}}, [&]() noexcept { static_cast<PainterProvider*>(self)->fillArea(); });
    }

    static bool isWetEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "isWet", {}}, [&]() noexcept { return static_cast<PainterProvider*>(self)->isWet(); });
    }

    static float getThinningEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "getThinning", {}}, [&]() noexcept { return static_cast<PainterProvider*>(self)->getThinning(); });
    }

    static uint32_t getFinishEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "getFinish", {}}, [&]() noexcept { return static_cast<std::uint32_t>(static_cast<PainterProvider*>(self)->getFinish()); });
    }

    static void saveEntry(void* self, HaylenSink strokes) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "save", {}}, [&]() noexcept { static_cast<PainterProvider*>(self)->save(strokes); });
    }

    static HaylenResult restoreEntry(void* self, uint32_t strokes, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "restore", {}}, [&] { static_cast<PainterProvider*>(self)->restore(strokes); });
    }

    static HaylenResult dryEntry(void* self, HaylenCallback done, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "dry", {}}, [&]() noexcept {
            haylen::core::ContractArguments::release(done);
        }, [&](auto& handed) {
            handed.pass();
            static_cast<PainterProvider*>(self)->dry(done);
        });
        // clang-format on
    }

    [[nodiscard]] static const HaylenTestPainterTable& getTable() noexcept {
        static constexpr HaylenTestPainterTable table{.paint = &PainterProvider::paintEntry, .drawOutline = &PainterProvider::drawOutlineEntry, .fillArea = &PainterProvider::fillAreaEntry, .isWet = &PainterProvider::isWetEntry, .getThinning = &PainterProvider::getThinningEntry, .getFinish = &PainterProvider::getFinishEntry, .save = &PainterProvider::saveEntry, .restore = &PainterProvider::restoreEntry, .dry = &PainterProvider::dryEntry};
        return table;
    }
};

} // namespace haylen::test
