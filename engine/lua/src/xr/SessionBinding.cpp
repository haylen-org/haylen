#include "xr/SessionBinding.hpp"

#include <lua.hpp>

#include <cstddef>
#include <cstdint>
#include <memory>
#include <optional>
#include <span>
#include <string>
#include <string_view>
#include <vector>

#include "graphics/ExternalTextureBinding.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/lua/Userdata.hpp"
#include "haylen/math/Vec2.hpp"
#include "haylen/math/Vec3.hpp"
#include "runtime/Owners.hpp"
#include "xr/AnchorBinding.hpp"
#include "xr/HitTestBinding.hpp"
#include "xr/LayerBinding.hpp"

namespace haylen::lua::xr {

void SessionBinding::pushPose(lua_State* L, const haylen::xr::Session::Pose& pose) {
    lua::Stack::push(L, pose.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, pose.orientation);
    lua_setfield(L, -2, "orientation");
}

void SessionBinding::pushLocation(lua_State* L, const haylen::xr::Session::Location& location) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, location.tracked);
    lua_setfield(L, -2, "tracked");
    pushPose(L, location.pose);
}

int SessionBinding::mode(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::Mode>::name(lua::Userdata::check<haylen::xr::Session>(L, 1).getMode()));
    return 1;
}

int SessionBinding::space(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::Space>::name(lua::Userdata::check<haylen::xr::Session>(L, 1).getSpace()));
    return 1;
}

int SessionBinding::state(lua_State* L) {
    lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::State>::name(lua::Userdata::check<haylen::xr::Session>(L, 1).getState()));
    return 1;
}

int SessionBinding::runtime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).getRuntime());
    return 1;
}

int SessionBinding::running(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).isRunning());
    return 1;
}

int SessionBinding::displayTime(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).getDisplayTime());
    return 1;
}

int SessionBinding::shown(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).isShown());
    return 1;
}

// Each view is `{position, orientation, fov = {left, right, top, bottom}, width, height, scale}`, with the angles of the field of view in radians from the direction the view looks along.
int SessionBinding::views(lua_State* L) {
    const std::span<const haylen::xr::Session::View> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getViews();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const haylen::xr::Session::View& view = all[index];
        lua_createtable(L, 0, 6);
        pushPose(L, view.pose);
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, view.fov.x);
        lua_setfield(L, -2, "left");
        lua::Stack::push(L, view.fov.y);
        lua_setfield(L, -2, "right");
        lua::Stack::push(L, view.fov.z);
        lua_setfield(L, -2, "top");
        lua::Stack::push(L, view.fov.w);
        lua_setfield(L, -2, "bottom");
        lua_setfield(L, -2, "fov");
        lua::Stack::push(L, view.width);
        lua_setfield(L, -2, "width");
        lua::Stack::push(L, view.height);
        lua_setfield(L, -2, "height");
        lua::Stack::push(L, view.scale);
        lua_setfield(L, -2, "scale");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int SessionBinding::frameRate(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).getFrameRate());
    return 1;
}

int SessionBinding::frameRates(lua_State* L) {
    const std::vector<float> rates = lua::Userdata::check<haylen::xr::Session>(L, 1).getFrameRates();
    lua::Stack::push(L, rates);
    return 1;
}

// Answers `{tracked, position, orientation}` of the space in the space of the session.
int SessionBinding::locate(lua_State* L) {
    const haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 1);
    const auto target = lua::Stack::read<haylen::xr::Session::Space>(L, 2);
    pushLocation(L, session.locate(target));
    return 1;
}

// Answers `{position, orientation}` of the head in the space of the session, or nil before the first frame.
int SessionBinding::viewer(lua_State* L) {
    const std::optional<haylen::xr::Session::Pose> pose = lua::Userdata::check<haylen::xr::Session>(L, 1).getViewerPose();
    if (!pose) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 2);
    pushPose(L, *pose);
    return 1;
}

