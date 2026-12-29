#include "haylen/animation/BlendTree.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <limits>
#include <numeric>
#include <span>
#include <string>
#include <utility>

#include "haylen/animation/Playhead.hpp"
#include "haylen/math/Delaunay2D.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::animation {

// Reads the nodes of a tree depth first, inlining the named trees that it takes in and refusing a named tree that takes itself in.
class BlendTree::Parser final {
  public:
    Parser(BlendTree& owner, const std::optional<core::JsonReader>& namedTrees, ParameterSlot slot) : tree(owner), trees(namedTrees), parameter(slot) {}

    std::size_t read(const core::JsonReader& reader, std::size_t parentMask) {
        if (reader.getValue().is_string()) {
            Node clip{.kind = Kind::Clip, .clip = reader.readText(), .mask = parentMask};
            requireClip(reader, clip.clip);
            return add(std::move(clip));
        }

        reader.requireObject();
        const Kind kind = reader.at("node").readName<Kind>();
        reader.requireObject(knownKeys(kind));
        const std::size_t mask = combine(reader, parentMask);
        switch (kind) {
        case Kind::Clip:
            return readClip(reader, mask);
        case Kind::Blend2:
        case Kind::Blend3:
        case Kind::Select:
            return readInputs(reader, kind, mask);
        case Kind::Add:
            return readAdd(reader, mask);
        case Kind::OneShot:
            return readOneShot(reader, mask);
        case Kind::TimeScale:
        case Kind::Seek:
            return readScale(reader, kind, mask);
        case Kind::BlendSpace:
            return readSpace(reader, mask);
        case Kind::Tree:
            break;
        }

        return readTree(reader, mask);
    }

  private:
    // The seconds that a one-shot fades in and out by default.
    static constexpr float kOneShotFade = 0.15F;

    static constexpr std::array<std::string_view, 5> kClipKeys{"node", "mask", "clip", "speed", "loop"};
    static constexpr std::array<std::string_view, 5> kBlendKeys{"node", "mask", "inputs", "by", "sync"};
    static constexpr std::array<std::string_view, 6> kAddKeys{"node", "mask", "base", "additive", "by", "weight"};
    static constexpr std::array<std::string_view, 7> kOneShotKeys{"node", "mask", "base", "shot", "fire", "fadeIn", "fadeOut"};
    static constexpr std::array<std::string_view, 5> kTimeScaleKeys{"node", "mask", "input", "by", "scale"};
    static constexpr std::array<std::string_view, 4> kSeekKeys{"node", "mask", "input", "by"};
    static constexpr std::array<std::string_view, 6> kSelectKeys{"node", "mask", "inputs", "by", "fade", "sync"};
    static constexpr std::array<std::string_view, 5> kSpaceKeys{"node", "mask", "points", "by", "sync"};
    static constexpr std::array<std::string_view, 3> kTreeKeys{"node", "mask", "tree"};

    [[nodiscard]] static std::span<const std::string_view> knownKeys(Kind kind) noexcept {
        switch (kind) {
        case Kind::Clip:
            return kClipKeys;
        case Kind::Blend2:
        case Kind::Blend3:
            return kBlendKeys;
        case Kind::Add:
            return kAddKeys;
        case Kind::OneShot:
            return kOneShotKeys;
        case Kind::TimeScale:
            return kTimeScaleKeys;
        case Kind::Seek:
            return kSeekKeys;
        case Kind::Select:
            return kSelectKeys;
        case Kind::BlendSpace:
            return kSpaceKeys;
        case Kind::Tree:
            break;
        }

        return kTreeKeys;
    }

    std::size_t add(Node node) {
        tree.nodes.push_back(std::move(node));
        return tree.nodes.size() - 1;
    }

    void requireClip(const core::JsonReader& reader, const std::string& clip) const {
        if (clip.empty()) {
            reader.fail("the name of a clip");
        }
        if (tree.nodes.size() >= kMaxNodes) {
            reader.failBecause("makes the tree grow past " + std::to_string(kMaxNodes) + " nodes. Take subtrees in fewer times.");
        }
    }

