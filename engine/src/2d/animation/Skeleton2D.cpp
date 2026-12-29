#include "haylen/2d/animation/Skeleton2D.hpp"

#include "haylen/core/JsonReader.hpp"
#include "haylen/core/TypeBuilder.hpp"

#include <algorithm>
#include <array>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <numbers>
#include <optional>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace haylen::animation2d {

// Reads a document part by part, bones first, so every later reference finds what it names, and words every error with the part at fault and the file it comes from.
class Skeleton2D::Reader final {
  public:
    Reader(Skeleton2D& target, std::string_view name) : data(target), file(name) {}

    void read(const core::Json& document) {
        const core::JsonReader root(document, file);
        root.requireObject({"atlas", "bones", "slots", "skins", "ik", "transform", "clips"});

        if (const std::optional<core::JsonReader> list = root.find("bones")) {
            readBones(*list);
        }

        if (data.bones.empty()) {
            throw std::invalid_argument("The skeleton \"" + file + "\" needs at least one bone.");
        }

        if (const std::optional<core::JsonReader> list = root.find("slots")) {
            readSlots(*list);
        }

        if (const std::optional<core::JsonReader> described = root.find("skins")) {
            readSkins(*described);
        }

        completeSkins();
        if (const std::optional<core::JsonReader> list = root.find("ik")) {
            readIk(*list);
        }

        if (const std::optional<core::JsonReader> list = root.find("transform")) {
            readTransforms(*list);
        }

        if (const std::optional<core::JsonReader> described = root.find("clips")) {
            for (const std::string& name : keysOf(*described)) {
                data.clips.push_back(readClip(name, described->at(name)));
            }
        }
    }

  private:
    static constexpr float kDegrees = std::numbers::pi_v<float> / 180.0F;
    static constexpr std::string_view kCurveNeeds = "\"linear\", \"step\", the name of an easing or four numbers of a Bezier curve";

    // The number of items of a list, where an empty object counts as an empty list, since an empty table of Lua reaches the reader as an empty object.
    [[nodiscard]] static std::size_t countItems(const core::JsonReader& list) {
        if (list.isObject() && list.size() == 0) {
            return 0;
        }

        return list.requireList().size();
    }

    // The keys of an object in the order of their names.
    [[nodiscard]] static std::vector<std::string> keysOf(const core::JsonReader& object) {
        object.requireObject();
        std::vector<std::string> names;
        for (const auto& [key, value] : object.getValue().items()) {
            names.push_back(key);
        }

        return names;
    }

    [[nodiscard]] static std::vector<float> readFloats(const core::JsonReader& list) {
        std::vector<float> values;
        for (std::size_t index = 0; index < countItems(list); ++index) {
            values.push_back(list.item(index).readFloat());
        }

        return values;
    }

    // Reads a flat list of numbers as points, an x and a y each.
    [[nodiscard]] static std::vector<math::Vec2> readPairs(const core::JsonReader& list) {
        const std::size_t count = countItems(list);
        if (count % 2 != 0) {
            list.fail("a list of numbers in pairs, an x and a y each");
        }

        std::vector<math::Vec2> points;
        for (std::size_t index = 0; index < count; index += 2) {
            points.push_back({list.item(index).readFloat(), list.item(index + 1).readFloat()});
        }

        return points;
    }

    // Vertex indices are whole numbers from 0 up, so none truncates or wraps into another vertex.
    [[nodiscard]] static std::vector<std::uint32_t> readIndices(const core::JsonReader& list) {
        std::vector<std::uint32_t> values;
        for (std::size_t index = 0; index < countItems(list); ++index) {
            values.push_back(list.item(index).readWhole<std::uint32_t>());
        }

        return values;
    }

    // Names a part of the skeleton with the file it comes from, such as `The bone "arm" of "hero.skeleton2d"`.
    [[nodiscard]] std::string describe(const std::string& part) const {
        return part + " of \"" + file + "\"";
    }

