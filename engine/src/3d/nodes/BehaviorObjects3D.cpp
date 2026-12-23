#include "3d/nodes/BehaviorObjects3D.hpp"

#include <algorithm>
#include <cstdint>
#include <format>
#include <optional>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "haylen/core/EnumNames.hpp"

namespace haylen::nodes3d {

class BehaviorObjects3D::GetVariableOperation final : public BehaviorOperation3D {
  public:
    explicit GetVariableOperation(std::size_t index) noexcept : variable(index) {}

    void evaluate(BehaviorCall3D& call) const override {
        call.setOutput(0, call.getPlayer().getVariable(variable));
    }

  private:
    std::size_t variable = 0;
};

class BehaviorObjects3D::SetVariableOperation final : public BehaviorOperation3D {
  public:
    explicit SetVariableOperation(std::vector<std::size_t> indices) noexcept : variables(std::move(indices)) {}

    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        call.readInputs();
        for (std::size_t input = 0; input < variables.size(); ++input) {
            call.getPlayer().setVariable(variables[input], call.getInput(input));
        }

        call.follow(0);
    }

  private:
    std::vector<std::size_t> variables;
};

class BehaviorObjects3D::MoveVariableOperation final : public BehaviorOperation3D {
  public:
    MoveVariableOperation(std::size_t index, bool useSlerp) noexcept : variable(index), slerp(useSlerp) {}

    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        const BehaviorPlayer3D::Motion motion = readMotion(call, 0, slerp);
        call.follow(call.getPlayer().interpolateVariable(variable, call.getInput(0), motion, call.getFlow(2)) ? 0 : 1);
    }

  private:
    std::size_t variable = 0;
    bool slerp = false;
};

class BehaviorObjects3D::GetPropertyOperation final : public BehaviorOperation3D {
  public:
    GetPropertyOperation(BehaviorPointer3D path, BehaviorValue3D::Type kind) noexcept : pointer(std::move(path)), type(kind) {}

    void evaluate(BehaviorCall3D& call) const override {
        const std::optional<BehaviorTarget3D::Property> property = call.findProperty(pointer, 0, 0);
        const bool isValid = property && property->type == type;
        call.setOutput(0, isValid ? call.getPlayer().getProperty(*property) : BehaviorValue3D::getDefault(type));
        call.setOutput(1, BehaviorValue3D::fromBool(isValid));
    }

  private:
    BehaviorPointer3D pointer;
    BehaviorValue3D::Type type = BehaviorValue3D::Type::Float;
};

class BehaviorObjects3D::SetPropertyOperation final : public BehaviorOperation3D {
  public:
    SetPropertyOperation(BehaviorPointer3D path, BehaviorValue3D::Type kind) noexcept : pointer(std::move(path)), type(kind) {}

    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        const std::optional<BehaviorTarget3D::Property> property = call.findProperty(pointer, 0, 0);
        if (!property || property->type != type || !property->writable) {
            call.follow(1);
            return;
        }

        call.getPlayer().setProperty(*property, call.getInput(pointer.getParameters().size()));
        call.follow(0);
    }

  private:
    BehaviorPointer3D pointer;
    BehaviorValue3D::Type type = BehaviorValue3D::Type::Float;
};

class BehaviorObjects3D::MovePropertyOperation final : public BehaviorOperation3D {
  public:
    MovePropertyOperation(BehaviorPointer3D path, BehaviorValue3D::Type kind) noexcept : pointer(std::move(path)), type(kind) {}

    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        const std::optional<BehaviorTarget3D::Property> property = call.findProperty(pointer, 0, 0);
        if (!property || property->type != type || !property->writable) {
            call.follow(1);
            return;
        }

        const std::size_t value = pointer.getParameters().size();
        const BehaviorPlayer3D::Motion motion = readMotion(call, value, property->rotation);
        call.follow(call.getPlayer().interpolateProperty(*property, call.getInput(value), motion, call.getFlow(2)) ? 0 : 1);
    }

  private:
    BehaviorPointer3D pointer;
    BehaviorValue3D::Type type = BehaviorValue3D::Type::Float;
};

