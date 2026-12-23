#pragma once

#include <cstdint>
#include <string>
#include <string_view>

#include "haylen/3d/graphics/BehaviorCall3DClient.hpp"
#include "haylen/3d/graphics/BehaviorCall3DProvider.hpp"
#include "haylen/3d/nodes/BehaviorCall3D.hpp"
#include "haylen/3d/nodes/BehaviorGraph3D.hpp"
#include "haylen/3d/nodes/BehaviorTarget3D.hpp"
#include "haylen/3d/nodes/BehaviorValue3D.hpp"

namespace haylen::graphics3d {

// Hands one run of a node of a behavior graph to the operation of a plugin, whose places it checks, since a plugin of any language may name any number. A node that only gives values activates nothing and changes nothing but its outputs.
class ContractBehaviorCall3D final : public BehaviorCall3DProvider {
  public:
    ContractBehaviorCall3D(nodes3d::BehaviorCall3D& run, std::uint32_t count, bool activated) noexcept : call(run), stateCount(count), active(activated), node(run.getPlayer().getGraph().getNodes()[run.getNode()]) {}

    [[nodiscard]] BehaviorCall3DClient::Value getInput(std::uint32_t input) override;
    void setOutput(std::uint32_t output, const BehaviorCall3DClient::Value& value) override;
    void follow(std::uint32_t flow) override;
    void resume(std::uint32_t step) override;
    [[nodiscard]] bool delay(std::uint32_t flow, double seconds) override;
    void cancelDelays() noexcept override;
    [[nodiscard]] std::int64_t getState(std::uint32_t index) override;
    void setState(std::uint32_t index, std::int64_t value) override;
    [[nodiscard]] BehaviorCall3DClient::Value getProperty(std::string_view pointer) override;
    void setProperty(std::string_view pointer, const BehaviorCall3DClient::Value& value) override;
    [[nodiscard]] double getTime() noexcept override;

  private:
    // The value in the form of the contract, whose numbers and text the run keeps until the next call.
    [[nodiscard]] BehaviorCall3DClient::Value toContract(const nodes3d::BehaviorValue3D& source);

    // The value that a plugin gives where the graph takes one of a type. Throws `core::ContractError` with `HAYLEN_RESULT_INVALID` for another one.
    [[nodiscard]] static nodes3d::BehaviorValue3D fromContract(const BehaviorCall3DClient::Value& given, nodes3d::BehaviorValue3D::Type wanted);

    [[nodiscard]] nodes3d::BehaviorTarget3D::Property requireProperty(std::string_view pointer) const;
    void requireActive() const;
    static void requirePlace(std::uint32_t place, std::uint32_t count, std::string_view sockets);

    nodes3d::BehaviorCall3D& call;
    std::uint32_t stateCount = 0;
    bool active = false;
    const nodes3d::BehaviorGraph3D::Node& node;
    nodes3d::BehaviorValue3D kept{};
    std::string text{};
};

} // namespace haylen::graphics3d