    [[nodiscard]] std::size_t bone(const std::string& name, const std::string& where) const {
        const std::optional<std::size_t> found = data.findBone(name);
        if (!found) {
            throw std::invalid_argument(describe(where) + " names the unknown bone \"" + name + "\".");
        }

        return *found;
    }

    [[nodiscard]] std::size_t slot(const std::string& name, const std::string& where) const {
        const std::optional<std::size_t> found = data.findSlot(name);
        if (!found) {
            throw std::invalid_argument(describe(where) + " names the unknown slot \"" + name + "\".");
        }

        return *found;
    }

    [[nodiscard]] std::vector<std::size_t> readBoneList(const core::JsonReader& list, const std::string& where) const {
        std::vector<std::size_t> found;
        for (std::size_t index = 0; index < countItems(list); ++index) {
            found.push_back(bone(list.item(index).readText(), where));
        }

        return found;
    }

    void readBones(const core::JsonReader& list) {
        for (std::size_t index = 0; index < countItems(list); ++index) {
            const core::JsonReader entry = list.item(index).requireObject({"name", "parent", "x", "y", "rotation", "scaleX", "scaleY", "length"});
            const core::JsonReader named = entry.at("name");
            const std::string name = named.readText();
            if (name.empty() || data.findBone(name)) {
                named.fail("a name that is not empty and that no other bone has");
            }

            Bone parsed{
                .name = name,
                .position = {entry.readFloat("x", 0.0F), entry.readFloat("y", 0.0F)},
                .rotation = entry.readFloat("rotation", 0.0F) * kDegrees,
                .scale = {entry.readFloat("scaleX", 1.0F), entry.readFloat("scaleY", 1.0F)},
                .length = entry.readFloat("length", 0.0F),
            };

            if (const std::optional<core::JsonReader> parent = entry.find("parent")) {
                parsed.parent = bone(parent->readText(), "The bone \"" + name + "\"");
            } else if (!data.bones.empty()) {
                throw std::invalid_argument(describe("The bone \"" + name + "\"") + " needs a parent, since only the first bone is the root.");
            }

            data.bones.push_back(std::move(parsed));
        }
    }

    void readSlots(const core::JsonReader& list) {
        for (std::size_t index = 0; index < countItems(list); ++index) {
            const core::JsonReader entry = list.item(index).requireObject({"name", "bone", "attachment", "color", "blend"});
            const core::JsonReader named = entry.at("name");
            const std::string name = named.readText();
            if (name.empty() || data.findSlot(name)) {
                named.fail("a name that is not empty and that no other slot has");
            }

            Slot parsed{.name = name, .bone = bone(entry.at("bone").readText(), "The slot \"" + name + "\""), .attachment = entry.readText("attachment", "")};
            entry.readInto("color", parsed.color);
            if (const std::optional<core::JsonReader> blend = entry.find("blend")) {
                parsed.blend = blend->readName<graphics::BlendMode::Type>();
                if (graphics::BlendMode::readsBackdrop(parsed.blend)) {
                    throw std::invalid_argument(describe("The slot \"" + name + "\"") + " has the blend mode \"" + blend->readText() + "\", which mixes with what lies below and blends groups alone.");
                }
            }

            data.slots.push_back(std::move(parsed));
        }
    }

    void readSkins(const core::JsonReader& described) {
        for (const std::string& skinName : keysOf(described)) {
            const core::JsonReader slotsOfSkin = described.at(skinName);
            Skin skin{.name = skinName, .slots = std::vector<std::map<std::string, Attachment, std::less<>>>(data.slots.size())};
            for (const std::string& slotName : keysOf(slotsOfSkin)) {
                const std::size_t index = slot(slotName, "The skin \"" + skinName + "\"");
                const core::JsonReader attachments = slotsOfSkin.at(slotName);
                for (const std::string& name : keysOf(attachments)) {
                    skin.slots[index].emplace(name, readAttachment(name, attachments.at(name), "the attachment \"" + name + "\" of the slot \"" + slotName + "\""));
                }
            }

            data.skins.push_back(std::move(skin));
        }
    }

