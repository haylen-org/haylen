#include "math/Curve3DBinding.hpp"

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "haylen/core/EnumNames.hpp"
#include "haylen/lua/Binding.hpp"
#include "haylen/lua/ClassBuilder.hpp"
#include "haylen/lua/Options.hpp"
#include "haylen/lua/Stack.hpp"
#include "haylen/lua/TypeConverter.hpp"
#include "haylen/math/Math.hpp"

namespace haylen::lua::math {

// Creates a spline with `spline3d(points, {kind = 'catmullRom', closed = false})`, where a Catmull-Rom spline also takes `alpha` and `tension` and a NURBS spline `weights`, `knots` and `degree`.
int Curve3DBinding::newSpline(lua_State* L) {
    auto points = lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 1);
    haylen::math::Spline3D::Options options;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kSplineFields});
        fields.read("kind", options.kind);
        fields.read("closed", options.closed);
        fields.read("alpha", options.alpha);
        fields.read("tension", options.tension);
        fields.read("weights", options.weights);
        fields.read("knots", options.knots);
        fields.read("degree", options.degree);
    }

    lua::Userdata::emplace<haylen::math::Spline3D>(L, std::move(points), options);
    return 1;
}

// Creates the exact curve of an ellipse with `ellipse3d(center, xAxis, yAxis, {startAngle = 0, endAngle = 2 * pi})`.
int Curve3DBinding::newEllipse(lua_State* L) {
    const auto center = lua::Stack::read<haylen::math::Vec3>(L, 1);
    const auto xAxis = lua::Stack::read<haylen::math::Vec3>(L, 2);
    const auto yAxis = lua::Stack::read<haylen::math::Vec3>(L, 3);
    float startAngle = 0.0F;
    float endAngle = haylen::math::Math::kTau;
    if (!lua_isnoneornil(L, 4)) {
        luaL_checktype(L, 4, LUA_TTABLE);
        const lua::Options fields(L, 4, {kEllipseFields});
        fields.read("startAngle", startAngle);
        fields.read("endAngle", endAngle);
    }

    lua::Userdata::emplace<haylen::math::Spline3D>(L, haylen::math::Spline3D::ellipse(center, xAxis, yAxis, startAngle, endAngle));
    return 1;
}

int Curve3DBinding::newArc(lua_State* L) {
    const auto center = lua::Stack::read<haylen::math::Vec3>(L, 1);
    const auto start = lua::Stack::read<haylen::math::Vec3>(L, 2);
    const auto normal = lua::Stack::read<haylen::math::Vec3>(L, 3);
    lua::Userdata::emplace<haylen::math::Spline3D>(L, haylen::math::Spline3D::arc(center, start, normal, lua::Stack::read<float>(L, 4)));
    return 1;
}

int Curve3DBinding::newArcThrough(lua_State* L) {
    const auto start = lua::Stack::read<haylen::math::Vec3>(L, 1);
    const auto through = lua::Stack::read<haylen::math::Vec3>(L, 2);
    const auto end = lua::Stack::read<haylen::math::Vec3>(L, 3);
    lua::Userdata::emplace<haylen::math::Spline3D>(L, haylen::math::Spline3D::arcThrough(start, through, end));
    return 1;
}

// Creates a path with `curvePath3d(curves, {closed = false})` from a list of `Spline3D` values, which it copies.
int Curve3DBinding::newPath(lua_State* L) {
    luaL_checktype(L, 1, LUA_TTABLE);
    std::vector<haylen::math::Spline3D> curves;
    const auto count = static_cast<lua_Integer>(lua_rawlen(L, 1));
    for (lua_Integer index = 1; index <= count; ++index) {
        lua_rawgeti(L, 1, index);
        curves.push_back(lua::Userdata::check<haylen::math::Spline3D>(L, lua_gettop(L)));
        lua_pop(L, 1);
    }

    bool closed = false;
    if (!lua_isnoneornil(L, 2)) {
        luaL_checktype(L, 2, LUA_TTABLE);
        const lua::Options fields(L, 2, {kPathFields});
        fields.read("closed", closed);
    }

    lua::Userdata::emplace<haylen::math::CurvePath3D>(L, std::move(curves), closed);
    return 1;
}

