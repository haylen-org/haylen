#include "3d/physics/ArticulationIslands3D.hpp"

#include <algorithm>
#include <tuple>

#include "haylen/3d/physics/Articulation3D.hpp"
#include "haylen/3d/physics/PhysicsWorld3D.hpp"

namespace haylen::physics3d {

void ArticulationIslands3D::step(PhysicsWorld3D& world, std::span<Articulation3D* const> articulations, float deltaSeconds) {
    for (Articulation3D* articulation : articulations) {
        articulation->settle();
    }

    members.clear();
    fallen.clear();
    for (Articulation3D* articulation : articulations) {
        if (articulation->prepare()) {
            members.push_back({.tree = articulation, .bounds = articulation->getReach(), .island = members.size()});
        }
    }

    findIslands();
    for (std::size_t first = 0; first < members.size(); ++first) {
        if (members[first].island != first) {
            continue;
        }

        trees.clear();
        for (const Member& member : members) {
            if (member.island == first) {
                trees.push_back(member.tree);
            }
        }

        solve(world, deltaSeconds);
    }
}

void ArticulationIslands3D::rest() {
    for (Articulation3D* tree : fallen) {
        tree->restLinks();
    }
}

// The trees sweep along one axis, so each one meets only those whose bounds start before its own end.
void ArticulationIslands3D::findIslands() {
    order.resize(members.size());
    for (std::size_t index = 0; index < order.size(); ++index) {
        order[index] = index;
    }

    std::ranges::sort(order, {}, [this](std::size_t index) { return std::tuple(members[index].bounds.min.x, index); });
    for (std::size_t from = 0; from < order.size(); ++from) {
        const Member& member = members[order[from]];
        for (std::size_t to = from + 1; to < order.size() && members[order[to]].bounds.min.x <= member.bounds.max.x; ++to) {
            const Member& near = members[order[to]];
            if (member.bounds.intersects(near.bounds) && member.tree->canMeet(*near.tree)) {
                join(order[from], order[to]);
            }
        }
    }
}

void ArticulationIslands3D::join(std::size_t first, std::size_t second) {
    const std::size_t kept = std::min(members[first].island, members[second].island);
    const std::size_t moved = std::max(members[first].island, members[second].island);
    if (kept == moved) {
        return;
    }

    for (const Member& member : members) {
        const bool shares = member.island == kept && std::ranges::any_of(members, [&member, moved](const Member& other) { return other.island == moved && member.tree->sharesParent(*other.tree); });
        if (shares) {
            return;
        }
    }

    for (Member& member : members) {
        if (member.island == moved) {
            member.island = kept;
        }
    }
}

// The trees split the step into the most substeps and solve them in the most iterations that one of them asks for.
void ArticulationIslands3D::solve(PhysicsWorld3D& world, float deltaSeconds) {
    contacts.clear(solver);
    int substeps = 1;
    int iterations = 1;
    std::size_t degrees = 0;
    for (Articulation3D* tree : trees) {
        const Articulation3D::Options& options = tree->getOptions();
        substeps = std::max(substeps, options.substeps);
        iterations = std::max(iterations, options.iterations);
        tree->start(deltaSeconds);
        tree->join(contacts);
        degrees += tree->getDegrees();
    }

    for (std::size_t index = 0; index < trees.size(); ++index) {
        trees[index]->collect(contacts, solver, index);
    }

    contacts.collectSupports(world);
    velocities.assign(degrees, 0.0);
    const float seconds = deltaSeconds / static_cast<float>(substeps);
    for (int substep = 0; substep < substeps; ++substep) {
        solver.reset();
        for (Articulation3D* tree : trees) {
            tree->predict(solver, velocities, seconds);
        }

        contacts.addRows(solver, world.getPenetrationSlop(), seconds);
        for (std::size_t index = 0; index < trees.size(); ++index) {
            trees[index]->addLimits(solver, index, velocities, seconds);
        }

        solver.solveRows(velocities, iterations);
        contacts.gather(solver, seconds);
        for (std::size_t index = 0; index < trees.size(); ++index) {
            trees[index]->integrate(solver.velocitiesOf(index, velocities), seconds);
        }
    }

    contacts.push(world, deltaSeconds);
    bool still = true;
    for (Articulation3D* tree : trees) {
        tree->finish(deltaSeconds);
        still = tree->countSleep(deltaSeconds) && still;
    }

    for (Articulation3D* tree : trees) {
        if (still) {
            tree->fallAsleep();
            fallen.push_back(tree);
        }

        tree->moveLinks(deltaSeconds);
    }
}

} // namespace haylen::physics3d