    // The default skin always exists, so a slot without skins shows nothing rather than fail, and every slot starts with an attachment that a skin has.
    void completeSkins() {
        if (!data.findSkin("default")) {
            data.skins.insert(data.skins.begin(), Skin{.name = "default", .slots = std::vector<std::map<std::string, Attachment, std::less<>>>(data.slots.size())});
        }

        for (const Slot& entry : data.slots) {
            const std::size_t index = static_cast<std::size_t>(&entry - data.slots.data());
            if (!entry.attachment.empty() && data.findAttachment(*data.findSkin("default"), index, entry.attachment) == nullptr && std::ranges::none_of(data.skins, [&](const Skin& skin) { return skin.slots[index].contains(entry.attachment); })) {
                throw std::invalid_argument(describe("The slot \"" + entry.name + "\"") + " starts with the attachment \"" + entry.attachment + "\", which no skin has.");
            }
        }
    }

    [[nodiscard]] Attachment readAttachment(const std::string& name, const core::JsonReader& entry, const std::string& where) const {
        entry.requireObject({"type", "frame", "x", "y", "rotation", "scaleX", "scaleY", "width", "height", "color", "uvs", "triangles", "vertices", "weights"});
        Attachment attachment{
            .name = name,
            .frame = entry.readText("frame", ""),
            .position = {entry.readFloat("x", 0.0F), entry.readFloat("y", 0.0F)},
            .rotation = entry.readFloat("rotation", 0.0F) * kDegrees,
            .scale = {entry.readFloat("scaleX", 1.0F), entry.readFloat("scaleY", 1.0F)},
            .size = {entry.readFloat("width", 0.0F), entry.readFloat("height", 0.0F)},
        };

        entry.readInto("type", attachment.kind);
        entry.readInto("color", attachment.color);
        if (attachment.kind == Attachment::Kind::Region || attachment.kind == Attachment::Kind::Mesh) {
            if (attachment.frame.empty()) {
                attachment.frame = name;
            }

            if (!data.atlas->hasFrame(attachment.frame)) {
                throw std::invalid_argument("The frame \"" + attachment.frame + "\" of " + describe(where) + " does not exist in the atlas of the skeleton.");
            }
        }

        if (attachment.kind == Attachment::Kind::BoundingBox) {
            if (const std::optional<core::JsonReader> vertices = entry.find("vertices")) {
                attachment.vertices = readPairs(*vertices);
            }
        }

        if (attachment.kind == Attachment::Kind::Mesh) {
            readMesh(attachment, entry, where);
        }

        return attachment;
    }

    // A mesh has its vertices in the space of its bone, or the weights of each vertex, the bones that move it with its place in the space of each.
    void readMesh(Attachment& attachment, const core::JsonReader& entry, const std::string& where) const {
        attachment.uvs = readPairs(entry.at("uvs"));
        attachment.triangles = readIndices(entry.at("triangles"));
        if (const std::optional<core::JsonReader> weights = entry.find("weights")) {
            attachment.influenceStarts.push_back(0);

            for (std::size_t vertex = 0; vertex < countItems(*weights); ++vertex) {
                const core::JsonReader influences = weights->item(vertex);
                for (std::size_t index = 0; index < countItems(influences); ++index) {
                    const core::JsonReader influence = influences.item(index).requireObject({"bone", "x", "y", "weight"});
                    attachment.influences.push_back({.bone = bone(influence.at("bone").readText(), "A weight of " + where), .position = {influence.readFloat("x", 0.0F), influence.readFloat("y", 0.0F)}, .weight = influence.readFloat("weight", 1.0F)});
                }

                attachment.influenceStarts.push_back(attachment.influences.size());
            }
        } else {
            attachment.vertices = readPairs(entry.at("vertices"));
        }

        const std::size_t count = attachment.getVertexCount();
        if (count < 3 || attachment.uvs.size() != count || attachment.triangles.empty() || attachment.triangles.size() % 3 != 0) {
            throw std::invalid_argument(describe("The mesh " + where.substr(4)) + " needs three vertices or more, one pair of texture coordinates for each and whole triangles.");
        }

        if (std::ranges::any_of(attachment.triangles, [count](std::uint32_t index) { return index >= count; })) {
            throw std::invalid_argument("A triangle of " + describe(where) + " refers to a vertex that does not exist.");
        }
    }

