#include "particles/ModuleOptions.hpp"

#include <array>
#include <cstdint>
#include <format>
#include <stdexcept>
#include <utility>

#include "haylen/core/SimilarName.hpp"

namespace haylen::particles {

std::vector<ModuleOption> ModuleOptions::readOptions(const core::JsonReader& options) {
    options.requireObject();
    std::vector<ModuleOption> read;
    for (const auto& [name, value] : options.getValue().items()) {
        const core::JsonReader option = options.at(name);
        if (!option.isList()) {
            read.emplace_back(name, option.readFloat());
            continue;
        }

        if (option.size() == 0 || option.size() > ModuleOption::kMostNumbers) {
            option.fail("a number or a list of 1 to 4 numbers");
        }

        std::array<float, ModuleOption::kMostNumbers> numbers{};
        for (std::size_t index = 0; index < option.size(); ++index) {
            numbers[index] = option.item(index).readFloat();
        }

        read.emplace_back(name, math::Vec4{numbers[0], numbers[1], numbers[2], numbers[3]}, static_cast<std::uint32_t>(option.size()));
    }

    return read;
}

std::vector<HaylenVec4> ModuleOptions::resolve(std::string_view module, std::span<const ModuleOption> declared, std::span<const ModuleOption> given) {
    checkDeclared(module, declared);
    std::vector<HaylenVec4> numbers;
    numbers.reserve(declared.size());
    for (const ModuleOption& option : declared) {
        numbers.push_back({option.value.x, option.value.y, option.value.z, option.value.w});
    }

    for (const ModuleOption& option : given) {
        const auto known = std::ranges::find(declared, option.name, &ModuleOption::name);
        if (known == declared.end()) {
            throw std::invalid_argument(std::format("The particle module \"{}\" has no option \"{}\".{}", module, option.name, core::SimilarName::ask(option.name, declared, &ModuleOption::name)));
        }

        if (option.size != known->size) {
            throw std::invalid_argument(std::format("The option \"{}\" of the particle module \"{}\" takes {} numbers, not {}.", option.name, module, known->size, option.size));
        }

        if (!option.value.isFinite()) {
            throw std::invalid_argument(std::format("The option \"{}\" of the particle module \"{}\" must be finite.", option.name, module));
        }

        numbers[static_cast<std::size_t>(known - declared.begin())] = {option.value.x, option.value.y, option.value.z, option.value.w};
    }

    return numbers;
}

void ModuleOptions::checkDeclared(std::string_view module, std::span<const ModuleOption> declared) {
    if (declared.size() > kMost) {
        throw std::invalid_argument(std::format("The particle module \"{}\" declares {} options, and a module takes at most {}.", module, declared.size(), kMost));
    }

    for (const ModuleOption& option : declared) {
        if (option.name.empty() || option.size == 0 || option.size > ModuleOption::kMostNumbers || !option.value.isFinite()) {
            throw std::invalid_argument(std::format("The particle module \"{}\" declares the option \"{}\" without a name, without a finite default or with {} numbers. An option has a name and 1 to 4 finite numbers.", module, option.name, option.size));
        }
    }
}

} // namespace haylen::particles
