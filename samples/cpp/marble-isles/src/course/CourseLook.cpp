#include "course/CourseLook.hpp"

namespace marble {

using haylen::core::JsonReader;

CourseLook CourseLook::read(const JsonReader& reader) {
    const JsonReader sky = reader.at("sky");
    const JsonReader sun = reader.at("sun");
    const JsonReader ambient = reader.at("ambient");

    CourseLook look;
    look.sky = {.zenith = sky.at("zenith").readColor(), .horizon = sky.at("horizon").readColor(), .clouds = sky.at("clouds").readColor(), .shade = sky.at("shade").readColor(), .sun = sky.at("sun").readColor(), .stars = sky.at("stars").readFloat()};
    look.sun = {.color = sun.at("color").readColor(), .intensity = sun.at("intensity").readFloat(), .direction = sun.at("direction").readVec3().getNormalized()};
    look.ambient = {.sky = ambient.at("sky").readColor(), .ground = ambient.at("ground").readColor(), .intensity = ambient.at("intensity").readFloat()};
    look.ground = readGround(reader.at("ground"));

    if (const auto ice = reader.find("ice")) {
        look.ice = readGround(*ice);
    }

    return look;
}

CourseLook::Ground CourseLook::readGround(const JsonReader& reader) {
    return {
        .grass = reader.at("grass").readColor(),
        .lush = reader.at("lush").readColor(),
        .path = reader.at("path").readColor(),
        .edge = reader.at("edge").readColor(),
        .soil = reader.at("soil").readColor(),
        .clay = reader.at("clay").readColor(),
        .stone = reader.at("stone").readColor(),
    };
}

} // namespace marble