    void readIk(const core::JsonReader& list) {
        for (std::size_t index = 0; index < countItems(list); ++index) {
            const core::JsonReader entry = list.item(index).requireObject({"name", "bones", "target", "bendPositive", "mix"});
            const std::string name = entry.readText("name", "");
            const std::string where = "The inverse kinematics constraint \"" + name + "\"";
            IkConstraint constraint{.name = name, .target = bone(entry.at("target").readText(), where), .bendPositive = entry.readBool("bendPositive", true), .mix = entry.readFloat("mix", 1.0F)};
            if (const std::optional<core::JsonReader> members = entry.find("bones")) {
                constraint.bones = readBoneList(*members, where);
            }

            if (constraint.bones.empty() || constraint.bones.size() > 2 || (constraint.bones.size() == 2 && data.bones[constraint.bones[1]].parent != constraint.bones[0])) {
                throw std::invalid_argument(describe(where) + " bends one bone, or a bone and its child.");
            }

            data.ikConstraints.push_back(std::move(constraint));
        }
    }

    void readTransforms(const core::JsonReader& list) {
        for (std::size_t index = 0; index < countItems(list); ++index) {
            const core::JsonReader entry = list.item(index).requireObject({"name", "bones", "target", "rotateMix", "translateMix", "rotation", "x", "y"});
            const std::string name = entry.readText("name", "");
            const std::string where = "The transform constraint \"" + name + "\"";
            TransformConstraint constraint{
                .name = name,
                .target = bone(entry.at("target").readText(), where),
                .rotateMix = entry.readFloat("rotateMix", 1.0F),
                .translateMix = entry.readFloat("translateMix", 1.0F),
                .rotation = entry.readFloat("rotation", 0.0F) * kDegrees,
                .offset = {entry.readFloat("x", 0.0F), entry.readFloat("y", 0.0F)},
            };

            if (const std::optional<core::JsonReader> members = entry.find("bones")) {
                constraint.bones = readBoneList(*members, where);
            }

            data.transformConstraints.push_back(std::move(constraint));
        }
    }

    [[nodiscard]] static Clip2D::Curve readCurve(const core::JsonReader& key) {
        const std::optional<core::JsonReader> found = key.find("curve");
        if (!found) {
            return {};
        }

        if (found->isList()) {
            if (found->size() != 4) {
                found->fail(kCurveNeeds);
            }

            return {.interpolation = animation::Interpolation::Bezier, .bezier = {found->item(0).readFloat(), found->item(1).readFloat(), found->item(2).readFloat(), found->item(3).readFloat()}};
        }

        if (!found->getValue().is_string()) {
            found->fail(kCurveNeeds);
        }

        const std::string name = found->readText();
        if (name == "linear") {
            return {};
        }

        if (name == "step") {
            return {.interpolation = animation::Interpolation::Step};
        }

        const std::optional<math::Easing::Type> easing = math::Easing::parse(name);
        if (!easing) {
            found->fail(kCurveNeeds);
        }

        return {.easing = *easing};
    }

