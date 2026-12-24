#include "3d/gltf/Diagnostics.hpp"

#include <format>
#include <string>

namespace haylen::gltf {

void Diagnostics::invalid(ReadError::Problem problem, std::string_view reason, std::string_view advice) const {
    throw ReadError(problem, "The glTF file \"" + file + "\" is not valid, since " + std::string(reason) + ". " + std::string(advice));
}

void Diagnostics::refuse(ReadError::Problem problem, std::string_view predicate, std::string_view advice) const {
    throw ReadError(problem, "The glTF file \"" + file + "\" " + std::string(predicate) + ". " + std::string(advice));
}

void Diagnostics::exceed(std::string_view limit, std::uint64_t most, std::string_view predicate, std::string_view advice) const {
    refuse(ReadError::Problem::LimitExceeded, std::format("{}, past the limit \"{}\" of {}", predicate, limit, most), std::format("{}, or raise \"{}\" in the limits of the read.", advice, limit));
}

std::string Diagnostics::item(std::string_view kind, std::size_t index) {
    return std::string(kind) + " " + std::to_string(index);
}

std::string Diagnostics::item(std::string_view kind, std::size_t index, std::string_view owner) {
    return item(kind, index) + " of " + std::string(owner);
}

std::string Diagnostics::key(std::string_view name, std::string_view owner) {
    return "the key \"" + std::string(name) + "\" of " + std::string(owner);
}

} // namespace haylen::gltf
