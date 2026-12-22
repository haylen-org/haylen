// The command "haylen engine contract" generates this file from `engine/contract/physics3d.json`, and the digest of the rest of the file is `3d8b254f6719d73eebfa8b50173969e9485042c0ea13822628517d4f3e6eabc8`.
#pragma once

#include <functional>
#include <string_view>
#include <vector>

#include "haylen/3d/physics/WheeledVehicleMotion3DProvider.hpp"

namespace haylen::test {

// A fake of the interface `haylen.physics3d.WheeledVehicleMotion3D`, which records every call in `calls` and answers through the function of `answers` of the same name, or with an empty value and the release of the callbacks of the call while the test sets none.
class FakePhysics3DWheeledVehicleMotion3D final : public haylen::physics3d::WheeledVehicleMotion3DProvider {
  public:
    struct Answers {
        std::function<void(const haylen::physics3d::WheeledVehicleMotion3DClient::Input& value)> setInput;
        std::function<float()> getEngineRPM;
        std::function<std::int32_t()> getGear;
        std::function<void(std::int32_t value)> setGear;
        std::function<haylen::physics3d::WheeledVehicleMotion3DClient::WheelState(std::uint64_t index)> getWheel;
        std::function<void()> release;
    };

    Answers answers;
    std::vector<std::string_view> calls;

    void setInput(const haylen::physics3d::WheeledVehicleMotion3DClient::Input& value) override {
        calls.emplace_back("setInput");
        if (answers.setInput) {
            answers.setInput(value);
        }
    }

    [[nodiscard]] float getEngineRPM() noexcept override {
        calls.emplace_back("getEngineRPM");
        if (answers.getEngineRPM) {
            return answers.getEngineRPM();
        }
        return {};
    }

    [[nodiscard]] std::int32_t getGear() noexcept override {
        calls.emplace_back("getGear");
        if (answers.getGear) {
            return answers.getGear();
        }
        return {};
    }

    void setGear(std::int32_t value) noexcept override {
        calls.emplace_back("setGear");
        if (answers.setGear) {
            answers.setGear(value);
        }
    }

    [[nodiscard]] haylen::physics3d::WheeledVehicleMotion3DClient::WheelState getWheel(std::uint64_t index) noexcept override {
        calls.emplace_back("getWheel");
        if (answers.getWheel) {
            return answers.getWheel(index);
        }
        return {};
    }

    void release() noexcept override {
        calls.emplace_back("release");
        if (answers.release) {
            answers.release();
        }
    }
};

} // namespace haylen::test