    // Reads keys in order of time, each with its time, its curve and the fields that its reader takes the values from.
    template <typename Values> [[nodiscard]] std::vector<Clip2D::Key> keys(const core::JsonReader& list, const std::string& where, std::initializer_list<std::string_view> fields, Values&& values) const {
        const std::size_t count = countItems(list);
        if (count == 0) {
            list.fail("a list of at least one key");
        }

        std::vector<std::string_view> known{"time", "curve"};
        known.insert(known.end(), fields);
        std::vector<Clip2D::Key> parsed;
        for (std::size_t index = 0; index < count; ++index) {
            const core::JsonReader entry = list.item(index).requireObject(known);
            Clip2D::Key key{.time = entry.readFloat("time", 0.0F), .curve = readCurve(entry)};
            values(entry, key.values);

            if (!parsed.empty() && key.time < parsed.back().time) {
                throw std::invalid_argument("The keys of " + describe(where) + " must follow each other in time.");
            }

            parsed.push_back(key);
        }

        return parsed;
    }

    static void readPairKey(const core::JsonReader& key, std::array<float, 4>& values, float fallback) {
        values[0] = key.readFloat("x", fallback);
        values[1] = key.readFloat("y", fallback);
    }

    static void readColorKey(const core::JsonReader& key, std::array<float, 4>& values) {
        math::Color value = math::Color::white();
        key.readInto("color", value);
        values = {value.r, value.g, value.b, value.a};
    }

    // A key of a track of a plugin holds one number or up to four in its `value`, and the numbers it leaves out are zero.
    static void readChannelKey(const core::JsonReader& key, std::array<float, 4>& values) {
        const std::optional<core::JsonReader> value = key.find("value");
        if (!value) {
            return;
        }

        if (!value->isList()) {
            values[0] = value->readFloat();
            return;
        }

        if (value->size() == 0 || value->size() > values.size()) {
            value->fail("a number or a list of one to four numbers");
        }

        for (std::size_t index = 0; index < value->size(); ++index) {
            values[index] = value->item(index).readFloat();
        }
    }

    static void readIkKey(const core::JsonReader& key, std::array<float, 4>& values) {
        values[0] = key.readFloat("mix", 1.0F);
        values[1] = key.readBool("bendPositive", true) ? 1.0F : 0.0F;
    }

    void readBoneTracks(Clip2D& clip, const core::JsonReader& described, const std::string& in) const {
        for (const std::string& boneName : keysOf(described)) {
            const std::size_t target = bone(boneName, "The clip \"" + clip.name + "\"");
            const core::JsonReader properties = described.at(boneName).requireObject({"rotate", "translate", "scale"});
            for (const std::string& property : keysOf(properties)) {
                const core::JsonReader list = properties.at(property);
                const std::string where = "the " + property + " of the bone \"" + boneName + "\"" + in;
                if (property == "rotate") {
                    clip.tracks.push_back({.property = Clip2D::Property::Rotate, .target = target, .keys = keys(list, where, {"value"}, [](const core::JsonReader& key, auto& values) { values[0] = key.readFloat("value", 0.0F) * kDegrees; })});
                } else {
                    const float fallback = property == "scale" ? 1.0F : 0.0F;
                    clip.tracks.push_back({.property = property == "scale" ? Clip2D::Property::Scale : Clip2D::Property::Translate, .target = target, .keys = keys(list, where, {"x", "y"}, [fallback](const core::JsonReader& key, auto& values) { readPairKey(key, values, fallback); })});
                }
            }
        }
    }

    void readSlotTracks(Clip2D& clip, const core::JsonReader& described, const std::string& in) const {
        for (const std::string& slotName : keysOf(described)) {
            const std::size_t target = slot(slotName, "The clip \"" + clip.name + "\"");
            const core::JsonReader properties = described.at(slotName).requireObject({"attachment", "color"});
            for (const std::string& property : keysOf(properties)) {
                const core::JsonReader list = properties.at(property);
                const std::string where = "the " + property + " of the slot \"" + slotName + "\"" + in;
                if (property == "color") {
                    clip.tracks.push_back({.property = Clip2D::Property::Color, .target = target, .keys = keys(list, where, {"color"}, [](const core::JsonReader& key, auto& values) { readColorKey(key, values); })});
                    continue;
                }

                Clip2D::Track track{.property = Clip2D::Property::Attachment, .target = target, .keys = keys(list, where, {"name"}, [](const core::JsonReader&, auto&) {})};
                for (std::size_t index = 0; index < track.keys.size(); ++index) {
                    track.names.push_back(list.item(index).readText("name", ""));
                }

                clip.tracks.push_back(std::move(track));
            }
        }
    }

