#include "course/CourseData.hpp"

#include <format>

#include "haylen/core/Json.hpp"
#include "haylen/math/Quat.hpp"

namespace marble {

using haylen::core::Json;
using haylen::core::JsonReader;
using haylen::math::Mat4;
using haylen::math::Quat;
using haylen::math::Vec3;

Mat4 CourseData::Place::getTransform() const {
    return Mat4::compose(position, Quat::fromAxisAngle(Vec3::up(), yaw), Vec3{scale, scale, scale});
}

Vec3 CourseData::Place::getForward() const {
    return Quat::fromAxisAngle(Vec3::up(), yaw).rotate(Vec3::forward());
}

CourseData CourseData::load(const haylen::io::Package& package, std::string_view name) {
    const std::string path = std::format("courses/{}.json", name);
    const Json document = JsonReader::parse(package.readAssetText(path), path);
    const JsonReader reader(document, path);

    const auto readPoint = [](const JsonReader& point) { return point.readVec3(); };

    CourseData data;
    data.name = name;
    data.par = reader.at("par").readFloat();
    data.start = readPlace(reader.at("start"));
    data.gate = readPlace(reader.at("gate"));
    const JsonReader area = reader.at("path");
    data.pathArea = {area.item(0).readFloat(), area.item(1).readFloat(), area.item(2).readFloat(), area.item(3).readFloat()};
    data.way = reader.at("way").readList<Vec3>(readPoint);
    data.coins = reader.at("coins").readList<Vec3>(readPoint);
    data.checkpoints = reader.at("checkpoints").readList<Place>(readPlace);
    data.decks = reader.at("decks").readList<Deck>(readDeck);
    data.bumpers = reader.at("bumpers").readList<Place>(readPlace);
    data.fans = reader.at("fans").readList<Fan>(readFan);
    data.look = CourseLook::read(reader.at("look"));

    const JsonReader props = reader.at("props");
    for (const auto& [kind, places] : props.getValue().items()) {
        data.props.emplace(kind, props.at(kind).readList<Mat4>(readProp));
    }

    return data;
}

CourseData::Place CourseData::readPlace(const JsonReader& reader) {
    return {.position = reader.at("position").readVec3(), .yaw = reader.at("yaw").readFloat(), .scale = reader.readFloat("scale", 1.0F)};
}

CourseData::Deck CourseData::readDeck(const JsonReader& reader) {
    return {.from = reader.at("from").readVec3(), .to = reader.at("to").readVec3(), .size = reader.at("size").readVec2(), .yaw = reader.at("yaw").readFloat(), .period = reader.at("period").readFloat()};
}

CourseData::Fan CourseData::readFan(const JsonReader& reader) {
    return {.place = readPlace(reader), .reach = reader.at("reach").readFloat(), .force = reader.at("force").readFloat()};
}

// A prop is five numbers: its position, its turn and its scale.
Mat4 CourseData::readProp(const JsonReader& reader) {
    const Vec3 position{reader.item(0).readFloat(), reader.item(1).readFloat(), reader.item(2).readFloat()};
    return Place{.position = position, .yaw = reader.item(3).readFloat(), .scale = reader.item(4).readFloat()}.getTransform();
}

} // namespace marble