// Creates a helix with `helix({radius = 1, endRadius = radius, pitch = 1, turns = 1})`.
int Curve3DBinding::newHelix(lua_State* L) {
    haylen::math::ParametricCurve3D::Helix helix;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kHelixFields});
        fields.read("radius", helix.radius);
        float endRadius = helix.radius;
        fields.read("endRadius", endRadius);
        helix.endRadius = endRadius;
        fields.read("pitch", helix.pitch);
        fields.read("turns", helix.turns);
    }

    lua::Userdata::emplace<haylen::math::ParametricCurve3D>(L, haylen::math::ParametricCurve3D::helix(helix));
    return 1;
}

// Creates a torus knot with `torusKnot({p = 2, q = 3, radius = 1, tubeRadius = 0.4})`.
int Curve3DBinding::newTorusKnot(lua_State* L) {
    haylen::math::ParametricCurve3D::TorusKnot knot;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kTorusKnotFields});
        fields.read("p", knot.p);
        fields.read("q", knot.q);
        fields.read("radius", knot.radius);
        fields.read("tubeRadius", knot.tubeRadius);
    }

    lua::Userdata::emplace<haylen::math::ParametricCurve3D>(L, haylen::math::ParametricCurve3D::torusKnot(knot));
    return 1;
}

// Creates a Lissajous curve with `lissajous3d({amplitude = {1, 1, 1}, frequency = {1, 2, 3}, phase = {0, 0, 0}})`.
int Curve3DBinding::newLissajous(lua_State* L) {
    haylen::math::ParametricCurve3D::Lissajous figure;
    if (!lua_isnoneornil(L, 1)) {
        luaL_checktype(L, 1, LUA_TTABLE);
        const lua::Options fields(L, 1, {kLissajousFields});
        fields.read("amplitude", figure.amplitude);
        fields.read("frequency", figure.frequency);
        fields.read("phase", figure.phase);
    }

    lua::Userdata::emplace<haylen::math::ParametricCurve3D>(L, haylen::math::ParametricCurve3D::lissajous(figure));
    return 1;
}

// Creates a surface with `nurbsSurface(points, {columns = n, weights, knotsU, knotsV, degreeU, degreeV})`, whose points go row after row.
int Curve3DBinding::newSurface(lua_State* L) {
    auto points = lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kSurfaceFields});
    haylen::math::NurbsSurface::Options options;
    fields.read("columns", options.columns);
    fields.read("weights", options.weights);
    fields.read("knotsU", options.knotsU);
    fields.read("knotsV", options.knotsV);
    fields.read("degreeU", options.degreeU);
    fields.read("degreeV", options.degreeV);
    lua::Userdata::emplace<haylen::math::NurbsSurface>(L, std::move(points), std::move(options));
    return 1;
}

// Creates a volume with `nurbsVolume(points, {columns = n, rows = m, weights, knotsU, knotsV, knotsW, degreeU, degreeV, degreeW})`, whose points go layer after layer and row after row.
int Curve3DBinding::newVolume(lua_State* L) {
    auto points = lua::Stack::read<std::vector<haylen::math::Vec3>>(L, 1);
    luaL_checktype(L, 2, LUA_TTABLE);
    const lua::Options fields(L, 2, {kVolumeFields});
    haylen::math::NurbsVolume::Options options;
    fields.read("columns", options.columns);
    fields.read("rows", options.rows);
    fields.read("weights", options.weights);
    fields.read("knotsU", options.knotsU);
    fields.read("knotsV", options.knotsV);
    fields.read("knotsW", options.knotsW);
    fields.read("degreeU", options.degreeU);
    fields.read("degreeV", options.degreeV);
    fields.read("degreeW", options.degreeW);
    lua::Userdata::emplace<haylen::math::NurbsVolume>(L, std::move(points), std::move(options));
    return 1;
}

int Curve3DBinding::splinePoint(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getPoint(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::splineDerivatives(lua_State* L) {
    pushDerivatives(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getDerivatives(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::splineTangent(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getTangent(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::splinePointAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getPointAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::splineTangentAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getTangentAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::splineParameterAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getParameterAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::splineDistanceAtParameter(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getDistanceAtParameter(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::splineClosestPoint(lua_State* L) {
    pushClosest(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getClosestPoint(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int Curve3DBinding::splineSample(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).sample(lua::Stack::read<std::size_t>(L, 2)));
    return 1;
}

int Curve3DBinding::splineSampleEvenly(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).sampleEvenly(lua::Stack::read<std::size_t>(L, 2)));
    return 1;
}

int Curve3DBinding::splineSampleByDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).sampleByDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::splineFrames(lua_State* L) {
    const haylen::math::Spline3D& spline = lua::Userdata::check<haylen::math::Spline3D>(L, 1);
    const std::vector<haylen::math::CurveFrame3D> frames = spline.getFrames(lua::Stack::read<std::size_t>(L, 2), readUp(L, 3));
    pushFrames(L, frames);
    return 1;
}

int Curve3DBinding::splineLength(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getLength());
    return 1;
}

int Curve3DBinding::splineKind(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getKind());
    return 1;
}

int Curve3DBinding::splineClosed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).isClosed());
    return 1;
}

int Curve3DBinding::splinePoints(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getPoints());
    return 1;
}

int Curve3DBinding::splineSegmentCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getSegmentCount());
    return 1;
}