    // The offsets that a deform gives a mesh, two for each vertex or weight. The skins that have the mesh share its deforms, so all of them have it with the same vertices.
    [[nodiscard]] std::size_t countOffsets(std::size_t target, const std::string& attachment, const std::string& where, const std::string& in) const {
        std::optional<std::size_t> count;
        for (const Skin& skin : data.skins) {
            const auto found = skin.slots[target].find(attachment);
            if (found == skin.slots[target].end()) {
                continue;
            }

            const Attachment& mesh = found->second;
            if (mesh.kind != Attachment::Kind::Mesh) {
                throw std::invalid_argument(describe("The deform" + in) + " names " + where + ", which is no mesh in the skin \"" + skin.name + "\".");
            }

            const std::size_t offsets = (mesh.isWeighted() ? mesh.influences.size() : mesh.vertices.size()) * 2;
            if (count.value_or(offsets) != offsets) {
                throw std::invalid_argument(describe("The deform" + in) + " names " + where + ", whose meshes in the skins of the skeleton have different numbers of vertices. Give the mesh the same vertices in every skin, or another name in one of them.");
            }

            count = offsets;
        }

        if (!count) {
            throw std::invalid_argument(describe("The deform" + in) + " names " + where + ", which no skin has.");
        }

        return *count;
    }

    void readDeformTracks(Clip2D& clip, const core::JsonReader& described, const std::string& in) const {
        for (const std::string& slotName : keysOf(described)) {
            const std::size_t target = slot(slotName, "The clip \"" + clip.name + "\"");
            const core::JsonReader attachments = described.at(slotName);
            for (const std::string& attachmentName : keysOf(attachments)) {
                const core::JsonReader list = attachments.at(attachmentName);
                const std::string where = "the deform of \"" + attachmentName + "\" of the slot \"" + slotName + "\"" + in;
                Clip2D::Track track{.property = Clip2D::Property::Deform, .target = target, .keys = keys(list, where, {"offsets"}, [](const core::JsonReader&, auto&) {}), .attachment = attachmentName};
                const std::size_t expected = countOffsets(target, attachmentName, "\"" + attachmentName + "\" of the slot \"" + slotName + "\"", in);
                for (std::size_t index = 0; index < track.keys.size(); ++index) {
                    track.offsets.push_back(readFloats(list.item(index).at("offsets")));

                    if (track.offsets.back().size() != expected) {
                        throw std::invalid_argument("Every key of " + describe(where) + " needs " + std::to_string(expected) + " offsets, two for each vertex or weight of the mesh.");
                    }
                }

                clip.tracks.push_back(std::move(track));
            }
        }
    }

    void readIkTracks(Clip2D& clip, const core::JsonReader& described, const std::string& in) const {
        for (const std::string& constraintName : keysOf(described)) {
            const std::optional<std::size_t> target = data.findIkConstraint(constraintName);
            if (!target) {
                throw std::invalid_argument(describe("The clip \"" + clip.name + "\"") + " names the unknown inverse kinematics constraint \"" + constraintName + "\".");
            }

            const std::string where = "the constraint \"" + constraintName + "\"" + in;
            clip.tracks.push_back({.property = Clip2D::Property::IkMix, .target = *target, .keys = keys(described.at(constraintName), where, {"mix", "bendPositive"}, [](const core::JsonReader& key, auto& values) { readIkKey(key, values); })});
        }
    }