    // The mask of the node is the product of its own mask and the masks of the nodes above it, where a bone that one mask leaves out moves with none.
    std::size_t combine(const core::JsonReader& reader, std::size_t parentMask) {
        const std::optional<core::JsonReader> found = reader.find("mask");
        if (!found) {
            return parentMask;
        }

        found->requireObject();
        Mask own;
        for (const auto& [bone, weight] : found->getValue().items()) {
            own[bone] = found->at(bone).readFloat(0.0F, 1.0F);
        }
        if (own.empty()) {
            found->fail("the weights of one bone or more");
        }

        const Mask& above = tree.masks[parentMask];
        Mask combined;
        if (above.empty()) {
            combined = std::move(own);
        } else {
            for (const auto& [bone, weight] : own) {
                const auto shared = above.find(bone);
                if (shared != above.end()) {
                    combined[bone] = weight * shared->second;
                }
            }
        }

        if (combined.empty()) {
            found->failBecause("shares no bone with the masks of the nodes above it, so the clips under it would move nothing.");
        }

        const auto existing = std::ranges::find(tree.masks, combined);
        if (existing != tree.masks.end()) {
            return static_cast<std::size_t>(existing - tree.masks.begin());
        }

        tree.masks.push_back(std::move(combined));
        return tree.masks.size() - 1;
    }

