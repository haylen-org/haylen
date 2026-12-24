#include <gtest/gtest.h>

#include <cstddef>
#include <cstdint>
#include <functional>
#include <memory>
#include <optional>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

#include "core/kernel/LifetimesService.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractRegistry.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/EventsClient.hpp"
#include "haylen/core/Kernel.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/core/Names.hpp"
#include "haylen/core/Plugin.hpp"
#include "haylen/core/PluginDefinition.hpp"
#include "haylen/core/PluginSet.hpp"
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/TypeRegistry.hpp"
#include "haylen/core/TypesClient.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/test/PainterClient.hpp"
#include "haylen/test/PainterProvider.hpp"
#include "haylen/test/PaintersClient.hpp"
#include "haylen/test/PaintersProvider.hpp"
#include "support/EngineFixture.hpp"
#include "support/Owners.hpp"
#include "support/TestApplication.hpp"

namespace haylen::core {

// The registry of a described service, `haylen.test.Painters` of the description of the tests, keeps the painters that plugins implement under their owners and ends them with their owners, and the event that the description generates registers its type and reaches the listeners of C++ and of the contract with every field.
class ContractRegistryTest : public ::testing::Test {
  protected:
    using Painted = test::PaintersClient::Painted;

    // A fixture whose app adds the plugin of the registry.
    class Fixture final : public test::EngineFixture {
      public:
        Fixture() : EngineFixture({}, nullptr, {}, [] { return std::make_unique<test::TestApplication>(nullptr, [](PluginSet& set) { set.add(std::make_unique<Painters>()); }); }) {}
    };

    // A painter that paints every stroke that it is asked for.
    class Brush final : public test::PainterProvider {
      public:
        [[nodiscard]] std::uint32_t paint(std::uint32_t strokes) override {
            painted += strokes;
            return strokes;
        }

        std::uint32_t painted = 0;
    };

    // The provider of `haylen.test.Painters`, which keeps the painters in a `ContractRegistry` and publishes `Painted` after every round.
    class Painters final : public Plugin, public test::PaintersProvider {
      public:
        void define(PluginDefinition& definition) override {
            definition.setId("test.painters");
            definition.setName("Painters");
            definition.provide(test::PaintersClient::kName, getObject());
            definition.require(LifetimesClient::kName, lifetimesObject);
            definition.require(TypesClient::kName, typesObject);
            definition.require(EventsClient::kName, eventsObject);
        }

        void start(Engine&) override {
            registry.emplace(test::PaintersClient::kName, LifetimesClient(lifetimesObject));
            paintedType = Painted::addType(TypesClient(typesObject));
        }

        void stop(Engine&) override {
            registry.reset();
        }

        [[nodiscard]] test::PaintersClient::Record getRecord() override {
            return record;
        }

        HaylenHandle add(test::PainterClient painter, HaylenOwner owner) override {
            return registry->add(painter, owner);
        }

        void remove(HaylenHandle painter) override {
            registry->remove(painter);
        }

        [[nodiscard]] std::uint32_t paintAll(std::uint32_t strokes, std::string_view label) override {
            std::int64_t total = 0;
            std::uint32_t count = 0;
            // clang-format off
            registry->forEach([&, this](HaylenHandle, const test::PainterClient& painter) {
                const std::uint32_t painted = painter.paint(strokes);
                if (painted > record.strokes) {
                    record = {.painter = painter, .strokes = painted, .next = nullptr};
                }

                total += painted;
                ++count;
            });
            // clang-format on

            const double ratio = count == 0 ? 0.0 : static_cast<double>(total) / count;
            const bool complete = total == static_cast<std::int64_t>(strokes) * count;
            const Painted round{.strokes = total, .painters = count, .label = label, .ratio = ratio, .complete = complete, .position = {2.0F, 3.0F}, .tint = {0.25F, 0.5F, 0.75F, 1.0F}, .next = nullptr};
            static_cast<void>(Painted::emit(EventsClient(eventsObject), paintedType, round, ""));
            return count;
        }

