#pragma once

#include <algorithm>
#include <cstddef>
#include <format>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractStruct.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Vec4.hpp"
#include "haylen/particles/ModuleOption.hpp"
#include "haylen/platform/BoundaryGuard.hpp"

namespace haylen::particles {

// What the emitters of both dimensions do alike with the options of the modules of plugins: they read them from an effect file, check them against the ones that the module declares and hand the module all of them in its order, with its default for each one that the emitter leaves out.
class ModuleOptions final {
  public:
    // The most options of a module, which the uniform block of its compute program holds.
    static constexpr std::size_t kMost = 16;

    ModuleOptions() = delete;

    // Reads a module of an effect file, its name alone or an object with its `name` and its `options`.
    template <typename Module> [[nodiscard]] static Module read(const core::JsonReader& item) {
        if (!item.isObject()) {
            return Module{.name = item.readText()};
        }

        item.requireObject({"name", "options"});
        Module module{.name = item.at("name").readText()};
        if (const std::optional<core::JsonReader> options = item.find("options")) {
            module.options = readOptions(*options);
        }

        return module;
    }

    // The options of a module in the order that it declares them. Throws `std::invalid_argument` with a sentence that names the module and the option for a name that it lacks and for a value of another size or that is not finite.
    template <typename Module> [[nodiscard]] static std::vector<HaylenVec4> resolve(const Module& module) {
        std::vector<ModuleOption> declared;
        module.client.listOptions(HaylenSink{.write = &add<typename decltype(module.client)::Option>, .user = &declared});
        return resolve(module.name, declared, module.options);
    }

    // The options as the uniform block of the compute program of the module holds them, or nothing for a program without the block. Throws `std::invalid_argument` for a module that declares options that its program does not read.
    template <typename Module> [[nodiscard]] static std::vector<HaylenVec4> resolveForKernel(const Module& module, bool readsOptions) {
        std::vector<HaylenVec4> numbers = resolve(module);
        if (!readsOptions && !numbers.empty()) {
            throw std::invalid_argument(std::format("The particle module \"{}\" declares options that its compute program does not read. Include the block of the options in the program.", module.name));
        }

        numbers.resize(readsOptions ? kMost : 0);
        return numbers;
    }

  private:
    template <typename Option> static void add(void* user, const void* item) {
        // clang-format off
        platform::BoundaryGuard::run(__func__, [user, item] {
            const Option option = core::ContractStruct::read<Option>(item);
            static_cast<std::vector<ModuleOption>*>(user)->emplace_back(std::string(option.name), option.value, option.size);
        });
        // clang-format on
    }

    [[nodiscard]] static std::vector<ModuleOption> readOptions(const core::JsonReader& options);
    [[nodiscard]] static std::vector<HaylenVec4> resolve(std::string_view module, std::span<const ModuleOption> declared, std::span<const ModuleOption> given);
    static void checkDeclared(std::string_view module, std::span<const ModuleOption> declared);
};

} // namespace haylen::particles
