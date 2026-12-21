// The command "haylen engine contract" generates this file from `engine/tests/data/contract/description/test.json`, and the digest of the rest of the file is `bd44d3f1e6c1e81a892102d4ea7f9e74ebc5ab149ef08806240625cf2e00d056`.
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

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static PainterProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<PainterProvider*>(object.self) : nullptr;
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
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, PainterClient::kName, "paint", {}}, [&] { *result = static_cast<PainterProvider*>(self)->paint(strokes); });
    }

    [[nodiscard]] static const HaylenTestPainterTable& getTable() noexcept {
        static constexpr HaylenTestPainterTable table{.paint = &PainterProvider::paintEntry};
        return table;
    }
};

} // namespace haylen::test
