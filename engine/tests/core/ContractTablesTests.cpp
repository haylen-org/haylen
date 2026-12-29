#include <gtest/gtest.h>

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>

#include "haylen/audio/SoundStreamClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/contract/c/HaylenAudio.h"
#include "haylen/contract/c/HaylenTest.h"
#include "haylen/core/ContractArguments.hpp"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/ContractGuard.hpp"
#include "haylen/core/Variant.hpp"
#include "haylen/test/CommissionsClient.hpp"
#include "haylen/test/CommissionsProvider.hpp"
#include "haylen/test/PainterClient.hpp"
#include "haylen/test/PainterProvider.hpp"
#include "haylen/test/PaintersClient.hpp"
#include "haylen/test/PaintersProvider.hpp"

namespace haylen::core {

// The tables that a plugin of C fills by hand, where the interface `haylen.test.Painter` of the description of the tests lets a painter leave functions out.
class ContractTablesTest : public ::testing::Test {
  protected:
    // A painter of C++ that gives only what every painter gives.
    class Brush final : public test::PainterProvider {
      public:
        [[nodiscard]] std::uint32_t paint(std::uint32_t strokes) override {
            return strokes;
        }
    };

    // A provider of the service `haylen.test.Commissions` that knows none of the functions that may be left out, as one written before the service had them.
    class Broker final : public test::CommissionsProvider {
      public:
        void commission(test::PainterClient, test::CanvasClient, const test::CommissionsClient::Order&, HaylenCallback) override {}
    };

    // A provider that gives every function.
    class Studio final : public test::CommissionsProvider {
      public:
        void commission(test::PainterClient, test::CanvasClient, const test::CommissionsClient::Order&, HaylenCallback) override {}

        [[nodiscard]] bool isOpen() noexcept override {
            return false;
        }

        [[nodiscard]] const Variant& getPrice(std::uint32_t strokes) override {
            price = Variant::fromInteger(strokes);
            return price;
        }

        void cancel(HaylenCallback cancelled) override {
            ++cancels;
            ContractArguments::release(cancelled);
        }

        int cancels = 0;

      private:
        Variant price;
    };

    // The registry of painters, which counts the ones that reach it.
    class Painters final : public test::PaintersProvider {
      public:
        HaylenHandle add(test::PainterClient, HaylenOwner) override {
            return ++added;
        }

        void remove(HaylenHandle) override {}

        [[nodiscard]] test::PaintersClient::Record getRecord() override {
            return {};
        }

        [[nodiscard]] std::uint32_t paintAll(std::uint32_t, std::string_view) override {
            return 0;
        }

        HaylenHandle added = 0;
    };

    // The table of a painter that gives as little as the interface asks for.
    [[nodiscard]] static HaylenTestPainterTable makeTable() {
        HaylenTestPainterTable table{};
        // clang-format off
        table.paint = [](void*, std::uint32_t strokes, std::uint32_t* result, HaylenError*) {
            *result = strokes;
            return HaylenResult{HAYLEN_RESULT_OK};
        };
        // clang-format on
        table.fillArea = [](void*) {};
        return table;
    }

    // The sentence of a call that fails with the result, or a text that tells what happened instead.
    [[nodiscard]] static std::string refusalOf(HaylenResult result, const std::function<void()>& call) {
        try {
            call();
        } catch (const ContractError& error) {
            return error.getResult() == result ? error.what() : std::string(ContractError::getResultName(error.getResult()));
        }

        return "The call did not fail.";
    }

    static void expectLeftOut(const test::PainterClient& painter) {
        EXPECT_EQ(painter.paint(3), 3U);
        painter.drawOutline();
        EXPECT_FALSE(painter.isWet());
        EXPECT_FLOAT_EQ(painter.getThinning(), 1.0F);
        EXPECT_EQ(painter.getFinish(), test::PainterClient::Finish::Gloss);
        painter.save({});
        painter.restore(2);

        // A call that fails releases the callback that it took, whoever answers it.
        int released = 0;
        const HaylenCallback done{.invoke = nullptr, .user = &released, .release = [](void* user) { ++*static_cast<int*>(user); }};
        EXPECT_EQ(refusalOf(HAYLEN_RESULT_UNSUPPORTED, [&] { painter.dry(done); }), "The painter dries no paint.");
        EXPECT_EQ(released, 1);
    }

