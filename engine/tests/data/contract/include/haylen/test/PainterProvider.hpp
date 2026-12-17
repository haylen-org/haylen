// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `aeada810c3db2e093aa09f840b44e581248933e13f6d4fc1d7781e501e80145d`.
#pragma once

#include <cstdint>
#include <span>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractChecks.hpp"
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

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual std::uint32_t paint(std::uint32_t strokes) = 0;

  protected:
    PainterProvider() = default;

  private:
    static HaylenResult paintEntry(void* self, uint32_t strokes, uint32_t* result, HaylenError* error) noexcept {
        return core::ContractGuard::run(error, {core::ContractChecks::Thread::Frame, PainterClient::kName, "paint", {}}, [&] { *result = static_cast<PainterProvider*>(self)->paint(strokes); });
    }

    [[nodiscard]] static const HaylenTestPainterTable& getTable() noexcept {
        static constexpr HaylenTestPainterTable table{.paint = &PainterProvider::paintEntry};
        return table;
    }
};

} // namespace haylen::test