    // The tracks of plugins key their targets by the name of the track, and each target becomes a channel of the skeleton the first time a clip names it.
    void readChannelTracks(Clip2D& clip, const core::JsonReader& described, const std::string& in) {
        for (const std::string& trackName : keysOf(described)) {
            const std::size_t dot = trackName.find('.');
            if (dot == std::string::npos || dot == 0 || dot + 1 == trackName.size()) {
                throw std::invalid_argument(describe("The clip \"" + clip.name + "\"") + " names the track \"" + trackName + "\", whose name needs the id of its plugin and a dot, such as \"effects.glow\".");
            }

            const core::JsonReader targets = described.at(trackName).requireObject();
            for (const std::string& targetName : keysOf(targets)) {
                const std::string where = "the target \"" + targetName + "\" of the track \"" + trackName + "\"" + in;
                std::optional<std::size_t> channel = data.findChannel(trackName, targetName);
                if (!channel) {
                    channel = data.channels.size();
                    data.channels.push_back({.track = trackName, .target = targetName});
                }

                clip.tracks.push_back({.property = Clip2D::Property::Channel, .target = *channel, .keys = keys(targets.at(targetName), where, {"value"}, [](const core::JsonReader& key, auto& values) { readChannelKey(key, values); })});
            }
        }
    }

    void readDrawOrder(Clip2D& clip, const core::JsonReader& list, const std::string& in) const {
        for (std::size_t index = 0; index < countItems(list); ++index) {
            const core::JsonReader key = list.item(index).requireObject({"time", "order"});
            Clip2D::DrawOrderKey order{.time = key.readFloat("time", 0.0F)};
            if (const std::optional<core::JsonReader> members = key.find("order")) {
                for (std::size_t member = 0; member < countItems(*members); ++member) {
                    order.order.push_back(slot(members->item(member).readText(), "A draw order key" + in));
                }
            }

            std::vector<bool> listed(data.slots.size());
            for (const std::size_t listedSlot : order.order) {
                listed[listedSlot] = true;
            }

            if (order.order.size() != data.slots.size() || std::ranges::find(listed, false) != listed.end()) {
                throw std::invalid_argument(describe("Every draw order key" + in) + " lists every slot once.");
            }

            if (!clip.drawOrder.empty() && order.time < clip.drawOrder.back().time) {
                throw std::invalid_argument(describe("The draw order keys" + in) + " must follow each other in time.");
            }

            clip.drawOrder.push_back(std::move(order));
        }
    }

    void readEvents(Clip2D& clip, const core::JsonReader& list) {
        for (std::size_t index = 0; index < countItems(list); ++index) {
            const core::JsonReader key = list.item(index).requireObject({"time", "name", "data"});
            const core::JsonReader named = key.at("name");
            animation::Event event{.time = key.readFloat("time", 0.0F), .name = named.readText()};
            if (const std::optional<core::JsonReader> payload = key.find("data")) {
                event.data = payload->getValue();
            }

            if (event.name.empty()) {
                named.fail("a name that is not empty");
            }

            if (std::ranges::find(data.events, event.name) == data.events.end()) {
                data.events.push_back(event.name);
            }

            clip.events.push_back(std::move(event));
        }

        // Events of one moment fire in the order the file lists them.
        std::ranges::stable_sort(clip.events, {}, &animation::Event::time);
    }