class BehaviorObjects3D::StartOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        const BehaviorReference3D animation = call.getInput(0).reference;
        const double start = call.getInput(1).getFloat();
        const double end = call.getInput(2).getFloat();
        const double speed = call.getInput(3).getFloat();
        call.follow(call.getPlayer().startAnimation(animation, start, end, speed, call.getFlow(2)) ? 0 : 1);
    }
};

class BehaviorObjects3D::StopOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        call.follow(call.getPlayer().stopAnimation(call.getInput(0).reference) ? 0 : 1);
    }
};

class BehaviorObjects3D::StopAtOperation final : public BehaviorOperation3D {
  public:
    void activate(BehaviorCall3D& call, std::size_t, std::uint32_t) const override {
        const BehaviorReference3D animation = call.getInput(0).reference;
        call.follow(call.getPlayer().stopAnimationAt(animation, call.getInput(1).getFloat(), call.getFlow(2)) ? 0 : 1);
    }
};

void BehaviorObjects3D::addTo(BehaviorOperations3D& operations) {
    operations.addBuiltIn({}, "variable/get", makeGetVariable);
    operations.addBuiltIn({}, "variable/set", makeSetVariable);
    operations.addBuiltIn({}, "variable/interpolate", makeMoveVariable);
    operations.addBuiltIn({}, "pointer/get", makeGetProperty);
    operations.addBuiltIn({}, "pointer/set", makeSetProperty);
    operations.addBuiltIn({}, "pointer/interpolate", makeMoveProperty);
    operations.addBuiltIn({}, "animation/start", makeStart);
    operations.addBuiltIn({}, "animation/stop", makeStop);
    operations.addBuiltIn({}, "animation/stopAt", makeStopAt);
}

std::unique_ptr<BehaviorOperation3D> BehaviorObjects3D::makeGetVariable(BehaviorSetup3D& setup) {
    const std::vector<BehaviorGraphData3D::Variable>& variables = setup.getGraph().variables;
    const std::size_t variable = setup.readIndex("variable", variables.size());
    setup.addOutput("value", variables[variable].value.value.type);
    return std::make_unique<GetVariableOperation>(variable);
}

std::unique_ptr<BehaviorOperation3D> BehaviorObjects3D::makeSetVariable(BehaviorSetup3D& setup) {
    const std::vector<BehaviorGraphData3D::Variable>& variables = setup.getGraph().variables;
    const std::vector<std::int32_t> indices = setup.readInts("variables").value_or(std::vector<std::int32_t>());
    if (indices.empty()) {
        setup.fail("needs the list \"variables\" of the variables that it sets in its configuration");
    }

    setup.addEntry("in");
    std::vector<std::size_t> targets;
    for (const std::int32_t index : indices) {
        if (index < 0 || static_cast<std::size_t>(index) >= variables.size()) {
            setup.fail(std::format("sets the variable {} of a graph that holds {}", index, variables.size()));
        }

        const auto variable = static_cast<std::size_t>(index);
        if (std::ranges::find(targets, variable) == targets.end()) {
            setup.addInput(std::to_string(variable), variables[variable].value.value.type);
            targets.push_back(variable);
        }
    }

    setup.addFlow("out");
    return std::make_unique<SetVariableOperation>(std::move(targets));
}

std::unique_ptr<BehaviorOperation3D> BehaviorObjects3D::makeMoveVariable(BehaviorSetup3D& setup) {
    const std::vector<BehaviorGraphData3D::Variable>& variables = setup.getGraph().variables;
    const std::size_t variable = setup.readIndex("variable", variables.size());
    const BehaviorValue3D::Type type = variables[variable].value.value.type;
    const std::optional<bool> slerp = setup.readBool("useSlerp");
    if (!slerp) {
        setup.fail("needs \"useSlerp\" in its configuration, which is true or false");
    }

    if (*slerp && type != BehaviorValue3D::Type::Float4) {
        setup.fail("turns only values of the type \"float4\" with \"useSlerp\"");
    }

    addMotion(setup, type);
    return std::make_unique<MoveVariableOperation>(variable, *slerp);
}

std::unique_ptr<BehaviorOperation3D> BehaviorObjects3D::makeGetProperty(BehaviorSetup3D& setup) {
    BehaviorPointer3D pointer = readPointer(setup);
    const BehaviorValue3D::Type type = readType(setup);
    setup.addParameters(pointer, {});
    setup.addOutput("value", type);
    setup.addOutput("isValid", BehaviorValue3D::Type::Bool);
    setup.setStateSize(1);
    return std::make_unique<GetPropertyOperation>(std::move(pointer), type);
}