int Curve3DBinding::splineDegree(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getDegree());
    return 1;
}

int Curve3DBinding::splineAlpha(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getAlpha());
    return 1;
}

int Curve3DBinding::splineTension(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getTension());
    return 1;
}

int Curve3DBinding::splineWeights(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getWeights());
    return 1;
}

int Curve3DBinding::splineKnots(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::Spline3D>(L, 1).getKnots());
    return 1;
}

int Curve3DBinding::pathPoint(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).getPoint(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::pathTangent(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).getTangent(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::pathPointAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).getPointAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::pathTangentAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).getTangentAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::pathClosestPoint(lua_State* L) {
    pushClosest(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).getClosestPoint(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int Curve3DBinding::pathSampleEvenly(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).sampleEvenly(lua::Stack::read<std::size_t>(L, 2)));
    return 1;
}

int Curve3DBinding::pathSampleByDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).sampleByDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::pathFrames(lua_State* L) {
    const haylen::math::CurvePath3D& path = lua::Userdata::check<haylen::math::CurvePath3D>(L, 1);
    const std::vector<haylen::math::CurveFrame3D> frames = path.getFrames(lua::Stack::read<std::size_t>(L, 2), readUp(L, 3));
    pushFrames(L, frames);
    return 1;
}

int Curve3DBinding::pathLength(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).getLength());
    return 1;
}

int Curve3DBinding::pathClosed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).isClosed());
    return 1;
}

int Curve3DBinding::pathCurveCount(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).getCurves().size());
    return 1;
}

int Curve3DBinding::pathJoins(lua_State* L) {
    const std::vector<haylen::math::CurvePath3D::Continuity>& joins = lua::Userdata::check<haylen::math::CurvePath3D>(L, 1).getJoins();
    lua_createtable(L, static_cast<int>(joins.size()), 0);
    for (std::size_t index = 0; index < joins.size(); ++index) {
        const std::string_view name = haylen::core::EnumNames<haylen::math::CurvePath3D::Continuity>::name(joins[index]);
        lua_pushlstring(L, name.data(), name.size());
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }

    return 1;
}

int Curve3DBinding::curvePoint(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).getPoint(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::curveDerivatives(lua_State* L) {
    pushDerivatives(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).getDerivatives(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::curveTangent(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).getTangent(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::curvePointAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).getPointAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::curveTangentAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).getTangentAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::curveParameterAtDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).getParameterAtDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::curveDistanceAtParameter(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).getDistanceAtParameter(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::curveClosestPoint(lua_State* L) {
    pushClosest(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).getClosestPoint(lua::Stack::read<haylen::math::Vec3>(L, 2)));
    return 1;
}

int Curve3DBinding::curveSample(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).sample(lua::Stack::read<std::size_t>(L, 2)));
    return 1;
}

int Curve3DBinding::curveSampleEvenly(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).sampleEvenly(lua::Stack::read<std::size_t>(L, 2)));
    return 1;
}

int Curve3DBinding::curveSampleByDistance(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).sampleByDistance(lua::Stack::read<float>(L, 2)));
    return 1;
}

int Curve3DBinding::curveFrames(lua_State* L) {
    const haylen::math::ParametricCurve3D& curve = lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1);
    const std::vector<haylen::math::CurveFrame3D> frames = curve.getFrames(lua::Stack::read<std::size_t>(L, 2), readUp(L, 3));
    pushFrames(L, frames);
    return 1;
}

int Curve3DBinding::curveLength(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).getLength());
    return 1;
}

int Curve3DBinding::curveClosed(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::ParametricCurve3D>(L, 1).isClosed());
    return 1;
}