// The bounds are a list of points on the floor of the space `stage`, each its `x` and its `z`.
int SessionBinding::bounds(lua_State* L) {
    const std::span<const haylen::math::Vec2> points = lua::Userdata::check<haylen::xr::Session>(L, 1).getBounds();
    lua_createtable(L, static_cast<int>(points.size()), 0);
    for (std::size_t index = 0; index < points.size(); ++index) {
        lua::Stack::push(L, points[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int SessionBinding::boundsDistance(lua_State* L) {
    const haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 1);
    lua::Stack::push(L, session.getBoundsDistance(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

// Each source is `{id, device, handedness, targetRayMode, hand, profile, aim, grip}`, where `aim` and `grip` are `{tracked, position, orientation}` and a source that nobody holds has no `grip`, while its buttons, triggers, sticks and touches reach the action map through its input device.
int SessionBinding::inputSources(lua_State* L) {
    const std::span<const haylen::xr::Session::InputSource> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getInputSources();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const haylen::xr::Session::InputSource& source = all[index];
        lua_createtable(L, 0, 8);
        lua::Stack::push(L, source.state.id);
        lua_setfield(L, -2, "id");
        if (source.device != 0) {
            lua::Stack::push(L, source.device);
            lua_setfield(L, -2, "device");
        }

        lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::Handedness>::name(source.state.handedness));
        lua_setfield(L, -2, "handedness");
        lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::TargetRayMode>::name(source.state.targetRayMode));
        lua_setfield(L, -2, "targetRayMode");
        lua::Stack::push(L, source.state.hand);
        lua_setfield(L, -2, "hand");
        lua::Stack::push(L, source.profile);
        lua_setfield(L, -2, "profile");
        pushLocation(L, source.state.aim);
        lua_setfield(L, -2, "aim");
        if (source.state.hasGrip) {
            pushLocation(L, source.state.grip);
            lua_setfield(L, -2, "grip");
        }

        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// The extensions are a list of names of extensions of glTF.
int SessionBinding::requestModels(lua_State* L) {
    const std::vector<std::string> names = lua::Stack::read<std::vector<std::string>>(L, 2);
    const std::vector<std::string_view> extensions(names.begin(), names.end());
    lua::Userdata::check<haylen::xr::Session>(L, 1).requestModels(extensions);
    return 0;
}

// Each model is `{id, handedness, location, nodes}`, where `location` is `{tracked, position, orientation}` and each node that moves is `{name, visible, position, orientation}`.
int SessionBinding::models(lua_State* L) {
    const std::span<const haylen::xr::Session::Model> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getModels();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const haylen::xr::Session::Model& model = all[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, model.state.id);
        lua_setfield(L, -2, "id");
        lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Session::Handedness>::name(model.state.handedness));
        lua_setfield(L, -2, "handedness");
        pushLocation(L, model.state.location);
        lua_setfield(L, -2, "location");
        lua_createtable(L, static_cast<int>(model.nodes.size()), 0);
        for (std::size_t node = 0; node < model.nodes.size(); ++node) {
            lua_createtable(L, 0, 4);
            lua::Stack::push(L, model.nodeNames[node]);
            lua_setfield(L, -2, "name");
            lua::Stack::push(L, model.nodes[node].visible);
            lua_setfield(L, -2, "visible");
            pushPose(L, model.nodes[node].pose);
            lua_rawseti(L, -2, static_cast<lua_Integer>(node + 1));
        }

        lua_setfield(L, -2, "nodes");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// The file is a string of the bytes of a binary file of glTF, which `graphics3d.newModelAsync` loads.
int SessionBinding::readModelData(lua_State* L) {
    const std::vector<std::uint8_t> data = lua::Userdata::check<haylen::xr::Session>(L, 1).readModelData(lua::Stack::read<std::uint64_t>(L, 2));
    lua_pushlstring(L, reinterpret_cast<const char*>(data.data()), data.size());
    return 1;
}

int SessionBinding::requestFrameRate(lua_State* L) {
    lua::Userdata::check<haylen::xr::Session>(L, 1).requestFrameRate(lua::Stack::read<float>(L, 2));
    return 0;
}

int SessionBinding::requestViewScale(lua_State* L) {
    lua::Userdata::check<haylen::xr::Session>(L, 1).requestViewScale(lua::Stack::read<float>(L, 2));
    return 0;
}

int SessionBinding::foveation(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).getFoveation());
    return 1;
}

int SessionBinding::setFoveation(lua_State* L) {
    lua::Userdata::check<haylen::xr::Session>(L, 1).setFoveation(lua::Stack::read<float>(L, 3));
    return 0;
}

// Answers `{frames, missedFrames, frameSeconds}` of the frames since the session began.
int SessionBinding::stats(lua_State* L) {
    const haylen::xr::Session::FrameStats& stats = lua::Userdata::check<haylen::xr::Session>(L, 1).getFrameStats();
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, static_cast<lua_Integer>(stats.frames));
    lua_setfield(L, -2, "frames");
    lua::Stack::push(L, static_cast<lua_Integer>(stats.missedFrames));
    lua_setfield(L, -2, "missedFrames");
    lua::Stack::push(L, stats.frameSeconds);
    lua_setfield(L, -2, "frameSeconds");
    return 1;
}

// The layer belongs to the owner of the options, or to the default owner, and ends with it.
int SessionBinding::addLayer(lua_State* L) {
    haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {LayerBinding::kShapeOptions, kOwnerOptions});
    haylen::xr::Layer::Shape shape = haylen::xr::Layer::getDefaultShape(haylen::xr::Layer::Kind::Quad, session.getSpace());
    if (fields) {
        shape = LayerBinding::readShape(*fields, session.getSpace());
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    lua::Userdata::emplace<haylen::xr::Layer>(L, session.addLayer(shape, lifetime));
    lua::Owners::hold(L, owner);
    return 1;
}

int SessionBinding::layers(lua_State* L) {
    const std::span<const std::shared_ptr<haylen::xr::Layer>> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getLayers();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua::Userdata::emplace<haylen::xr::Layer>(L, all[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int SessionBinding::features(lua_State* L) {
    const std::vector<std::string> names = lua::Userdata::check<haylen::xr::Session>(L, 1).getFeatures();
    lua::Stack::push(L, names);
    return 1;
}

int SessionBinding::blendModes(lua_State* L) {
    const std::vector<haylen::xr::Session::BlendMode> modes = lua::Userdata::check<haylen::xr::Session>(L, 1).getBlendModes();
    lua::Stack::push(L, modes);
    return 1;
}

int SessionBinding::blendMode(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::xr::Session>(L, 1).getBlendMode());
    return 1;
}

int SessionBinding::setBlendMode(lua_State* L) {
    lua::Userdata::check<haylen::xr::Session>(L, 1).setBlendMode(lua::Stack::read<haylen::xr::Session::BlendMode>(L, 3));
    return 0;
}

// A hand is `{handedness, tracked, pinch, aim, joints}`, where `aim` is `{tracked, position, orientation}` and `joints` holds each joint of the hand skeleton by its name as `{tracked, position, orientation, radius}`.
void SessionBinding::pushHand(lua_State* L, const haylen::xr::Hand& hand) {
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, hand.handedness);
    lua_setfield(L, -2, "handedness");
    lua::Stack::push(L, hand.tracked);
    lua_setfield(L, -2, "tracked");
    lua::Stack::push(L, hand.pinch);
    lua_setfield(L, -2, "pinch");
    pushLocation(L, hand.aim);
    lua_setfield(L, -2, "aim");

    lua_createtable(L, 0, static_cast<int>(haylen::xr::Hand::kJoints));
    for (std::size_t index = 0; index < haylen::xr::Hand::kJoints; ++index) {
        const haylen::xr::TrackingClient::Joint& joint = hand.joints[index];
        lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Hand::Joint>::name(static_cast<haylen::xr::Hand::Joint>(index)));
        pushLocation(L, joint.location);
        lua::Stack::push(L, joint.radius);
        lua_setfield(L, -2, "radius");
        lua_rawset(L, -3);
    }

    lua_setfield(L, -2, "joints");
}

// The body is `{tracked, joints}`, where `joints` holds each joint by its name as `{tracked, position, orientation, confidence}`.
int SessionBinding::body(lua_State* L) {
    const haylen::xr::Body& followed = lua::Userdata::check<haylen::xr::Session>(L, 1).getBody();
    lua_createtable(L, 0, 2);
    lua::Stack::push(L, followed.tracked);
    lua_setfield(L, -2, "tracked");

    lua_createtable(L, 0, static_cast<int>(haylen::xr::Body::kJoints));
    for (std::size_t index = 0; index < haylen::xr::Body::kJoints; ++index) {
        const haylen::xr::TrackingClient::BodyJoint& joint = followed.joints[index];
        lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Body::Joint>::name(static_cast<haylen::xr::Body::Joint>(index)));
        pushLocation(L, joint.location);
        lua::Stack::push(L, joint.confidence);
        lua_setfield(L, -2, "confidence");
        lua_rawset(L, -3);
    }

    lua_setfield(L, -2, "joints");
    return 1;
}

// The face is `{tracked, location, upperConfidence, lowerConfidence, expressions}`, where `location` is `{tracked, position, orientation}` and `expressions` holds the weight of each expression by its name.
int SessionBinding::face(lua_State* L) {
    const haylen::xr::Face& followed = lua::Userdata::check<haylen::xr::Session>(L, 1).getFace();
    lua_createtable(L, 0, 5);
    lua::Stack::push(L, followed.tracked);
    lua_setfield(L, -2, "tracked");
    pushLocation(L, followed.location);
    lua_setfield(L, -2, "location");
    lua::Stack::push(L, followed.upperConfidence);
    lua_setfield(L, -2, "upperConfidence");
    lua::Stack::push(L, followed.lowerConfidence);
    lua_setfield(L, -2, "lowerConfidence");

    lua_createtable(L, 0, static_cast<int>(haylen::xr::Face::kExpressions));
    for (std::size_t index = 0; index < haylen::xr::Face::kExpressions; ++index) {
        lua::Stack::push(L, haylen::core::EnumNames<haylen::xr::Face::Expression>::name(static_cast<haylen::xr::Face::Expression>(index)));
        lua::Stack::push(L, followed.weights[index]);
        lua_rawset(L, -3);
    }

    lua_setfield(L, -2, "expressions");
    return 1;
}

// Answers the left hand and then the right hand, each untracked while no runtime or extension follows it.
int SessionBinding::hands(lua_State* L) {
    const std::span<const haylen::xr::Hand> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getHands();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        pushHand(L, all[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Each plane is `{id, position, orientation, alignment, label, polygon}`, whose `polygon` is a list of `Vec2` in the `x` and `z` of its pose.
int SessionBinding::planes(lua_State* L) {
    const std::span<const haylen::xr::Plane> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getPlanes();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const haylen::xr::Plane& plane = all[index];
        lua_createtable(L, 0, 6);
        lua::Stack::push(L, plane.id);
        lua_setfield(L, -2, "id");
        pushPose(L, plane.pose);
        lua::Stack::push(L, plane.alignment);
        lua_setfield(L, -2, "alignment");
        lua::Stack::push(L, plane.label);
        lua_setfield(L, -2, "label");
        lua::Stack::push(L, plane.polygon);
        lua_setfield(L, -2, "polygon");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Each mesh is `{id, revision, position, orientation, label, positions, indices}`, whose `positions` hold three numbers for each vertex and whose `indices` count the vertices from 1, as the meshes of `haylen.graphics3d` take them.
int SessionBinding::sceneMeshes(lua_State* L) {
    const std::span<const haylen::xr::SceneMesh> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getSceneMeshes();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const haylen::xr::SceneMesh& mesh = all[index];
        lua_createtable(L, 0, 7);
        lua::Stack::push(L, mesh.id);
        lua_setfield(L, -2, "id");
        lua::Stack::push(L, mesh.revision);
        lua_setfield(L, -2, "revision");
        pushPose(L, mesh.pose);
        lua::Stack::push(L, mesh.label);
        lua_setfield(L, -2, "label");

        lua_createtable(L, static_cast<int>(mesh.vertices.size() * 3), 0);
        lua_Integer slot = 1;
        for (const haylen::math::Vec3& vertex : mesh.vertices) {
            lua_pushnumber(L, vertex.x);
            lua_rawseti(L, -2, slot++);
            lua_pushnumber(L, vertex.y);
            lua_rawseti(L, -2, slot++);
            lua_pushnumber(L, vertex.z);
            lua_rawseti(L, -2, slot++);
        }

        lua_setfield(L, -2, "positions");

        lua_createtable(L, static_cast<int>(mesh.indices.size()), 0);
        for (std::size_t corner = 0; corner < mesh.indices.size(); ++corner) {
            lua_pushinteger(L, static_cast<lua_Integer>(mesh.indices[corner]) + 1);
            lua_rawseti(L, -2, static_cast<lua_Integer>(corner + 1));
        }

        lua_setfield(L, -2, "indices");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int SessionBinding::anchors(lua_State* L) {
    const std::span<const std::shared_ptr<haylen::xr::Anchor>> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getAnchors();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua::Userdata::emplace<haylen::xr::Anchor>(L, all[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// The anchor belongs to the owner of the options, or to the default owner, and ends with it.
int SessionBinding::addAnchor(lua_State* L) {
    haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kAnchorOptions, kOwnerOptions});
    haylen::xr::Session::Pose pose{};
    if (fields) {
        fields->read("position", pose.position);
        fields->read("orientation", pose.orientation);
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    lua::Userdata::emplace<haylen::xr::Anchor>(L, session.addAnchor(pose, lifetime));
    lua::Owners::hold(L, owner);
    return 1;
}

int SessionBinding::hitTests(lua_State* L) {
    const std::span<const std::shared_ptr<haylen::xr::HitTest>> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getHitTests();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua::Userdata::emplace<haylen::xr::HitTest>(L, all[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// The ray starts at the head and looks ahead by default, as from the middle of the screen of a phone, and meets every kind of surface. The hit test belongs to the owner of the options, or to the default owner, and ends with it.
int SessionBinding::addHitTest(lua_State* L) {
    haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 1);
    const std::optional<lua::Options> fields = lua::Options::find(L, 2, {kHitTestOptions, kOwnerOptions});
    haylen::xr::HitTest::Options options{.space = haylen::xr::Session::Space::Viewer, .origin = {}, .direction = haylen::math::Vec3::forward(), .kinds = haylen::xr::Session::kHitKinds};
    if (fields) {
        fields->read("space", options.space);
        fields->read("origin", options.origin);
        fields->read("direction", options.direction);

        std::optional<std::vector<haylen::xr::HitTest::Kind>> kinds;
        fields->read("kinds", kinds);
        if (kinds) {
            options.kinds = 0;
            for (const haylen::xr::HitTest::Kind kind : *kinds) {
                options.kinds |= 1U << static_cast<std::uint32_t>(kind);
            }
        }
    }

    const int owner = lua::Owners::pushOwner(L, fields);
    const haylen::core::Lifetime lifetime = owner != 0 ? lua::Owners::getLifetime(L, owner) : haylen::core::Lifetime{};
    lua::Userdata::emplace<haylen::xr::HitTest>(L, session.addHitTest(options, lifetime));
    lua::Owners::hold(L, owner);
    return 1;
}

// Each camera is `{view, texture}`, whose view counts the views of `session.views` from 1 and whose texture shows the newest image.
int SessionBinding::cameras(lua_State* L) {
    const std::span<const haylen::xr::Session::Camera> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getCameras();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        lua_createtable(L, 0, 2);
        lua::Stack::push(L, all[index].view + 1);
        lua_setfield(L, -2, "view");
        lua::Userdata::emplace<haylen::graphics::ExternalTexture>(L, all[index].texture);
        lua_setfield(L, -2, "texture");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Each depth is `{view, width, height, revision}`, whose view counts the views of `session.views` from 1.
int SessionBinding::depths(lua_State* L) {
    const std::span<const haylen::xr::Session::Depth> all = lua::Userdata::check<haylen::xr::Session>(L, 1).getDepths();
    lua_createtable(L, static_cast<int>(all.size()), 0);
    for (std::size_t index = 0; index < all.size(); ++index) {
        const haylen::xr::Session::Depth& depth = all[index];
        lua_createtable(L, 0, 4);
        lua::Stack::push(L, depth.view + 1);
        lua_setfield(L, -2, "view");
        lua::Stack::push(L, depth.width);
        lua_setfield(L, -2, "width");
        lua::Stack::push(L, depth.height);
        lua_setfield(L, -2, "height");
        lua::Stack::push(L, depth.revision);
        lua_setfield(L, -2, "revision");
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

// Answers the distance in meters at a point of the viewport of a view, the first by default, 0 where the camera measured nothing, or nil for a view without depth.
int SessionBinding::depthAt(lua_State* L) {
    const haylen::xr::Session& session = lua::Userdata::check<haylen::xr::Session>(L, 1);
    const haylen::math::Vec2 point{static_cast<float>(luaL_checknumber(L, 2)), static_cast<float>(luaL_checknumber(L, 3))};
    const lua_Integer view = luaL_optinteger(L, 4, 1);
    for (const haylen::xr::Session::Depth& depth : session.getDepths()) {
        if (static_cast<lua_Integer>(depth.view) + 1 == view) {
            lua::Stack::push(L, depth.getDistance(point));
            return 1;
        }
    }

    lua_pushnil(L);
    return 1;
}

// Answers `{ambientIntensity, ambientColor, harmonics, mainIntensity, mainColor, mainDirection}`, whose `harmonics` are nine vectors or nil, or nil where the runtime estimates no light.
int SessionBinding::light(lua_State* L) {
    const std::optional<haylen::xr::Session::Light>& estimate = lua::Userdata::check<haylen::xr::Session>(L, 1).getLight();
    if (!estimate) {
        lua_pushnil(L);
        return 1;
    }

    lua_createtable(L, 0, 6);
    lua::Stack::push(L, estimate->ambientIntensity);
    lua_setfield(L, -2, "ambientIntensity");
    lua::Stack::push(L, estimate->ambientColor);
    lua_setfield(L, -2, "ambientColor");
    if (estimate->harmonics) {
        lua_createtable(L, static_cast<int>(estimate->harmonics->size()), 0);
        for (std::size_t index = 0; index < estimate->harmonics->size(); ++index) {
            lua::Stack::push(L, (*estimate->harmonics)[index]);
            lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
        }

        lua_setfield(L, -2, "harmonics");
    }

    lua::Stack::push(L, estimate->mainIntensity);
    lua_setfield(L, -2, "mainIntensity");
    lua::Stack::push(L, estimate->mainColor);
    lua_setfield(L, -2, "mainColor");
    lua::Stack::push(L, estimate->mainDirection);
    lua_setfield(L, -2, "mainDirection");
    return 1;
}

int SessionBinding::close(lua_State* L) {
    lua::Userdata::check<haylen::xr::Session>(L, 1).close();
    return 0;
}

void SessionBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::xr::Session>(L).property("mode", &lua::Binding::native<&mode>).property("space", &lua::Binding::native<&space>).property("state", &lua::Binding::native<&state>).property("runtime", &lua::Binding::native<&runtime>).property("running", &lua::Binding::native<&running>).property("displayTime", &lua::Binding::native<&displayTime>).property("shown", &lua::Binding::native<&shown>).property("views", &lua::Binding::native<&views>).property("frameRate", &lua::Binding::native<&frameRate>).property("frameRates", &lua::Binding::native<&frameRates>).property("layers", &lua::Binding::native<&layers>).property("inputSources", &lua::Binding::native<&inputSources>).property("models", &lua::Binding::native<&models>).property("viewer", &lua::Binding::native<&viewer>).property("bounds", &lua::Binding::native<&bounds>).property("foveation", &lua::Binding::native<&foveation>, &lua::Binding::native<&setFoveation>).property("features", &lua::Binding::native<&features>).property("blendModes", &lua::Binding::native<&blendModes>).property("blendMode", &lua::Binding::native<&blendMode>, &lua::Binding::native<&setBlendMode>).property("hands", &lua::Binding::native<&hands>).property("body", &lua::Binding::native<&body>).property("face", &lua::Binding::native<&face>).property("planes", &lua::Binding::native<&planes>).property("sceneMeshes", &lua::Binding::native<&sceneMeshes>).property("anchors", &lua::Binding::native<&anchors>).property("hitTests", &lua::Binding::native<&hitTests>).property("cameras", &lua::Binding::native<&cameras>).property("depths", &lua::Binding::native<&depths>).property("light", &lua::Binding::native<&light>).function("locate", &lua::Binding::native<&locate>).function("boundsDistance", &lua::Binding::native<&boundsDistance>).function("requestFrameRate", &lua::Binding::native<&requestFrameRate>).function("requestViewScale", &lua::Binding::native<&requestViewScale>).function("requestModels", &lua::Binding::native<&requestModels>).function("readModelData", &lua::Binding::native<&readModelData>).function("stats", &lua::Binding::native<&stats>).function("addLayer", &lua::Binding::native<&addLayer>).function("addAnchor", &lua::Binding::native<&addAnchor>).function("addHitTest", &lua::Binding::native<&addHitTest>).function("depthAt", &lua::Binding::native<&depthAt>).function("close", &lua::Binding::native<&close>).meta("__eq", &lua::Binding::native<&lua::Userdata::equal<haylen::xr::Session>>).install();
}

} // namespace haylen::lua::xr
