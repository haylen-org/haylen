#pragma once

#include <cstddef>
#include <span>
#include <vector>

#include "3d/physics/ArticulationContacts3D.hpp"
#include "3d/physics/ArticulationSolver3D.hpp"
#include "haylen/math/Box3D.hpp"

namespace haylen::physics3d {

class Articulation3D;
class PhysicsWorld3D;

// Steps the articulations of a world in islands: the awake trees that stand close enough to touch solve together, with one row for each contact between two links, so a tree that rests on another presses it with its weight as one body presses another, and they fall asleep together. Trees that one dynamic body carries solve one after the other, since each of them moves that body, and meet each other as kinematic bodies. The islands and their trees go in the order the articulations were made, which keeps every step the same on every platform. It allocates nothing once its storage grew.
class ArticulationIslands3D final {
  public:
    // Steps the articulations by the seconds, each island to the end of the step before the next one starts.
    void step(PhysicsWorld3D& world, std::span<Articulation3D* const> articulations, float deltaSeconds);

    // Puts the links of the trees that fell asleep in the step to sleep, once the step of the world moved them.
    void rest();

  private:
    // An awake tree with its bounds and the first tree of its island.
    struct Member {
        Articulation3D* tree = nullptr;
        math::Box3D bounds{};
        std::size_t island = 0;
    };

    void findIslands();

    // Joins the islands of two trees, unless a dynamic body carries a tree of each.
    void join(std::size_t first, std::size_t second);
    void solve(PhysicsWorld3D& world, float deltaSeconds);

    ArticulationSolver3D solver;
    ArticulationContacts3D contacts;
    std::vector<Member> members;
    std::vector<std::size_t> order;
    std::vector<Articulation3D*> trees;
    std::vector<Articulation3D*> fallen;
    std::vector<double> velocities;
};

} // namespace haylen::physics3d