    std::size_t readClip(const core::JsonReader& reader, std::size_t mask) {
        Node clip{.kind = Kind::Clip, .clip = reader.at("clip").readText(), .mask = mask};
        requireClip(reader.at("clip"), clip.clip);
        reader.readInto("loop", clip.loop);
        if (const std::optional<core::JsonReader> speed = reader.find("speed")) {
            clip.value = speed->readFloat(-std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
        }

        return add(std::move(clip));
    }

    std::size_t readInputs(const core::JsonReader& reader, Kind kind, std::size_t mask) {
        Node node{.kind = kind, .by = parameter(reader.at("by"), Use::Number), .mask = mask};
        reader.readInto("sync", node.sync);
        if (kind == Kind::Select) {
            node.fadeIn = reader.find("fade") ? reader.at("fade").readFloat(0.0F, std::numeric_limits<float>::max()) : 0.0F;
        }

        const core::JsonReader inputs = reader.at("inputs");
        inputs.requireList();
        const std::size_t count = inputs.size();
        const bool fits = kind == Kind::Blend2 ? count == 2 : kind == Kind::Blend3 ? count == 3 : count >= 2;
        if (!fits) {
            inputs.fail(kind == Kind::Blend2 ? "a list of two inputs" : kind == Kind::Blend3 ? "a list of three inputs" : "a list of two inputs or more");
        }

        for (std::size_t index = 0; index < count; ++index) {
            node.inputs.push_back(read(inputs.item(index), mask));
        }

        return add(std::move(node));
    }

    std::size_t readAdd(const core::JsonReader& reader, std::size_t mask) {
        Node node{.kind = Kind::Add, .mask = mask};
        readValue(reader, node, "weight", 0.0F, 1.0F);
        node.inputs.push_back(read(reader.at("base"), mask));
        node.inputs.push_back(read(reader.at("additive"), mask));
        return add(std::move(node));
    }

    std::size_t readOneShot(const core::JsonReader& reader, std::size_t mask) {
        Node node{.kind = Kind::OneShot, .by = parameter(reader.at("fire"), Use::Trigger), .mask = mask};
        node.fadeIn = reader.find("fadeIn") ? reader.at("fadeIn").readFloat(0.0F, std::numeric_limits<float>::max()) : kOneShotFade;
        node.fadeOut = reader.find("fadeOut") ? reader.at("fadeOut").readFloat(0.0F, std::numeric_limits<float>::max()) : kOneShotFade;
        node.inputs.push_back(read(reader.at("base"), mask));
        const std::size_t firstOfShot = tree.nodes.size();
        node.inputs.push_back(read(reader.at("shot"), mask));
        for (std::size_t index = firstOfShot; index < tree.nodes.size(); ++index) {
            if (tree.nodes[index].kind == Kind::Clip) {
                node.firstClip = index;
                break;
            }
        }

        return add(std::move(node));
    }

    std::size_t readScale(const core::JsonReader& reader, Kind kind, std::size_t mask) {
        Node node{.kind = kind, .mask = mask};
        if (kind == Kind::Seek) {
            node.by = parameter(reader.at("by"), Use::Number);
        } else {
            readValue(reader, node, "scale", -std::numeric_limits<float>::max(), std::numeric_limits<float>::max());
        }

        node.inputs.push_back(read(reader.at("input"), mask));
        return add(std::move(node));
    }

    // A node reads its number from the parameter that `by` names, or from the constant of the key, one of the two.
    void readValue(const core::JsonReader& reader, Node& node, std::string_view key, float minimum, float maximum) {
        const std::optional<core::JsonReader> constant = reader.find(key);
        const std::optional<core::JsonReader> by = reader.find("by");
        if (constant && by) {
            reader.failBecause("takes \"by\" or \"" + std::string(key) + "\", one of the two.");
        }
        if (by) {
            node.by = parameter(*by, Use::Number);
        } else if (constant) {
            node.value = constant->readFloat(minimum, maximum);
        }
    }

    // A blend space lies on a line when its points stand at numbers and on a plane when they stand at vectors, as the place of its first point tells.
    std::size_t readSpace(const core::JsonReader& reader, std::size_t mask) {
        const core::JsonReader points = reader.at("points");
        points.requireList();
        const bool plane = points.size() > 0 && points.item(0).isObject() && points.item(0).at("at").isList();
        Node node{.kind = Kind::BlendSpace, .by = parameter(reader.at("by"), plane ? Use::Vector : Use::Number), .mask = mask};
        reader.readInto("sync", node.sync);
        if (points.size() < (plane ? 3U : 2U)) {
            points.fail(plane ? "a list of three points or more" : "a list of two points or more");
        }

        for (std::size_t index = 0; index < points.size(); ++index) {
            const core::JsonReader point = points.item(index);
            point.requireObject({"input", "at"});
            const core::JsonReader at = point.at("at");
            const math::Vec2 place = plane ? at.readVec2() : math::Vec2{at.readFloat(), 0.0F};
            if (std::ranges::find(node.points, place) != node.points.end()) {
                at.failBecause("repeats the place of a point before it, so the blend space cannot tell the two apart.");
            }

            node.points.push_back(place);
            node.inputs.push_back(read(point.at("input"), mask));
        }

        if (plane) {
            triangulate(reader, node);
        } else {
            sortLine(node);
        }

        return add(std::move(node));
    }

    static void sortLine(Node& node) {
        std::vector<std::size_t> order(node.points.size());
        std::iota(order.begin(), order.end(), 0U);
        std::ranges::sort(order, [&node](std::size_t left, std::size_t right) { return node.points[left].x < node.points[right].x; });

        std::vector<math::Vec2> points;
        std::vector<std::size_t> inputs;
        for (const std::size_t index : order) {
            points.push_back(node.points[index]);
            inputs.push_back(node.inputs[index]);
        }

        node.points = std::move(points);
        node.inputs = std::move(inputs);
    }

    static void triangulate(const core::JsonReader& reader, Node& node) {
        const math::Delaunay2D delaunay(node.points);
        if (delaunay.getTriangleCount() == 0) {
            reader.at("points").failBecause("lies on one line, while a blend space of two dimensions needs three points or more that span an area.");
        }

        node.triangles.assign(delaunay.getTriangles().begin(), delaunay.getTriangles().end());
        node.hull.assign(delaunay.getHull().begin(), delaunay.getHull().end());
    }

    std::size_t readTree(const core::JsonReader& reader, std::size_t mask) {
        const core::JsonReader name = reader.at("tree");
        const std::string named = name.readText();
        const std::optional<core::JsonReader> found = trees ? trees->find(named) : std::nullopt;
        if (!found) {
            name.failBecause("names no tree of \"trees\".");
        }
        if (std::ranges::find(open, named) != open.end()) {
            name.failBecause("takes in the tree \"" + named + "\" inside itself, which would never end.");
        }

        open.push_back(named);
        const std::size_t inlined = read(*found, mask);
        open.pop_back();
        return inlined;
    }

    BlendTree& tree;
    const std::optional<core::JsonReader>& trees;
    ParameterSlot parameter;
    std::vector<std::string> open;
};

BlendTree BlendTree::parse(const core::JsonReader& root, const std::optional<core::JsonReader>& trees, ParameterSlot parameter) {
    BlendTree tree;
    tree.masks.emplace_back();
    Parser parser(tree, trees, parameter);
    tree.root = parser.read(root, 0);
    return tree;
}

std::vector<std::string> BlendTree::getClipNames() const {
    std::vector<std::string> names;
    for (const Node& node : nodes) {
        if (node.kind == Kind::Clip && std::ranges::find(names, node.clip) == names.end()) {
            names.push_back(node.clip);
        }
    }

    return names;
}

BlendTree::Playback BlendTree::makePlayback() const {
    return {.entries = std::vector<Playback::Entry>(nodes.size())};
}

void BlendTree::evaluate(const std::vector<float>& values, Playback& playback, float deltaSeconds, float weight, ClipDuration duration, std::vector<Leaf>& leaves, std::vector<Answer>& answers) const {
    if (weight <= 0.0F) {
        return;
    }

    Pass pass{.values = values, .playback = playback, .deltaSeconds = deltaSeconds, .duration = duration, .leaves = leaves, .answers = answers};
    visit(root, {.weight = weight}, pass);
}

float BlendTree::placeSeek(const Node& clip, float seek, float duration) noexcept {
    if (seek <= duration || clip.loop == Loop::Once || !(duration > 0.0F)) {
        return std::min(seek, duration);
    }
    if (clip.loop == Loop::Loop) {
        return std::fmod(seek, duration);
    }

    const float place = std::fmod(seek, duration * 2.0F);
    return place <= duration ? place : duration * 2.0F - place;
}

float BlendTree::readValue(const Node& node, const std::vector<float>& values) noexcept {
    return node.by ? values[*node.by] : node.value;
}

void BlendTree::visitShare(std::size_t input, float share, const Reach& reach, Pass& pass) const {
    if (!(share > 0.0F)) {
        return;
    }

    Reach shared = reach;
    shared.weight *= share;
    visit(input, shared, pass);
}

void BlendTree::visit(std::size_t index, const Reach& reach, Pass& pass) const {
    const Node& node = nodes[index];
    Reach inner = reach;
    if (node.sync) {
        inner.group = index;
    }

    switch (node.kind) {
    case Kind::Clip: {
        const float speed = reach.speed * node.value;
        if (inner.restart) {
            inner.seek = Playhead::getStart(pass.duration(node.clip), speed);
        } else if (inner.seek) {
            inner.seek = placeSeek(node, *inner.seek, pass.duration(node.clip));
        }

        pass.leaves.push_back({.node = index, .clip = node.clip, .weight = reach.weight, .speed = speed, .loop = node.loop, .additive = reach.additive, .mask = node.mask == 0 ? nullptr : &masks[node.mask], .seek = inner.seek, .group = reach.group});
        return;
    }
    case Kind::Blend2: {
        const float share = math::Math::saturate(readValue(node, pass.values));
        visitShare(node.inputs[0], 1.0F - share, inner, pass);
        visitShare(node.inputs[1], share, inner, pass);
        return;
    }
    case Kind::Blend3: {
        const float lean = std::clamp(readValue(node, pass.values), -1.0F, 1.0F);
        visitShare(node.inputs[0], -lean, inner, pass);
        visitShare(node.inputs[1], 1.0F - std::abs(lean), inner, pass);
        visitShare(node.inputs[2], lean, inner, pass);
        return;
    }
    case Kind::Add: {
        visitShare(node.inputs[0], 1.0F, inner, pass);
        Reach added = inner;
        added.additive = true;
        visitShare(node.inputs[1], math::Math::saturate(readValue(node, pass.values)), added, pass);
        return;
    }
    case Kind::OneShot:
        visitOneShot(index, inner, pass);
        return;
    case Kind::TimeScale:
        inner.speed *= readValue(node, pass.values);
        visit(node.inputs[0], inner, pass);
        return;
    case Kind::Seek: {
        const float request = pass.values[*node.by];
        if (request >= 0.0F) {
            inner.seek = request;
            inner.restart = false;
            pass.answers.push_back({.slot = *node.by, .value = -1.0F});
        }

        visit(node.inputs[0], inner, pass);
        return;
    }
    case Kind::Select:
        visitSelect(index, inner, pass);
        return;
    case Kind::BlendSpace:
        if (node.triangles.empty()) {
            visitLine(node, inner, pass);
        } else {
            visitPlane(node, inner, pass);
        }
        return;
    case Kind::Tree:
        break;
    }
}

// The part of a shot that shows, which rises from the part that it had as it fired and falls before the shot ends.
float BlendTree::getShotShare(const Node& node, const Playback::Entry& entry) noexcept {
    if (!entry.active || !(entry.duration > 0.0F)) {
        return 0.0F;
    }

    float share = 1.0F;
    if (node.fadeIn > 0.0F) {
        share = std::min(1.0F, entry.entered + (1.0F - entry.entered) * (entry.elapsed / node.fadeIn));
    }

    return node.fadeOut > 0.0F ? std::min(share, (entry.duration - entry.elapsed) / node.fadeOut) : share;
}

// A trigger fires the shot from its start, which comes in over the base, from the part of the pose that it holds already when it fires again, and goes out again before the first clip under it ends, a pass of that clip counted in the time of the clip.
void BlendTree::visitOneShot(std::size_t index, const Reach& reach, Pass& pass) const {
    const Node& node = nodes[index];
    Playback::Entry& entry = pass.playback.entries[index];
    const bool fired = pass.values[*node.by] != 0.0F;
    if (fired) {
        pass.answers.push_back({.slot = *node.by, .value = 0.0F});
        entry.entered = getShotShare(node, entry);
        entry.active = true;
        entry.elapsed = 0.0F;
        entry.duration = pass.duration(nodes[node.firstClip].clip);
    }
    if (entry.active && !(entry.duration > 0.0F)) {
        entry.active = false;
    }

    const float share = getShotShare(node, entry);
    visitShare(node.inputs[0], 1.0F - share, reach, pass);
    if (!entry.active) {
        return;
    }

    // The shot keeps its time while its fade in still shows nothing, at the speed of its first clip once that clip shows.
    Reach shot = reach;
    if (fired) {
        shot.restart = true;
    }

    const std::size_t first = pass.leaves.size();
    visitShare(node.inputs[1], share, shot, pass);
    float speed = 1.0F;
    for (std::size_t leaf = first; leaf < pass.leaves.size(); ++leaf) {
        if (pass.leaves[leaf].node == node.firstClip) {
            speed = std::abs(pass.leaves[leaf].speed);
            break;
        }
    }

    entry.elapsed += pass.deltaSeconds * speed;
    if (entry.elapsed >= entry.duration) {
        entry.active = false;
    }
}

// The whole part of the number picks the input, and the input before goes on under the new one until the fade ends, while the new input starts from the start of its clips unless the pick keeps them in step.
void BlendTree::visitSelect(std::size_t index, const Reach& reach, Pass& pass) const {
    const Node& node = nodes[index];
    Playback::Entry& entry = pass.playback.entries[index];
    const float value = readValue(node, pass.values);
    const float last = static_cast<float>(node.inputs.size() - 1);
    const std::size_t pick = value >= 0.0F ? static_cast<std::size_t>(std::min(std::floor(value), last)) : 0U;
    if (!entry.active) {
        entry.active = true;
        entry.current = pick;
        entry.previous.reset();
    } else if (pick != entry.current) {
        entry.previous = entry.current;
        entry.current = pick;
        entry.elapsed = 0.0F;
        entry.restart = !node.sync;
    }

    const float share = node.fadeIn > 0.0F && entry.previous ? std::min(1.0F, entry.elapsed / node.fadeIn) : 1.0F;
    if (entry.previous && share < 1.0F) {
        visitShare(node.inputs[*entry.previous], 1.0F - share, reach, pass);
    }

    Reach picked = reach;
    if (entry.restart) {
        picked.restart = true;
        entry.restart = false;
    }

    visitShare(node.inputs[entry.current], share, picked, pass);
    entry.elapsed += pass.deltaSeconds;
    if (share >= 1.0F) {
        entry.previous.reset();
    }
}

// The points lie sorted along the line, so the value falls between two neighbors, or past an end, where the point at that end takes the whole weight.
void BlendTree::visitLine(const Node& node, const Reach& reach, Pass& pass) const {
    const float value = readValue(node, pass.values);
    if (!(value > node.points.front().x)) {
        visit(node.inputs.front(), reach, pass);
        return;
    }
    if (value >= node.points.back().x) {
        visit(node.inputs.back(), reach, pass);
        return;
    }

    std::size_t upper = 1;
    while (node.points[upper].x <= value) {
        ++upper;
    }

    const float low = node.points[upper - 1].x;
    const float share = (value - low) / (node.points[upper].x - low);
    visitShare(node.inputs[upper - 1], 1.0F - share, reach, pass);
    visitShare(node.inputs[upper], share, reach, pass);
}

// Inside the triangulation the corners of the triangle that holds the vector take its barycentric weights, and outside it the two ends of the nearest edge of the hull share the weight by the place of the nearest point on that edge.
void BlendTree::visitPlane(const Node& node, const Reach& reach, Pass& pass) const {
    const math::Vec2 vector{pass.values[*node.by], pass.values[*node.by + 1]};
    constexpr float kTolerance = 1.0e-5F;
    for (std::size_t corner = 0; corner + 2 < node.triangles.size(); corner += 3) {
        const math::Vec2 a = node.points[node.triangles[corner]];
        const math::Vec2 b = node.points[node.triangles[corner + 1]];
        const math::Vec2 c = node.points[node.triangles[corner + 2]];
        const float area = math::Vec2::cross(b - a, c - a);
        const float weightA = math::Vec2::cross(b - vector, c - vector) / area;
        const float weightB = math::Vec2::cross(c - vector, a - vector) / area;
        const float weightC = 1.0F - weightA - weightB;
        if (weightA < -kTolerance || weightB < -kTolerance || weightC < -kTolerance) {
            continue;
        }

        visitShare(node.inputs[node.triangles[corner]], weightA, reach, pass);
        visitShare(node.inputs[node.triangles[corner + 1]], weightB, reach, pass);
        visitShare(node.inputs[node.triangles[corner + 2]], weightC, reach, pass);
        return;
    }

    float nearest = std::numeric_limits<float>::max();
    std::size_t from = 0;
    std::size_t to = 0;
    float along = 0.0F;
    for (std::size_t index = 0; index < node.hull.size(); ++index) {
        const std::size_t start = node.hull[index];
        const std::size_t end = node.hull[(index + 1) % node.hull.size()];
        const math::Vec2 edge = node.points[end] - node.points[start];
        const float share = math::Math::saturate(math::Vec2::dot(vector - node.points[start], edge) / math::Vec2::dot(edge, edge));
        const float distance = (node.points[start] + edge * share - vector).getLengthSquared();
        if (distance < nearest) {
            nearest = distance;
            from = start;
            to = end;
            along = share;
        }
    }

    visitShare(node.inputs[from], 1.0F - along, reach, pass);
    visitShare(node.inputs[to], along, reach, pass);
}

} // namespace haylen::animation