int Curve3DBinding::surfacePoint(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::NurbsSurface>(L, 1).getPoint(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

int Curve3DBinding::surfaceDerivatives(lua_State* L) {
    const haylen::math::NurbsSurface::Derivatives result = lua::Userdata::check<haylen::math::NurbsSurface>(L, 1).getDerivatives(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3));
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, result.point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, result.alongU);
    lua_setfield(L, -2, "alongU");
    lua::Stack::push(L, result.alongV);
    lua_setfield(L, -2, "alongV");
    return 1;
}

int Curve3DBinding::surfaceNormal(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::NurbsSurface>(L, 1).getNormal(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3)));
    return 1;
}

int Curve3DBinding::surfaceColumns(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::NurbsSurface>(L, 1).getColumns());
    return 1;
}

int Curve3DBinding::surfaceRows(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::NurbsSurface>(L, 1).getRows());
    return 1;
}

int Curve3DBinding::volumePoint(lua_State* L) {
    const haylen::math::NurbsVolume& volume = lua::Userdata::check<haylen::math::NurbsVolume>(L, 1);
    lua::Stack::push(L, volume.getPoint(lua::Stack::read<float>(L, 2), lua::Stack::read<float>(L, 3), lua::Stack::read<float>(L, 4)));
    return 1;
}

int Curve3DBinding::volumeColumns(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::NurbsVolume>(L, 1).getColumns());
    return 1;
}

int Curve3DBinding::volumeRows(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::NurbsVolume>(L, 1).getRows());
    return 1;
}

int Curve3DBinding::volumeLayers(lua_State* L) {
    lua::Stack::push(L, lua::Userdata::check<haylen::math::NurbsVolume>(L, 1).getLayers());
    return 1;
}

void Curve3DBinding::pushDerivatives(lua_State* L, const haylen::math::Spline3D::Derivatives& derivatives) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, derivatives.point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, derivatives.first);
    lua_setfield(L, -2, "first");
    lua::Stack::push(L, derivatives.second);
    lua_setfield(L, -2, "second");
}

void Curve3DBinding::pushClosest(lua_State* L, const haylen::math::Spline3D::ClosestPoint& closest) {
    lua_createtable(L, 0, 3);
    lua::Stack::push(L, closest.t);
    lua_setfield(L, -2, "t");
    lua::Stack::push(L, closest.point);
    lua_setfield(L, -2, "point");
    lua::Stack::push(L, closest.distance);
    lua_setfield(L, -2, "distance");
}

void Curve3DBinding::pushFrame(lua_State* L, const haylen::math::CurveFrame3D& frame) {
    lua_createtable(L, 0, 4);
    lua::Stack::push(L, frame.position);
    lua_setfield(L, -2, "position");
    lua::Stack::push(L, frame.tangent);
    lua_setfield(L, -2, "tangent");
    lua::Stack::push(L, frame.normal);
    lua_setfield(L, -2, "normal");
    lua::Stack::push(L, frame.binormal);
    lua_setfield(L, -2, "binormal");
}

// Pushes the frames as a list of such tables.
void Curve3DBinding::pushFrames(lua_State* L, std::span<const haylen::math::CurveFrame3D> frames) {
    lua_createtable(L, static_cast<int>(frames.size()), 0);
    for (std::size_t index = 0; index < frames.size(); ++index) {
        pushFrame(L, frames[index]);
        lua_rawseti(L, -2, static_cast<lua_Integer>(index + 1));
    }
}

// Reads `{up = vector}`, the up of the world when it is left out.
haylen::math::Vec3 Curve3DBinding::readUp(lua_State* L, int index) {
    haylen::math::Vec3 up = haylen::math::Vec3::up();
    if (!lua_isnoneornil(L, index)) {
        luaL_checktype(L, index, LUA_TTABLE);
        const lua::Options fields(L, index, {kFrameFields});
        fields.read("up", up);
    }

    return up;
}

