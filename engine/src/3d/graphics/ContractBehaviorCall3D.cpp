#include "3d/graphics/ContractBehaviorCall3D.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <format>
#include <limits>
#include <optional>
#include <span>

#include "haylen/3d/nodes/BehaviorPlayer3D.hpp"
#include "haylen/3d/nodes/BehaviorReference3D.hpp"
#include "haylen/core/ContractEnums.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/EnumNames.hpp"

namespace haylen::graphics3d {

using nodes3d::BehaviorReference3D;
using nodes3d::BehaviorTarget3D;
using nodes3d::BehaviorValue3D;

BehaviorCall3DClient::Value ContractBehaviorCall3D::getInput(std::uint32_t input) {
    requirePlace(input, node.inputCount, "inputs");
    return toContract(call.getInput(input));
}

void ContractBehaviorCall3D::setOutput(std::uint32_t output, const BehaviorCall3DClient::Value& value) {
    requirePlace(output, node.outputCount, "outputs");
    call.setOutput(output, fromContract(value, call.getOutput(output).type));
}

void ContractBehaviorCall3D::follow(std::uint32_t flow) {
    requireActive();
    requirePlace(flow, node.flowCount, "output flows");
    call.follow(flow);
}

void ContractBehaviorCall3D::resume(std::uint32_t step) {
    requireActive();
    if (step == 0) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A behavior operation resumes with a step of 1 or more, since the step 0 is the run that a flow began.");
    }

    call.resume(step);
}

bool ContractBehaviorCall3D::delay(std::uint32_t flow, double seconds) {
    requireActive();
    requirePlace(flow, node.flowCount, "output flows");
    return !call.getPlayer().addDelay(call.getNode(), seconds, call.getFlow(flow)).isNull();
}

void ContractBehaviorCall3D::cancelDelays() noexcept {
    call.getPlayer().cancelDelays(call.getNode());
}

std::int64_t ContractBehaviorCall3D::getState(std::uint32_t index) {
    requirePlace(index, stateCount, "numbers that the graph keeps");
    return call.getState(index);
}

void ContractBehaviorCall3D::setState(std::uint32_t index, std::int64_t value) {
    requirePlace(index, stateCount, "numbers that the graph keeps");
    call.getState(index) = value;
}

BehaviorCall3DClient::Value ContractBehaviorCall3D::getProperty(std::string_view pointer) {
    kept = call.getPlayer().getProperty(requireProperty(pointer));
    return toContract(kept);
}

void ContractBehaviorCall3D::setProperty(std::string_view pointer, const BehaviorCall3DClient::Value& value) {
    requireActive();
    const BehaviorTarget3D::Property property = requireProperty(pointer);
    if (!property.writable) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("The property \"{}\" of the model only tells what the model does, so nothing sets it.", pointer));
    }

    call.getPlayer().setProperty(property, fromContract(value, property.type));
}

double ContractBehaviorCall3D::getTime() noexcept {
    return call.getPlayer().getTime();
}

BehaviorCall3DClient::Value ContractBehaviorCall3D::toContract(const BehaviorValue3D& source) {
    BehaviorCall3DClient::Value value;
    value.type = core::ContractEnums::convert<BehaviorCall3DClient::ValueType>(source.type, "type of a value of a behavior graph");
    value.numbers = std::span<const double>(source.numbers).first(BehaviorValue3D::getCount(source.type));
    if (source.type == BehaviorValue3D::Type::Ref && !source.reference.isNull()) {
        text = source.reference.toText();
        value.reference = text;
    }

    return value;
}

BehaviorValue3D ContractBehaviorCall3D::fromContract(const BehaviorCall3DClient::Value& given, BehaviorValue3D::Type wanted) {
    const auto type = core::ContractEnums::convert<BehaviorValue3D::Type>(given.type, "type of a value of a behavior graph");
    const std::size_t count = BehaviorValue3D::getCount(type);
    if (type != wanted || given.numbers.size() != count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A behavior operation gives a value of the type \"{}\" with {} numbers where the graph takes one of the type \"{}\" with {}.", core::EnumNames<BehaviorValue3D::Type>::name(type), given.numbers.size(), core::EnumNames<BehaviorValue3D::Type>::name(wanted), BehaviorValue3D::getCount(wanted)));
    }

    BehaviorValue3D value{.type = type};
    std::ranges::copy(given.numbers, value.numbers.begin());
    if (type == BehaviorValue3D::Type::Bool) {
        return BehaviorValue3D::fromBool(value.getBool());
    }

    if (type == BehaviorValue3D::Type::Int) {
        const double number = value.numbers[0];
        const bool whole = std::trunc(number) == number && number >= std::numeric_limits<std::int32_t>::min() && number <= std::numeric_limits<std::int32_t>::max();
        if (!whole) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A behavior operation gives {} where the graph takes a whole number of 32 bits.", number));
        }
    }

    if (type == BehaviorValue3D::Type::Ref) {
        const std::optional<BehaviorReference3D> reference = BehaviorReference3D::fromText(given.reference);
        if (!reference) {
            throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A behavior operation refers to \"{}\", which is no pointer to an object of a model, such as \"/nodes/3\".", given.reference));
        }

        value.reference = *reference;
    }

    return value;
}

BehaviorTarget3D::Property ContractBehaviorCall3D::requireProperty(std::string_view pointer) const {
    const std::optional<BehaviorTarget3D::Property> property = call.getPlayer().findProperty(pointer);
    if (!property) {
        throw core::ContractError(HAYLEN_RESULT_NOT_FOUND, std::format("The model has no property \"{}\".", pointer));
    }

    return *property;
}

void ContractBehaviorCall3D::requireActive() const {
    if (!active) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, "A behavior operation without entries and without a trigger only writes its outputs from its inputs. Declare an entry for a node that activates flows or changes the model.");
    }
}

void ContractBehaviorCall3D::requirePlace(std::uint32_t place, std::uint32_t count, std::string_view sockets) {
    if (place >= count) {
        throw core::ContractError(HAYLEN_RESULT_INVALID, std::format("A behavior operation asks for the place {} of the {} {} of its node, whose first place is 0.", place, count, sockets));
    }
}

} // namespace haylen::graphics3d
