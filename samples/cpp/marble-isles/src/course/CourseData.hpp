#pragma once

#include <map>
#include <string>
#include <string_view>
#include <vector>

#include "course/CourseLook.hpp"
#include "haylen/core/JsonReader.hpp"
#include "haylen/math/Mat4.hpp"
#include "haylen/math/Rect2D.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"

namespace marble {

// What the file of a course holds, which `tools/write-courses.py` writes from the plan of the course.
struct CourseData {
    // A thing that stands on the course and faces along negative `z` turned by its yaw.
    struct Place {
        haylen::math::Vec3 position;
        float yaw = 0.0F;
        float scale = 1.0F;

        [[nodiscard]] haylen::math::Mat4 getTransform() const;
        [[nodiscard]] haylen::math::Vec3 getForward() const;
    };

    // A deck that moves over a gap and back in the seconds of its period.
    struct Deck {
        haylen::math::Vec3 from;
        haylen::math::Vec3 to;
        haylen::math::Vec2 size;
        float yaw = 0.0F;
        float period = 0.0F;
    };

    // A fan that blows as far as it reaches, with a force in meters per second squared.
    struct Fan {
        Place place;
        float reach = 0.0F;
        float force = 0.0F;
    };

    std::string name;
    float par = 0.0F;
    Place start;
    Place gate;
    // The corner of the picture of the path in the world, seen from above, and its size.
    haylen::math::Rect2D pathArea;
    std::vector<haylen::math::Vec3> way;
    std::vector<haylen::math::Vec3> coins;
    std::vector<Place> checkpoints;
    std::vector<Deck> decks;
    std::vector<Place> bumpers;
    std::vector<Fan> fans;
    CourseLook look;

    // The places of the plants and the buildings by the name of their model.
    std::map<std::string, std::vector<haylen::math::Mat4>> props;

    // Reads the text of a file of a course, whose name is that of the file.
    [[nodiscard]] static CourseData read(const std::string& text, const std::string& path);

  private:
    [[nodiscard]] static Place readPlace(const haylen::core::JsonReader& reader);
    [[nodiscard]] static Deck readDeck(const haylen::core::JsonReader& reader);
    [[nodiscard]] static Fan readFan(const haylen::core::JsonReader& reader);
    [[nodiscard]] static haylen::math::Mat4 readProp(const haylen::core::JsonReader& reader);
};

} // namespace marble