void Curve3DBinding::install(lua_State* L) {
    lua::ClassBuilder<haylen::math::Spline3D>(L).function("point", &lua::Binding::native<&splinePoint>).function("derivatives", &lua::Binding::native<&splineDerivatives>).function("tangent", &lua::Binding::native<&splineTangent>).function("pointAtDistance", &lua::Binding::native<&splinePointAtDistance>).function("tangentAtDistance", &lua::Binding::native<&splineTangentAtDistance>).function("parameterAtDistance", &lua::Binding::native<&splineParameterAtDistance>).function("distanceAtParameter", &lua::Binding::native<&splineDistanceAtParameter>).function("closestPoint", &lua::Binding::native<&splineClosestPoint>).function("sample", &lua::Binding::native<&splineSample>).function("sampleEvenly", &lua::Binding::native<&splineSampleEvenly>).function("sampleByDistance", &lua::Binding::native<&splineSampleByDistance>).function("frames", &lua::Binding::native<&splineFrames>).method<&haylen::math::Spline3D::shiftOrigin>("shiftOrigin").property("length", &lua::Binding::native<&splineLength>).property("kind", &lua::Binding::native<&splineKind>).property("closed", &lua::Binding::native<&splineClosed>).property("points", &lua::Binding::native<&splinePoints>).property("segmentCount", &lua::Binding::native<&splineSegmentCount>).property("degree", &lua::Binding::native<&splineDegree>).property("alpha", &lua::Binding::native<&splineAlpha>).property("tension", &lua::Binding::native<&splineTension>).property("weights", &lua::Binding::native<&splineWeights>).property("knots", &lua::Binding::native<&splineKnots>).install();

    lua::ClassBuilder<haylen::math::CurvePath3D>(L).function("point", &lua::Binding::native<&pathPoint>).function("tangent", &lua::Binding::native<&pathTangent>).function("pointAtDistance", &lua::Binding::native<&pathPointAtDistance>).function("tangentAtDistance", &lua::Binding::native<&pathTangentAtDistance>).function("closestPoint", &lua::Binding::native<&pathClosestPoint>).function("sampleEvenly", &lua::Binding::native<&pathSampleEvenly>).function("sampleByDistance", &lua::Binding::native<&pathSampleByDistance>).function("frames", &lua::Binding::native<&pathFrames>).property("length", &lua::Binding::native<&pathLength>).property("closed", &lua::Binding::native<&pathClosed>).property("curveCount", &lua::Binding::native<&pathCurveCount>).property("joins", &lua::Binding::native<&pathJoins>).install();

    lua::ClassBuilder<haylen::math::ParametricCurve3D>(L).function("point", &lua::Binding::native<&curvePoint>).function("derivatives", &lua::Binding::native<&curveDerivatives>).function("tangent", &lua::Binding::native<&curveTangent>).function("pointAtDistance", &lua::Binding::native<&curvePointAtDistance>).function("tangentAtDistance", &lua::Binding::native<&curveTangentAtDistance>).function("parameterAtDistance", &lua::Binding::native<&curveParameterAtDistance>).function("distanceAtParameter", &lua::Binding::native<&curveDistanceAtParameter>).function("closestPoint", &lua::Binding::native<&curveClosestPoint>).function("sample", &lua::Binding::native<&curveSample>).function("sampleEvenly", &lua::Binding::native<&curveSampleEvenly>).function("sampleByDistance", &lua::Binding::native<&curveSampleByDistance>).function("frames", &lua::Binding::native<&curveFrames>).property("length", &lua::Binding::native<&curveLength>).property("closed", &lua::Binding::native<&curveClosed>).install();

    lua::ClassBuilder<haylen::math::NurbsSurface>(L).function("point", &lua::Binding::native<&surfacePoint>).function("derivatives", &lua::Binding::native<&surfaceDerivatives>).function("normal", &lua::Binding::native<&surfaceNormal>).property("columns", &lua::Binding::native<&surfaceColumns>).property("rows", &lua::Binding::native<&surfaceRows>).install();

    lua::ClassBuilder<haylen::math::NurbsVolume>(L).function("point", &lua::Binding::native<&volumePoint>).property("columns", &lua::Binding::native<&volumeColumns>).property("rows", &lua::Binding::native<&volumeRows>).property("layers", &lua::Binding::native<&volumeLayers>).install();
}

void Curve3DBinding::addFunctions(lua_State* L) {
    const auto functions = std::to_array<luaL_Reg>({
        {"spline3d", &lua::Binding::native<&newSpline>},
        {"ellipse3d", &lua::Binding::native<&newEllipse>},
        {"arc3d", &lua::Binding::native<&newArc>},
        {"arcThrough3d", &lua::Binding::native<&newArcThrough>},
        {"curvePath3d", &lua::Binding::native<&newPath>},
        {"helix", &lua::Binding::native<&newHelix>},
        {"torusKnot", &lua::Binding::native<&newTorusKnot>},
        {"lissajous3d", &lua::Binding::native<&newLissajous>},
        {"nurbsSurface", &lua::Binding::native<&newSurface>},
        {"nurbsVolume", &lua::Binding::native<&newVolume>},
        {nullptr, nullptr},
    });
    luaL_setfuncs(L, functions.data(), 0);
}

} // namespace haylen::lua::math