std::unique_ptr<BehaviorOperation3D> BehaviorObjects3D::makeSetProperty(BehaviorSetup3D& setup) {
    BehaviorPointer3D pointer = readPointer(setup);
    const BehaviorValue3D::Type type = readType(setup);
    setup.addEntry("in");
    setup.addParameters(pointer, {"value"});
    setup.addInput("value", type);
    setup.addFlow("out");
    setup.addFlow("err");
    setup.setStateSize(1);
    return std::make_unique<SetPropertyOperation>(std::move(pointer), type);
}

std::unique_ptr<BehaviorOperation3D> BehaviorObjects3D::makeMoveProperty(BehaviorSetup3D& setup) {
    BehaviorPointer3D pointer = readPointer(setup);
    const BehaviorValue3D::Type type = readType(setup);
    setup.addParameters(pointer, {"value", "duration", "p1", "p2"});
    addMotion(setup, type);
    setup.setStateSize(1);
    return std::make_unique<MovePropertyOperation>(std::move(pointer), type);
}

std::unique_ptr<BehaviorOperation3D> BehaviorObjects3D::makeStart(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addInput("animation", BehaviorValue3D::Type::Ref);
    setup.addInput("startTime", BehaviorValue3D::Type::Float);
    setup.addInput("endTime", BehaviorValue3D::Type::Float);
    setup.addInput("speed", BehaviorValue3D::Type::Float);
    setup.addFlow("out");
    setup.addFlow("err");
    setup.addFlow("done");
    return std::make_unique<StartOperation>();
}

std::unique_ptr<BehaviorOperation3D> BehaviorObjects3D::makeStop(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addInput("animation", BehaviorValue3D::Type::Ref);
    setup.addFlow("out");
    setup.addFlow("err");
    return std::make_unique<StopOperation>();
}

std::unique_ptr<BehaviorOperation3D> BehaviorObjects3D::makeStopAt(BehaviorSetup3D& setup) {
    setup.addEntry("in");
    setup.addInput("animation", BehaviorValue3D::Type::Ref);
    setup.addInput("stopTime", BehaviorValue3D::Type::Float);
    setup.addFlow("out");
    setup.addFlow("err");
    setup.addFlow("done");
    return std::make_unique<StopAtOperation>();
}

BehaviorPointer3D BehaviorObjects3D::readPointer(const BehaviorSetup3D& setup) {
    const std::optional<std::string> text = setup.readText("pointer");
    if (!text) {
        setup.fail("needs the text \"pointer\" in its configuration");
    }

    try {
        return BehaviorPointer3D(*text);
    } catch (const std::invalid_argument& error) {
        setup.fail("has a pointer that nothing can follow", error.what());
    }
}

BehaviorValue3D::Type BehaviorObjects3D::readType(const BehaviorSetup3D& setup) {
    const std::vector<BehaviorValue3D::Type>& types = setup.getGraph().types;
    return types[setup.readIndex("type", types.size())];
}

void BehaviorObjects3D::addMotion(BehaviorSetup3D& setup, BehaviorValue3D::Type type) {
    if (!BehaviorValue3D::isFloat(type)) {
        setup.fail(std::format("moves values of the type \"{}\", between which no other values lie", core::EnumNames<BehaviorValue3D::Type>::name(type)));
    }

    setup.addEntry("in");
    setup.addInput("value", type);
    setup.addInput("duration", BehaviorValue3D::Type::Float);
    setup.addInput("p1", BehaviorValue3D::Type::Float2);
    setup.addInput("p2", BehaviorValue3D::Type::Float2);
    setup.addFlow("out");
    setup.addFlow("err");
    setup.addFlow("done");
}

BehaviorPlayer3D::Motion BehaviorObjects3D::readMotion(BehaviorCall3D& call, std::size_t value, bool slerp) {
    const double duration = call.getInput(value + 1).getFloat();
    const math::Vec2 first = call.getInput(value + 2).getVec2();
    const math::Vec2 second = call.getInput(value + 3).getVec2();
    return {.duration = duration, .first = first, .second = second, .slerp = slerp};
}

} // namespace haylen::nodes3d
