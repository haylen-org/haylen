// The command "haylen engine contract" generates this file from `engine/contract/graphics3d.json`, and the digest of the rest of the file is `da52936e34e5f4647e903da4be90be3f4757ea085549a8e4ba6e3d3e816db591`.
#pragma once

#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractChain.hpp"
#include "haylen/core/ContractChecks.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::graphics3d {

// The base of an implementation of `haylen.graphics3d.BehaviorCall3D`, whose object fills the table of the contract with the functions of the class.
class BehaviorCall3DProvider {
  public:
    virtual ~BehaviorCall3DProvider() = default;

    BehaviorCall3DProvider(const BehaviorCall3DProvider&) = delete;
    BehaviorCall3DProvider& operator=(const BehaviorCall3DProvider&) = delete;

    [[nodiscard]] HaylenObject getObject() noexcept {
        return {&getTable(), this};
    }

    // The client of this object, which a plugin hands to a registry or to another plugin that calls it.
    [[nodiscard]] BehaviorCall3DClient getClient() noexcept {
        return BehaviorCall3DClient(getObject());
    }

    // Returns the provider of C++ behind an object, or null for an object that another implementation made, such as a plugin of another language, so a service takes its own objects back without a call through their table.
    [[nodiscard]] static BehaviorCall3DProvider* findProvider(HaylenObject object) noexcept {
        return object.table == &getTable() ? static_cast<BehaviorCall3DProvider*>(object.self) : nullptr;
    }

    // The types of the structs that the provider reads from the chains of the structs of its calls, so a call that chains another struct that its writer marks as required fails with `unsupported`.
    [[nodiscard]] virtual std::span<const std::uint64_t> getKnownChains() const noexcept {
        return {};
    }

    [[nodiscard]] virtual BehaviorCall3DClient::Value getInput(std::uint32_t input) = 0;
    virtual void setOutput(std::uint32_t output, const BehaviorCall3DClient::Value& value) = 0;
    virtual void follow(std::uint32_t flow) = 0;
    virtual void resume(std::uint32_t step) = 0;
    [[nodiscard]] virtual bool delay(std::uint32_t flow, double seconds) = 0;
    virtual void cancelDelays() noexcept = 0;
    [[nodiscard]] virtual std::int64_t getState(std::uint32_t index) = 0;
    virtual void setState(std::uint32_t index, std::int64_t value) = 0;
    [[nodiscard]] virtual BehaviorCall3DClient::Value getProperty(std::string_view pointer) = 0;
    virtual void setProperty(std::string_view pointer, const BehaviorCall3DClient::Value& value) = 0;
    [[nodiscard]] virtual double getTime() noexcept = 0;

  protected:
    BehaviorCall3DProvider() = default;

  private:
    static HaylenResult getInputEntry(void* self, uint32_t input, HaylenGraphics3DBehaviorCall3DValue* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "getInput", {}}, [&] { *result = BehaviorCall3DClient::Value::toC(static_cast<BehaviorCall3DProvider*>(self)->getInput(input)); });
    }

    static HaylenResult setOutputEntry(void* self, uint32_t output, const HaylenGraphics3DBehaviorCall3DValue* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "setOutput", {{value == nullptr ? nullptr : &value->header, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE, "haylen.graphics3d.BehaviorCall3D.Value"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<BehaviorCall3DProvider*>(self)->getKnownChains(), BehaviorCall3DClient::kName, "setOutput");
            static_cast<BehaviorCall3DProvider*>(self)->setOutput(output, BehaviorCall3DClient::Value::fromC(*value));
        });
        // clang-format on
    }

    static HaylenResult followEntry(void* self, uint32_t flow, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "follow", {}}, [&] { static_cast<BehaviorCall3DProvider*>(self)->follow(flow); });
    }

    static HaylenResult resumeEntry(void* self, uint32_t step, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "resume", {}}, [&] { static_cast<BehaviorCall3DProvider*>(self)->resume(step); });
    }

    static HaylenResult delayEntry(void* self, uint32_t flow, double seconds, bool* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "delay", {}}, [&] { *result = static_cast<BehaviorCall3DProvider*>(self)->delay(flow, seconds); });
    }

    static void cancelDelaysEntry(void* self) noexcept {
        haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "cancelDelays", {}}, [&]() noexcept { static_cast<BehaviorCall3DProvider*>(self)->cancelDelays(); });
    }

    static HaylenResult getStateEntry(void* self, uint32_t index, int64_t* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "getState", {}}, [&] { *result = static_cast<BehaviorCall3DProvider*>(self)->getState(index); });
    }

    static HaylenResult setStateEntry(void* self, uint32_t index, int64_t value, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "setState", {}}, [&] { static_cast<BehaviorCall3DProvider*>(self)->setState(index, value); });
    }

    static HaylenResult getPropertyEntry(void* self, HaylenString pointer, HaylenGraphics3DBehaviorCall3DValue* result, HaylenError* error) noexcept {
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "getProperty", {}}, [&] { *result = BehaviorCall3DClient::Value::toC(static_cast<BehaviorCall3DProvider*>(self)->getProperty(haylen::core::ContractValues::fromC(pointer))); });
    }

    static HaylenResult setPropertyEntry(void* self, HaylenString pointer, const HaylenGraphics3DBehaviorCall3DValue* value, HaylenError* error) noexcept {
        // clang-format off
        return haylen::core::ContractGuard::run(error, {haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "setProperty", {{value == nullptr ? nullptr : &value->header, HAYLEN_GRAPHICS3D_BEHAVIOR_CALL3D_VALUE_TYPE, "haylen.graphics3d.BehaviorCall3D.Value"}}}, [&] {
            haylen::core::ContractChain::requireKnown(value->header.next, static_cast<BehaviorCall3DProvider*>(self)->getKnownChains(), BehaviorCall3DClient::kName, "setProperty");
            static_cast<BehaviorCall3DProvider*>(self)->setProperty(haylen::core::ContractValues::fromC(pointer), BehaviorCall3DClient::Value::fromC(*value));
        });
        // clang-format on
    }

    static double getTimeEntry(void* self) noexcept {
        return haylen::core::ContractGuard::call({haylen::core::ContractChecks::Thread::Frame, BehaviorCall3DClient::kName, "getTime", {}}, [&]() noexcept { return static_cast<BehaviorCall3DProvider*>(self)->getTime(); });
    }

    [[nodiscard]] static const HaylenGraphics3DBehaviorCall3DTable& getTable() noexcept {
        static constexpr HaylenGraphics3DBehaviorCall3DTable table{.getInput = &BehaviorCall3DProvider::getInputEntry, .setOutput = &BehaviorCall3DProvider::setOutputEntry, .follow = &BehaviorCall3DProvider::followEntry, .resume = &BehaviorCall3DProvider::resumeEntry, .delay = &BehaviorCall3DProvider::delayEntry, .cancelDelays = &BehaviorCall3DProvider::cancelDelaysEntry, .getState = &BehaviorCall3DProvider::getStateEntry, .setState = &BehaviorCall3DProvider::setStateEntry, .getProperty = &BehaviorCall3DProvider::getPropertyEntry, .setProperty = &BehaviorCall3DProvider::setPropertyEntry, .getTime = &BehaviorCall3DProvider::getTimeEntry};
        return table;
    }
};

} // namespace haylen::graphics3d
