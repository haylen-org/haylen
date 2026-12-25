#pragma once

#include "2d/navigation/ContractTypes2D.hpp"
#include "haylen/2d/navigation/Agent2D.hpp"
#include "haylen/2d/navigation/Agents2DClient.hpp"
#include "haylen/2d/navigation/Agents2DProvider.hpp"
#include "haylen/2d/navigation/AreaCosts2D.hpp"
#include "haylen/2d/navigation/Crowd2DClient.hpp"
#include "haylen/2d/navigation/NavQueryFilter2D.hpp"
#include "haylen/2d/navigation/Navigation2DPlugin.hpp"
#include "haylen/math/Vec2.hpp"
#include "navigation/AgentsService.hpp"

namespace haylen::navigation2d {

// The types of the agents of the 2D nodes.
struct AgentTypes2D {
    using Plugin = Navigation2DPlugin;
    using Provider = Agents2DProvider;
    using Facts = Agents2DClient::Facts;
    using AgentState = Crowd2DClient::AgentState;
    using Agent = Agent2D;
    using Point = math::Vec2;
    using Filter = NavQueryFilter2D;
    using AreaCosts = AreaCosts2D;
    using ContractTypes = ContractTypes2D;
};

// The provider of `haylen.navigation2d.Agents2D`, through which plugins send the agents of the 2D nodes on their way and read what they do.
class Agents2DService final : public navigation::AgentsService<AgentTypes2D> {
  public:
    using AgentsService::AgentsService;
};

} // namespace haylen::navigation2d
