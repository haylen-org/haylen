#pragma once

#include <array>

#include "core/kernel/StageRunner.hpp"
#include "haylen/core/EnumTable.hpp"
#include "haylen/core/Stages.hpp"

namespace haylen::core {

// The stages of the frame by the names that the plugin contract gives them, such as `haylen.stage.platform`, in the order they run.
class StageNames final : public EnumTable<StageRunner::Stage, StageNames> {
  public:
    static constexpr std::array<Entry, StageRunner::kStageCount> kNames{{{Stages::kPlatform, Value::Platform}, {Stages::kInput, Value::Input}, {Stages::kPreUpdate, Value::PreUpdate}, {Stages::kFixedUpdate, Value::FixedUpdate}, {Stages::kUpdate, Value::Update}, {Stages::kLateUpdate, Value::LateUpdate}, {Stages::kPrepareRender, Value::PrepareRender}, {Stages::kRender, Value::Render}, {Stages::kUi, Value::Ui}, {Stages::kOverlay, Value::Overlay}, {Stages::kEndFrame, Value::EndFrame}}};
};

} // namespace haylen::core