    [[nodiscard]] Clip2D readClip(const std::string& name, const core::JsonReader& entry) {
        entry.requireObject({"bones", "slots", "deform", "ik", "tracks", "drawOrder", "events", "duration"});
        Clip2D clip{.name = name};
        const std::string in = " in the clip \"" + name + "\"";

        if (const std::optional<core::JsonReader> described = entry.find("bones")) {
            readBoneTracks(clip, *described, in);
        }

        if (const std::optional<core::JsonReader> described = entry.find("slots")) {
            readSlotTracks(clip, *described, in);
        }

        if (const std::optional<core::JsonReader> described = entry.find("deform")) {
            readDeformTracks(clip, *described, in);
        }

        if (const std::optional<core::JsonReader> described = entry.find("ik")) {
            readIkTracks(clip, *described, in);
        }

        if (const std::optional<core::JsonReader> described = entry.find("tracks")) {
            readChannelTracks(clip, *described, in);
        }

        if (const std::optional<core::JsonReader> list = entry.find("drawOrder")) {
            readDrawOrder(clip, *list, in);
        }

        if (const std::optional<core::JsonReader> list = entry.find("events")) {
            readEvents(clip, *list);
        }

        // A clip lasts its duration, or until its last key.
        float last = 0.0F;
        for (const Clip2D::Track& track : clip.tracks) {
            last = std::max(last, track.keys.back().time);
        }

        for (const Clip2D::DrawOrderKey& order : clip.drawOrder) {
            last = std::max(last, order.time);
        }

        for (const animation::Event& event : clip.events) {
            last = std::max(last, event.time);
        }

        const std::optional<core::JsonReader> duration = entry.find("duration");
        clip.duration = duration ? duration->readFloat(0.0F, std::numeric_limits<float>::max()) : last;
        return clip;
    }

    Skeleton2D& data;
    std::string file;
};

void Skeleton2D::describe(core::TypeBuilder<Skeleton2D>& type) {
    type.name("Skeleton2D");
}

Skeleton2D Skeleton2D::parse(const core::Json& document, std::string_view file, std::shared_ptr<const SpriteAtlas2D> frames) {
    if (!frames) {
        throw std::invalid_argument("The skeleton \"" + std::string(file) + "\" needs the atlas its attachments show.");
    }

    Skeleton2D data;
    data.atlas = std::move(frames);
    Reader(data, file).read(document);
    return data;
}

std::string Skeleton2D::atlasPath(const core::Json& document, std::string_view file) {
    return core::JsonReader(document, file).at("atlas").readText();
}

std::optional<std::size_t> Skeleton2D::findBone(std::string_view name) const noexcept {
    const auto found = std::ranges::find(bones, name, &Bone::name);
    return found != bones.end() ? std::optional(static_cast<std::size_t>(found - bones.begin())) : std::nullopt;
}

std::optional<std::size_t> Skeleton2D::findSlot(std::string_view name) const noexcept {
    const auto found = std::ranges::find(slots, name, &Slot::name);
    return found != slots.end() ? std::optional(static_cast<std::size_t>(found - slots.begin())) : std::nullopt;
}

std::optional<std::size_t> Skeleton2D::findSkin(std::string_view name) const noexcept {
    const auto found = std::ranges::find(skins, name, &Skin::name);
    return found != skins.end() ? std::optional(static_cast<std::size_t>(found - skins.begin())) : std::nullopt;
}

std::optional<std::size_t> Skeleton2D::findIkConstraint(std::string_view name) const noexcept {
    const auto found = std::ranges::find(ikConstraints, name, &IkConstraint::name);
    return found != ikConstraints.end() ? std::optional(static_cast<std::size_t>(found - ikConstraints.begin())) : std::nullopt;
}

std::optional<std::size_t> Skeleton2D::findChannel(std::string_view track, std::string_view target) const noexcept {
    const auto found = std::ranges::find_if(channels, [track, target](const Channel& channel) { return channel.track == track && channel.target == target; });
    return found != channels.end() ? std::optional(static_cast<std::size_t>(found - channels.begin())) : std::nullopt;
}

const Clip2D* Skeleton2D::findClip(std::string_view name) const noexcept {
    const auto found = std::ranges::find(clips, name, &Clip2D::name);
    return found != clips.end() ? &*found : nullptr;
}

const Skeleton2D::Attachment* Skeleton2D::findAttachment(std::size_t skin, std::size_t slot, std::string_view name) const noexcept {
    for (const std::optional<std::size_t> source : {std::optional(skin), findSkin("default")}) {
        if (!source) {
            continue;
        }

        const auto& attachments = skins[*source].slots[slot];
        if (const auto found = attachments.find(name); found != attachments.end()) {
            return &found->second;
        }
    }

    return nullptr;
}

} // namespace haylen::animation2d
