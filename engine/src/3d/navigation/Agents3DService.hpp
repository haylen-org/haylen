#pragma once

#include "3d/navigation/ContractTypes3D.hpp"
#include "haylen/3d/navigation/Agent3D.hpp"
#include "haylen/3d/navigation/Agents3DClient.hpp"
#include "haylen/3d/navigation/Agents3DProvider.hpp"
#include "haylen/3d/navigation/AreaCosts3D.hpp"
#include "haylen/3d/navigation/Crowd3DClient.hpp"
#include "haylen/3d/navigation/NavQueryFilter3D.hpp"
#include "haylen/3d/navigation/Navigation3DPlugin.hpp"
#include "haylen/math/Vec3.hpp"
#include "navigation/AgentsService.hpp"

namespace haylen::navigation3d {

// The types of the agents of the 3D nodes.
struct AgentTypes3D {
    using Plugin = Navigation3DPlugin;
    using Provider = Agents3DProvider;
    using Facts = Agents3DClient::Facts;
    using AgentState = Crowd3DClient::AgentState;
    using Agent = Agent3D;
    using Point = math::Vec3;
    using Filter = NavQueryFilter3D;
    using AreaCosts = AreaCosts3D;
    using ContractTypes = ContractTypes3D;
};

// The provider of `haylen.navigation3d.Agents3D`, through which plugins send the agents of the 3D nodes on their way and read what they do.
class Agents3DService final : public navigation::AgentsService<AgentTypes3D> {
  public:
    using AgentsService::AgentsService;
};

} // namespace haylen::navigation3d
