#include "haylen/3d/nodes/BehaviorPointer3D.hpp"

#include <algorithm>
#include <cstddef>
#include <format>
#include <iterator>
#include <stdexcept>
#include <utility>

namespace haylen::nodes3d {

BehaviorPointer3D::BehaviorPointer3D(std::string_view text) {
    if (text.empty()) {
        return;
    }

    if (text.front() != '/') {
        fail(text, "starts without a slash");
    }

    for (std::size_t index = text.find('~'); index != std::string_view::npos; index = text.find('~', index + 1)) {
        if (index + 1 == text.size() || (text[index + 1] != '0' && text[index + 1] != '1')) {
            fail(text, "holds a tilde without the 0 or 1 that must follow it");
        }
    }

    std::size_t start = 1;
    while (start <= text.size()) {
        const std::size_t end = std::min(text.find('/', start), text.size());
        literals.back() += '/';
        readSegment(text.substr(start, end - start), text);
        start = end + 1;
    }
}

bool BehaviorPointer3D::write(std::span<const BehaviorValue3D> values, std::string& result) const {
    result = literals.front();
    for (std::size_t index = 0; index < parameters.size(); ++index) {
        const BehaviorValue3D& value = values[index];
        if (value.type == BehaviorValue3D::Type::Ref) {
            if (!value.reference.appendTo(result)) {
                return false;
            }
        } else if (value.getInt() >= 0) {
            std::format_to(std::back_inserter(result), "{}", value.getInt());
        } else {
            return false;
        }

        result += literals[index + 1];
    }

    return true;
}

void BehaviorPointer3D::readSegment(std::string_view segment, std::string_view text) {
    const bool opens = !segment.empty() && (segment.front() == '[' || segment.front() == '{');
    const bool isParameter = opens && !(segment.size() > 1 && segment[1] == segment.front());
    if (!isParameter) {
        literals.back() += readLiteral(segment, text);
        return;
    }

    Parameter parameter{.id = readParameter(segment, text), .type = segment.front() == '[' ? BehaviorValue3D::Type::Int : BehaviorValue3D::Type::Ref};
    if (std::ranges::find(parameters, parameter.id, &Parameter::id) != parameters.end()) {
        fail(text, std::format("names the parameter \"{}\" twice", parameter.id));
    }

    parameters.push_back(std::move(parameter));
    literals.emplace_back();
}

// A bracket of the name of a property stands doubled in the template.
std::string BehaviorPointer3D::readLiteral(std::string_view segment, std::string_view text) {
    std::string literal;
    for (std::size_t index = 0; index < segment.size();) {
        const char character = segment[index];
        if (std::string_view("[]{}").find(character) == std::string_view::npos) {
            literal += character;
            ++index;
            continue;
        }

        const std::size_t end = std::min(segment.find_first_not_of(character, index), segment.size());
        const std::size_t count = end - index;
        if (count % 2 != 0) {
            fail(text, std::format("holds a single \"{}\", which a name of a property writes twice", character));
        }

        literal.append(count / 2, character);
        index = end;
    }

    return literal;
}

std::string BehaviorPointer3D::readParameter(std::string_view segment, std::string_view text) {
    const char closing = segment.front() == '[' ? ']' : '}';
    if (segment.size() < 3 || segment.back() != closing) {
        fail(text, std::format("holds the parameter \"{}\" without a name or its closing bracket", segment));
    }

    const std::string_view name = segment.substr(1, segment.size() - 2);
    if (name.find_first_of("[]{}") != std::string_view::npos) {
        fail(text, std::format("holds a bracket inside the parameter \"{}\"", segment));
    }

    std::string id;
    for (std::size_t index = 0; index < name.size(); ++index) {
        if (name[index] == '~') {
            ++index;
            id += name[index] == '0' ? '~' : '/';
        } else {
            id += name[index];
        }
    }

    return id;
}

void BehaviorPointer3D::fail(std::string_view text, std::string_view problem) {
    throw std::invalid_argument(std::format("The pointer \"{}\" {}.", text, problem));
}

} // namespace haylen::nodes3d