      private:
        std::optional<ContractRegistry<test::PainterClient>> registry;
        test::PaintersClient::Record record;
        std::uint32_t paintedType = 0;
        HaylenObject lifetimesObject{};
        HaylenObject typesObject{};
        HaylenObject eventsObject{};
    };

    template <typename Client> [[nodiscard]] static Client find(const Engine& engine) {
        return Client(engine.findObject(Names::intern(Client::kName)));
    }

    [[nodiscard]] static HaylenResult resultOf(const std::function<void()>& call) {
        try {
            call();
        } catch (const ContractError& error) {
            return error.getResult();
        }

        return HAYLEN_RESULT_OK;
    }
};

TEST_F(ContractRegistryTest, KeepsThePaintersOfPluginsUntilTheirOwnersEndOrTheyAreRemoved) {
    Fixture fixture;
    Engine& engine = fixture.engine();
    const test::PaintersClient painters = find<test::PaintersClient>(engine);
    const LifetimesClient lifetimes = find<LifetimesClient>(engine);
    ASSERT_TRUE(painters.isPresent());

    Brush owned;
    Brush kept;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    const HaylenOwner keeper = test::Owners::make(engine);
    const HaylenHandle first = painters.add(owned.getClient(), owner);
    const HaylenHandle second = painters.add(kept.getClient(), keeper);
    EXPECT_EQ(painters.paintAll(3, "both"), 2U);
    EXPECT_EQ(owned.painted, 3U);
    EXPECT_EQ(kept.painted, 3U);

    lifetimes.end(owner);
    EXPECT_EQ(painters.paintAll(2, "kept"), 1U);
    EXPECT_EQ(owned.painted, 3U);
    EXPECT_EQ(kept.painted, 5U);
    EXPECT_EQ(resultOf([&] { painters.remove(first); }), HAYLEN_RESULT_STALE);

    painters.remove(second);
    EXPECT_EQ(painters.paintAll(1, "none"), 0U);
    EXPECT_EQ(resultOf([&] { painters.remove(second); }), HAYLEN_RESULT_STALE);

    // A painter without its object, a painter without an owner and a painter under an owner that ended are refused, and nothing of them stays.
    EXPECT_EQ(resultOf([&] { painters.add(test::PainterClient(), keeper); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { painters.add(owned.getClient(), 0); }), HAYLEN_RESULT_INVALID);
    EXPECT_EQ(resultOf([&] { painters.add(owned.getClient(), owner); }), HAYLEN_RESULT_STALE);
    EXPECT_EQ(painters.paintAll(1, "none"), 0U);

    // A place that a removed painter left takes the next painter under a handle of its own.
    const HaylenHandle third = painters.add(kept.getClient(), keeper);
    EXPECT_NE(third, first);
    EXPECT_NE(third, second);
    EXPECT_EQ(painters.paintAll(1, "again"), 1U);
}

// The provider answers its record without a painter until one painted, which the client refuses, since the description does not mark the painter of a record as one that may be missing.
TEST_F(ContractRegistryTest, RefusesAnAnswerWithoutAnObjectThatItHasToHold) {
    Fixture fixture;
    const test::PaintersClient painters = find<test::PaintersClient>(fixture.engine());
    std::string refusal;
    try {
        static_cast<void>(painters.getRecord());
    } catch (const ContractError& error) {
        EXPECT_EQ(error.getResult(), HAYLEN_RESULT_FAILED);
        refusal = error.what();
    }

    EXPECT_EQ(refusal, "The call \"getRecord\" of \"haylen.test.Painters\" succeeded without the object \"painter\" that its answer has to hold. Report it to the author of the plugin that provides it.");

    Brush brush;
    painters.add(brush.getClient(), test::Owners::make(fixture.engine()));
    static_cast<void>(painters.paintAll(3, "round"));
    EXPECT_EQ(painters.getRecord().painter.getObject().self, brush.getObject().self);
}

TEST_F(ContractRegistryTest, LeavesNothingInAnOwnerThatOutlivesThePaintersItRemoved) {
    Fixture fixture;
    Engine& engine = fixture.engine();
    const test::PaintersClient painters = find<test::PaintersClient>(engine);
    const LifetimesClient lifetimes = find<LifetimesClient>(engine);
    const LifetimesService& service = engine.getKernel().getLifetimes();
    const std::size_t before = service.getEndActionCount();

    Brush brush;
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    for (int round = 0; round < 1000; ++round) {
        painters.remove(painters.add(brush.getClient(), owner));
    }

    EXPECT_EQ(service.getEndActionCount(), before);

    const HaylenHandle kept = painters.add(brush.getClient(), owner);
    EXPECT_EQ(service.getEndActionCount(), before + 1);
    lifetimes.end(owner);
    EXPECT_EQ(service.getEndActionCount(), before);
    EXPECT_EQ(resultOf([&] { painters.remove(kept); }), HAYLEN_RESULT_STALE);
}

TEST_F(ContractRegistryTest, PublishesTheEventOfTheDescriptionToCppAndToTheContractWithEveryField) {
    Fixture fixture;
    Engine& engine = fixture.engine();
    const test::PaintersClient painters = find<test::PaintersClient>(engine);
    const TypesClient types = find<TypesClient>(engine);
    const EventsClient events = find<EventsClient>(engine);

    const TypeDescriptor* painted = engine.getTypes().findEvent("painted");
    ASSERT_NE(painted, nullptr);
    EXPECT_EQ(painted->getName(), Painted::kName);

    // C++ hears the event by its descriptor and reads its fields through the type registry by their names.
    std::vector<Variant> fields;
    HaylenResult written = HAYLEN_RESULT_OK;
    // clang-format off
    const ScopedConnection heard(engine.getEvents().on(*painted, [&](EventBus::Event& event) {
        const HaylenInstance value{.type = event.getType().getId(), .pointer = const_cast<void*>(event.getValue())};
        for (const std::string_view name : {"strokes", "painters", "label", "ratio", "complete", "position", "tint"}) {
            fields.push_back(types.read(value, types.findProperty(painted->getId(), name)));
        }
        written = resultOf([&] { types.write(value, types.findProperty(painted->getId(), "strokes"), Variant::fromInteger(0)); });
    }));
    // clang-format on

    // A plugin hears it through the contract and reads it in the C++ form of the description.
    const LifetimesClient lifetimes = find<LifetimesClient>(engine);
    const HaylenOwner owner = lifetimes.create({.parent = 0, .next = nullptr});
    std::vector<std::string> labels;
    // clang-format off
    events.listen(painted->getId(), ContractCallback::make<EventsClient::Delivery>([&labels](const EventsClient::Delivery& delivery) {
        const Painted round = Painted::fromC(*static_cast<const HaylenTestPaintersPainted*>(delivery.event.pointer));
        labels.emplace_back(round.label);
    }), {.owner = owner, .priority = 0, .channel = "", .next = nullptr});
    // clang-format on

    Brush brush;
    painters.add(brush.getClient(), test::Owners::make(fixture.engine()));
    EXPECT_EQ(painters.paintAll(4, "round"), 1U);

    ASSERT_EQ(fields.size(), 7U);
    EXPECT_EQ(fields[0].getInteger(), 4);
    EXPECT_EQ(fields[1].getInteger(), 1);
    EXPECT_EQ(fields[2].getString(), "round");
    EXPECT_DOUBLE_EQ(fields[3].getNumber(), 4.0);
    EXPECT_TRUE(fields[4].getBool());
    EXPECT_EQ(fields[5].getVec2(), math::Vec2(2.0F, 3.0F));
    EXPECT_EQ(fields[6].getColor(), math::Color(0.25F, 0.5F, 0.75F, 1.0F));
    EXPECT_EQ(written, HAYLEN_RESULT_INVALID);
    EXPECT_EQ(labels, std::vector<std::string>{"round"});
    lifetimes.end(owner);
}

} // namespace haylen::core