    Painters painters;
};

TEST_F(ContractTablesTest, AnswersACallOfAFunctionThatAProviderLeftOutAsTheDescriptionSays) {
    const HaylenTestPainterTable table = makeTable();
    expectLeftOut(test::PainterClient({&table, nullptr}));

    Brush brush;
    expectLeftOut(brush.getClient());
}

TEST_F(ContractTablesTest, AWrapperHandsAFunctionThatItDoesNotKnowToTheProviderInside) {
    int released = 0;
    const HaylenCallback cancelled{.invoke = nullptr, .user = &released, .release = [](void* user) { ++*static_cast<int*>(user); }};
    Broker outer;
    EXPECT_TRUE(outer.getClient().isOpen());
    EXPECT_EQ(refusalOf(HAYLEN_RESULT_UNSUPPORTED, [&] { static_cast<void>(outer.getClient().getPrice(3)); }), "The painter names no price.");
    outer.getClient().cancel(cancelled);
    EXPECT_EQ(released, 1);

    Studio studio;
    Broker middle;
    middle.getInnerObject() = studio.getObject();
    outer.getInnerObject() = middle.getObject();
    EXPECT_FALSE(outer.getClient().isOpen());
    EXPECT_EQ(outer.getClient().getPrice(3).getInteger(), 3);
    outer.getClient().cancel(cancelled);
    EXPECT_EQ(studio.cancels, 1);
    EXPECT_EQ(released, 2);
}

TEST_F(ContractTablesTest, RefusesATableAtItsRegistrationThatLacksWhatTheInterfaceRequires) {
    const test::PaintersClient registry = painters.getClient();
    const std::string subject = "The object for \"painter\" of the call \"add\" of \"haylen.test.Painters\" is not whole. Its table needs ";
    const std::string end = " of \"haylen.test.Painter\".";

    HaylenTestPainterTable table = makeTable();
    const test::PainterClient painter({&table, nullptr});
    EXPECT_EQ(registry.add(painter, 1), 1U);

    table.paint = nullptr;
    EXPECT_EQ(refusalOf(HAYLEN_RESULT_INVALID, [&] { registry.add(painter, 1); }), subject + "the function \"paint\"" + end);

    table = makeTable();
    table.fillArea = nullptr;
    EXPECT_EQ(refusalOf(HAYLEN_RESULT_INVALID, [&] { registry.add(painter, 1); }), subject + "one of the functions \"drawOutline\" and \"fillArea\"" + end);

    table = makeTable();
    table.save = [](void*, HaylenSink) {};
    EXPECT_EQ(refusalOf(HAYLEN_RESULT_INVALID, [&] { registry.add(painter, 1); }), subject + "all of the functions \"save\" and \"restore\" or none of them" + end);

    EXPECT_EQ(painters.added, 1U);
}

// Nobody receives the object of a call that fails, so it goes back to the plugin that made it, while a borrowed one stays with its provider.
TEST_F(ContractTablesTest, ReleasesAReturnedObjectThatLacksWhatItsInterfaceRequires) {
    int released = 0;
    HaylenAudioSoundStreamTable table{};
    table.release = [](void* self) { ++*static_cast<int*>(self); };
    const HaylenObject stream{&table, &released};
    EXPECT_EQ(refusalOf(HAYLEN_RESULT_FAILED, [&] { ContractGuard::Collector::requireWhole<audio::SoundStreamClient>(stream, "haylen.audio.Decoder", "open"); }), "The call \"open\" of \"haylen.audio.Decoder\" returned an object that is not whole. Its table needs the function \"getFormat\" of \"haylen.audio.SoundStream\". Report it to the author of the plugin that provides it.");
    EXPECT_EQ(released, 1);

    EXPECT_THROW(ContractGuard::Collector::requireWholeBorrowed<audio::SoundStreamClient>(stream, "haylen.audio.Decoder", "open"), ContractError);
    EXPECT_EQ(released, 1);
}

} // namespace haylen::core
