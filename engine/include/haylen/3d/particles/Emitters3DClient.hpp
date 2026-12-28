// The command "haylen engine contract" generates this file from `engine/contract/particles3d.json`, and the digest of the rest of the file is `2c503f4e829cc5b008e362442674ef04973a29b706c7be619291944c6c1bc456`.
#pragma once

#include <cstdint>
#include <string_view>

#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenParticles3D.h"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/ContractValues.hpp"

namespace haylen::particles3d {

// The client of the service `haylen.particles3d.Emitters3D`, which calls the table of its provider. The particles of the 3D nodes, the `particles3d` components that plugins add, change and remove through `haylen.nodes.Trees`. This service plays an effect in a component and steers the emitters that play there, such as a burst of sparks at each hit. An effect is the value of an asset of the type `particles3d`: `haylen.assets.Assets.load` loads it from a `.particles3d` file, and `Assets.decode` makes it from the text of one that the plugin wrote itself. A node without the component fails with `notFound`, and so does a component that plays nothing yet and an emitter that its effect lacks.
class Emitters3DClient final {
  public:
    // What the emitters of a component do.
    struct Facts {
        static constexpr std::uint64_t kType = HAYLEN_PARTICLES3D_EMITTERS3D_FACTS_TYPE;
        static constexpr std::string_view kTypeName = "haylen.particles3d.Emitters3D.Facts";

        std::uint32_t emitters{};
        std::uint32_t count{};
        bool emitting{};
        bool alive{};
        const HaylenStruct* next = nullptr;

        [[nodiscard]] static HaylenParticles3DEmitters3DFacts toC(const Facts& value) noexcept {
            HaylenParticles3DEmitters3DFacts result{};
            result.header.type = kType;
            result.header.next = value.next;
            result.emitters = value.emitters;
            result.count = value.count;
            result.emitting = value.emitting;
            result.alive = value.alive;
            return result;
        }
        [[nodiscard]] static Facts fromC(const HaylenParticles3DEmitters3DFacts& value) noexcept {
            Facts result;
            result.emitters = value.emitters;
            result.count = value.count;
            result.emitting = value.emitting;
            result.alive = value.alive;
            result.next = value.header.next;
            return result;
        }
    };

    static constexpr std::string_view kName = "haylen.particles3d.Emitters3D";

    Emitters3DClient() = default;
    explicit Emitters3DClient(HaylenObject object) noexcept : table(static_cast<const HaylenParticles3DEmitters3DTable*>(object.table)), self(object.self) {}

    [[nodiscard]] bool isPresent() const noexcept {
        return table != nullptr;
    }
    [[nodiscard]] HaylenObject getObject() const noexcept {
        return {table, self};
    }

    void setEffect(std::uint64_t tree, std::uint64_t node, HaylenInstance effect) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->setEffect(self, tree, node, effect, failure.getError());
        failure.check(code, kName, "setEffect");
    }

    void burst(std::uint64_t tree, std::uint64_t node, std::string_view emitter, std::uint32_t count) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->burst(self, tree, node, haylen::core::ContractValues::toC(emitter), count, failure.getError());
        failure.check(code, kName, "burst");
    }

    void start(std::uint64_t tree, std::uint64_t node, std::string_view emitter) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->start(self, tree, node, haylen::core::ContractValues::toC(emitter), failure.getError());
        failure.check(code, kName, "start");
    }

    void stop(std::uint64_t tree, std::uint64_t node, std::string_view emitter) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->stop(self, tree, node, haylen::core::ContractValues::toC(emitter), failure.getError());
        failure.check(code, kName, "stop");
    }

    void restart(std::uint64_t tree, std::uint64_t node, std::string_view emitter) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->restart(self, tree, node, haylen::core::ContractValues::toC(emitter), failure.getError());
        failure.check(code, kName, "restart");
    }

    void clear(std::uint64_t tree, std::uint64_t node, std::string_view emitter) const {
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->clear(self, tree, node, haylen::core::ContractValues::toC(emitter), failure.getError());
        failure.check(code, kName, "clear");
    }

    [[nodiscard]] Emitters3DClient::Facts getFacts(std::uint64_t tree, std::uint64_t node, std::string_view emitter) const {
        HaylenParticles3DEmitters3DFacts result{};
        haylen::core::ContractGuard::Collector failure;
        const HaylenResult code = table->getFacts(self, tree, node, haylen::core::ContractValues::toC(emitter), &result, failure.getError());
        failure.check(code, kName, "getFacts");
        return Emitters3DClient::Facts::fromC(result);
    }

  private:
    const HaylenParticles3DEmitters3DTable* table = nullptr;
    void* self = nullptr;
};

} // namespace haylen::particles3d
