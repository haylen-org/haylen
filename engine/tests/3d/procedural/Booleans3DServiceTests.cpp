#include <gtest/gtest.h>

#include "haylen/3d/procedural/Booleans3DClient.hpp"
#include "haylen/contract/HaylenContract.h"
#include "haylen/core/ContractError.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/LifetimesClient.hpp"
#include "haylen/test/FakeProcedural3DBoolean3D.hpp"
#include "support/EngineFixture.hpp"

namespace haylen::procedural3d {

// A plugin brings a boolean of its own, which combines the meshes of the app until its owner ends.
class Booleans3DServiceTest : public ::testing::Test {
  protected:
    test::EngineFixture fixture{{{"haylen.json", R"({"name": "Dig", "identifier": "com.haylen.app.dig", "engine": {"add": ["haylen.procedural3d.manifold"]}})"}}};
    test::FakeProcedural3DBoolean3D own;
};

TEST_F(Booleans3DServiceTest, TheBooleanAddedLastAnswersUntilItsOwnerEnds) {
    fixture.frames(1);
    const auto booleans = fixture.engine().getClient<Booleans3DClient>();
    const auto lifetimes = fixture.engine().getClient<core::LifetimesClient>();
    const HaylenObject builtIn = booleans.getLatest().getObject();

    const HaylenOwner owner = lifetimes.create({});
    static_cast<void>(booleans.add(own.getClient(), owner));
    EXPECT_EQ(booleans.getLatest().getObject().self, own.getObject().self);
    lifetimes.end(owner);
    EXPECT_EQ(booleans.getLatest().getObject().self, builtIn.self);
}

} // namespace haylen::procedural3d
