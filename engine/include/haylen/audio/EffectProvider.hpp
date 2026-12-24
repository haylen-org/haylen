// The command "haylen engine contract" generates this file from `engine/contract/audio.json`, and the digest of the rest of the file is `cd810eb100ab9e64a1ffe202e8c1ebb7b107228ff3f1cdfa169a323e5bba6bbb`.
#pragma once

#include <cstddef>
#include <cstdint>
#include <span>

#include "haylen/audio/EffectClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::audio {

// The base of an implementation of `haylen.audio.Effect`, whose object fills the table of the contract with the functions of the class.
class EffectProvider {
  public:
    virtual ~EffectProvider() = default;

    EffectProvider(const EffectProvider&) = delete;
    EffectProvider& operator=(const EffectProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] EffectClient getClient() noexcept {
        return EffectClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static EffectProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<EffectProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    virtual void prepare(const EffectClient::Format& format) = 0;
    [[nodiscard]] virtual std::span<const std::byte> process(std::span<const std::byte> input, std::uint32_t frames) noexcept = 0;
    [[nodiscard]] virtual float getTail() noexcept = 0;
    virtual void release() noexcept = 0;

  protected:
    EffectProvider() = default;

  private:
    static HaylenResult prepareEntry(void* self, const HaylenAudioEffectFormat* format, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, EffectClient::kName, "prepare", {{format == nullptr ? nullptr : &format->header, HAYLEN_AUDIO_EFFECT_FORMAT_TYPE, "haylen.audio.Effect.Format"}}}, [&] {
            haylen::core::ContractChain::requireKnown(format->header.next, static_cast<EffectProvider*>(self)->getKnownChains(), EffectClient::kName, "prepare");
            static_cast<EffectProvider*>(self)->prepare(EffectClient::Format::fromC(*format));
        });
        // clang-format on
    }

    static HaylenBytes processEntry(void* self, HaylenBytes input, uint32_t frames) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return haylen::core::ContractValues::toC(static_cast<EffectProvider*>(self)->process(haylen::core::ContractValues::fromC(input), frames)); });
    }

    static float getTailEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call([&]() noexcept { return static_cast<EffectProvider*>(self)->getTail(); });
    }

    static void releaseEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, EffectClient::kName, "release", {}}, [&]() noexcept { static_cast<EffectProvider*>(self)->release(); });
    }

    [[nodiscard]] static const HaylenAudioEffectTable& getTable() noexcept {
        static constexpr HaylenAudioEffectTable table{.prepare = &EffectProvider::prepareEntry, .process = &EffectProvider::processEntry, .getTail = &EffectProvider::getTailEntry, .release = &EffectProvider::releaseEntry};
        return table;
    }
};

} // namespace haylen::audio
