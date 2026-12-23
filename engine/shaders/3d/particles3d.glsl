// The kernels of the particles of 3D that simulate on the GPU, which `particles3d::GpuEmitter3D` runs in the dispatches of the frame, step by step as the emitter updates, and which keep every particle in the order it was born, as the simulation on the CPU does. A step plans its dispatches, moves the particles, marks the ones that live and fires the sub-emitters of the hits, the lives and the deaths, scans the marks, compacts the particles that live into the other buffer of particles gives birth to the particles of the emission after them and samples the trails, and the births of a sub-emitter follow the step of its parent. A view then writes the particles as the copies of a batch, sorted for the viewer where their blending depends on the order, and the trails as the vertices of ribbons. The words of `particles3d_inputs` hold the settings of the emitter from the places that `particles3d_settings` names, and the words of `particles3d_state` hold the counts of the emitter, the sums of the scan, the particles that the emitter asks its sub-emitters to spawn and the lights that the CPU reads back. A move of the origin of the world shifts the particles that live in the world before anything else reads them.
@include haylen/particles.glsl
@include haylen/3d/particlekernel3d.glsl
@include haylen/3d/copies3d.glsl
@include haylen/3d/view3d.glsl

@block particles3d_params
// A step of an emitter: its clock in `step_update.y` after the seconds, where the emitter stands in the world with its scale and its turn, the same of the frame before, the gravity in the world with the damping, the turbulence, and the viewer that the copies sort for, in the space of the particles, with the seconds since the frame before. The words hold the seed of the step in their second place, the slot of the newest point in the rings of the trails and the length of the trails, then the words of its parent where the records of its births wait with their room and the pass of a dispatch that runs twice. Each request of the emission has the way it spawns along with the seconds of the step that its births spread over and the seconds after them, the velocity of the world it passes on with the share of the emission cycle, its tint and its count, and the third count is the copies that a view writes. A move of the origin takes its offset from the two places, the nearest floats of it and what they leave out. The distance field that the particles hit stands at its place, and the vector field that pushes them starts at its lowest corner, with what multiplies its vectors at the scale of the emitter, and spans its size with its grip, from a place in the world, with 1 after it, or in the space of the emitter, with 2, and with 0 when there is none. The view whose depth the particles hit has its eye in the world with how thick its surfaces count, 0 without a view, the axes of its camera, to the right, up and backwards, and the scales and offsets of its projection.
layout(binding=0) uniform particles3d_params {
    vec4 step_update;
    vec4 step_place;
    vec4 step_turn;
    vec4 before_place;
    vec4 before_turn;
    vec4 step_gravity;
    vec4 step_turbulence;
    vec4 step_viewer;
    ivec4 step_words;
    ivec4 birth_words;
    vec4 spawn_from[2];
    vec4 spawn_to[2];
    vec4 spawn_motion[2];
    vec4 spawn_tint[2];
    ivec4 spawn_words;
    vec4 field_place;
    vec4 vector_low;
    vec4 vector_size;
    vec4 vector_place;
    vec4 depth_eye;
    vec4 depth_axes[3];
    vec4 depth_projection;
    vec4 depth_offsets;
};

// The words of the step as unsigned words, since uniform blocks hold signed ones.
uvec4 step_counts() {
    return uvec4(step_words);
}

uvec4 step_births() {
    return uvec4(birth_words);
}

uvec4 spawn_counts() {
    return uvec4(spawn_words);
}
@end

@block particles3d_settings
@include_block particles_words

// The places of the settings of an emitter in the words of its inputs, which `GpuEmitter3D` writes in the same order. A list has its count at its place and its first word after it.
const int kFlags = 0;
const int kShape = 1;
const int kDirectionMode = 2;
const int kCollisionType = 3;
const int kCollisionResult = 4;
const int kFrameMode = 5;
const int kTintMode = 6;
const int kFacing = 7;
const int kDirection = 8;
const int kSpread = 11;
const int kLifetime = 12;
const int kSpeed = 14;
const int kStartSize = 16;
const int kEndSize = 18;
const int kEndSizeScale = 20;
const int kAspect = 22;
const int kRotation = 24;
const int kSpin = 26;
const int kRadial = 28;
const int kTangential = 30;
const int kCollisionY = 32;
const int kCollisionLow = 33;
const int kCollisionHigh = 36;
const int kBounce = 39;
const int kFriction = 40;
const int kLifeLoss = 41;
const int kSizeScale = 42;
const int kBoundsLow = 43;
const int kBoundsHigh = 46;
const int kStretch = 49;
const int kRotationStep = 50;
const int kFrameRate = 51;
const int kShapeSize = 52;
const int kShapeThickness = 55;
const int kShapeTurn = 56;
const int kAxis = 60;
const int kAttractors = 63;
const int kColors = 65;
const int kColorTimes = 67;
const int kFrames = 68;
const int kTints = 70;
const int kPlaces = 72;
const int kNoise = 74;
const int kSizeCurve = 75;
const int kSpeedCurve = 76;
const int kSpinCurve = 77;
const int kSubEmitters = 78;
const int kLights = 80;
const int kReports = 81;
const int kMaxParticles = 82;
const int kTrailWidths = 83;
const int kTrailColors = 85;

// The flags of the first word.
const uint kLocalSpace = 1u;
const uint kHasSpeedCurve = 2u;
const uint kHasSpinCurve = 4u;
const uint kLinearSize = 8u;
const uint kColorSteps = 16u;
const uint kHasBounds = 32u;
const uint kWrapBounds = 64u;
const uint kHasEndSizeScale = 128u;
const uint kNewestFirst = 256u;
const uint kShapeSurface = 512u;
const uint kHasAxis = 1024u;
const uint kDrawsMesh = 2048u;

// The words of the arguments.
const int kParticleGroups = 0;
const int kBirthGroups = 3;
const int kLiveGroups = 6;

// The shapes, the modes and the results, in the order of their enums.
const uint kShapeSphere = 1u;
const uint kShapeHemisphere = 2u;
const uint kShapeBox = 3u;
const uint kShapeCone = 4u;
const uint kShapeRing = 5u;
const uint kShapeMesh = 6u;
const uint kShapeMeshVolume = 7u;
const uint kShapeMeshEdge = 8u;
const uint kModeOutward = 1u;
const uint kModeInward = 2u;
const uint kModeTangent = 3u;
const uint kCollisionFloor = 1u;
const uint kCollisionBounds = 2u;
const uint kCollisionHeights = 4u;
const uint kCollisionField = 5u;
const uint kCollisionDepth = 6u;
const uint kResultBounce = 0u;
const uint kResultStick = 1u;
const uint kFacingVelocity = 1u;
const uint kFacingHorizontal = 2u;

// Hits slower than this only stop a particle against the surface, as on the CPU.
const float kRestingSpeed = 0.5;
const int kTriggerWords = 9;
const int kAttractorWords = 7;
const int kReportWords = 7;

// The words of the heights that the particles fall on: the samples along each side, the offset, the scale and whether samples are holes, then the heights and one bit for each sample.
const int kHeightHeader = 8;
const int kFieldHeader = 8;
@end

@block particles3d_reading
@include_block particles_reading
@include_block particles_life

vec3 setting_triple(int index) {
    return vec3(setting(index), setting(index + 1), setting(index + 2));
}

vec3 turn_by(vec4 turn, vec3 point) {
    return point + 2.0 * cross(turn.xyz, cross(turn.xyz, point) + turn.w * point);
}

vec3 turn_back(vec4 turn, vec3 point) {
    return turn_by(vec4(-turn.xyz, turn.w), point);
}

// The ways between the world, the space of the emitter and the space of the particles, as `EmitterPlace3D` names them.
vec3 emitter_center() {
    return has_flag(kLocalSpace) ? vec3(0.0) : step_place.xyz;
}

vec3 to_world(vec3 point) {
    return has_flag(kLocalSpace) ? step_place.xyz + turn_by(step_turn, point) : point;
}

vec3 to_world_direction(vec3 direction) {
    return has_flag(kLocalSpace) ? turn_by(step_turn, direction) : direction;
}

vec3 from_world(vec3 point) {
    return has_flag(kLocalSpace) ? turn_back(step_turn, point - step_place.xyz) : point;
}

vec3 from_world_direction(vec3 direction) {
    return has_flag(kLocalSpace) ? turn_back(step_turn, direction) : direction;
}

vec3 to_emitter(vec3 point) {
    return has_flag(kLocalSpace) ? point : turn_back(step_turn, point - step_place.xyz);
}

vec3 from_emitter(vec3 point) {
    return has_flag(kLocalSpace) ? point : step_place.xyz + turn_by(step_turn, point);
}

vec3 from_emitter_direction(vec3 direction) {
    return has_flag(kLocalSpace) ? direction : turn_by(step_turn, direction);
}

vec4 linear_color(vec4 color) {
    vec3 low = color.rgb / 12.92;
    vec3 high = pow(max((color.rgb + 0.055) / 1.055, vec3(0.0)), vec3(2.4));
    return vec4(mix(high, low, vec3(lessThanEqual(color.rgb, vec3(0.04045)))), color.a);
}

float life_of(Particle3D particle) {
    return min(particle.age / particle.lifetime, 1.0);
}

vec4 particle_color(Particle3D particle) {
    return color_at(life_of(particle)) * particle.tint;
}

float size_at(Particle3D particle, float life) {
    float eased = has_flag(kLinearSize) ? life : curve_at(kSizeCurve, life);
    return max(particle.start_size + (particle.end_size - particle.start_size) * eased, 0.0);
}

float contact_radius(Particle3D particle) {
    return size_at(particle, life_of(particle)) * 0.5 * setting(kSizeScale);
}

vec3 eased_velocity(Particle3D particle) {
    return particle.velocity * ease_down(kSpeedCurve, kHasSpeedCurve, life_of(particle));
}

// A value past the range of floats, which its bits tell even where a compiler assumes that no such value exists.
bool is_finite(vec3 value) {
    uvec3 exponent = floatBitsToUint(value) & uvec3(0x7F800000u);
    return exponent.x != 0x7F800000u && exponent.y != 0x7F800000u && exponent.z != 0x7F800000u;
}
@end

@block particles3d_noise
// The simplex noise of `math::Noise3D` over the permutation of its seed, which the inputs keep four bytes to a word.
const vec3 kGradients[12] = vec3[12](vec3(1.0, 1.0, 0.0), vec3(-1.0, 1.0, 0.0), vec3(1.0, -1.0, 0.0), vec3(-1.0, -1.0, 0.0), vec3(1.0, 0.0, 1.0), vec3(-1.0, 0.0, 1.0), vec3(1.0, 0.0, -1.0), vec3(-1.0, 0.0, -1.0), vec3(0.0, 1.0, 1.0), vec3(0.0, -1.0, 1.0), vec3(0.0, 1.0, -1.0), vec3(0.0, -1.0, -1.0));

uint noise_byte(int index) {
    uint word = setting_word(int(setting_word(kNoise)) + index / 4);
    return (word >> (uint(index % 4) * 8u)) & 255u;
}

int noise_cell(float floored) {
    return int(floored - 256.0 * trunc(floored / 256.0));
}

float noise_corner(ivec3 cell, vec3 offset) {
    float falloff = 0.6 - dot(offset, offset);
    if (falloff <= 0.0) {
        return 0.0;
    }

    uint corner_hash = noise_byte(int(noise_byte(int(noise_byte(cell.x & 255)) + (cell.y & 255))) + (cell.z & 255));
    float squared = falloff * falloff;
    return squared * squared * dot(kGradients[corner_hash % 12u], offset);
}

float simplex(vec3 point) {
    const float kSkew = 1.0 / 3.0;
    const float kUnskew = 1.0 / 6.0;
    vec3 floored = floor(point + (point.x + point.y + point.z) * kSkew);
    ivec3 cell = ivec3(noise_cell(floored.x), noise_cell(floored.y), noise_cell(floored.z));
    vec3 first = point - (floored - (floored.x + floored.y + floored.z) * kUnskew);

    // The order of the three offsets picks the tetrahedron of the cell that holds the point.
    ivec3 second_step;
    ivec3 third_step;
    if (first.x >= first.y) {
        if (first.y >= first.z) {
            second_step = ivec3(1, 0, 0);
            third_step = ivec3(1, 1, 0);
        } else if (first.x >= first.z) {
            second_step = ivec3(1, 0, 0);
            third_step = ivec3(1, 0, 1);
        } else {
            second_step = ivec3(0, 0, 1);
            third_step = ivec3(1, 0, 1);
        }
    } else if (first.y < first.z) {
        second_step = ivec3(0, 0, 1);
        third_step = ivec3(0, 1, 1);
    } else if (first.x < first.z) {
        second_step = ivec3(0, 1, 0);
        third_step = ivec3(0, 1, 1);
    } else {
        second_step = ivec3(0, 1, 0);
        third_step = ivec3(1, 1, 0);
    }

    vec3 second = first - vec3(second_step) + kUnskew;
    vec3 third = first - vec3(third_step) + 2.0 * kUnskew;
    vec3 fourth = first - 1.0 + 3.0 * kUnskew;
    float total = noise_corner(cell, first) + noise_corner(cell + second_step, second) + noise_corner(cell + third_step, third) + noise_corner(cell + 1, fourth);
    return clamp(total * 32.0, -1.0, 1.0);
}
@end

@block particles3d_vectors
layout(binding=0) uniform texture3D particles3d_vectors;
layout(binding=0) uniform sampler particles3d_vectors_sampler;

// The push of the vector field on a particle at the place, in the space of the particles, with 1 after it, or zeros outside of its area, as `ParticleMotion3D::getPush` finds it.
vec4 push_at(vec3 point) {
    if (vector_place.w == 0.0) {
        return vec4(0.0);
    }

    bool in_world = vector_place.w == 1.0;
    vec3 inside = (in_world ? to_world(point) : to_emitter(point) / max(step_place.w, 1e-20)) - vector_place.xyz - vector_low.xyz;
    vec3 across = inside / vector_size.xyz;
    if (!all(greaterThanEqual(across, vec3(0.0))) || !all(lessThanEqual(across, vec3(1.0)))) {
        return vec4(0.0);
    }

    // The first and the last samples stand on the sides of the area, which are the middles of the texels at the edges.
    vec3 samples = vec3(textureSize(sampler3D(particles3d_vectors, particles3d_vectors_sampler), 0));
    vec3 value = textureLod(sampler3D(particles3d_vectors, particles3d_vectors_sampler), (across * (samples - 1.0) + 0.5) / samples, 0.0).xyz;
    return vec4((in_world ? from_world_direction(value) : from_emitter_direction(value)) * vector_low.w, 1.0);
}
@end

@block particles3d_motion
void expire(inout Particle3D particle) {
    particle.age = particle.lifetime;
}

bool is_in_range(vec3 position, vec3 velocity) {
    return is_finite(position) && is_finite(velocity);
}

// Moves a particle to the position with the velocity, or ends it where it was when either is past the range of floats.
void settle(inout Particle3D particle, vec3 position, vec3 velocity) {
    if (!is_in_range(position, velocity)) {
        expire(particle);
        return;
    }

    particle.position = position;
    particle.velocity = velocity;
}

// Places a particle against the surface it hit and bounces, sticks or ends it, as `ParticleMotion3D::collide` does. Slow hits only stop it against the surface.
void collide(inout Particle3D particle, vec3 contact, vec3 normal) {
    vec3 motion = particle.velocity;
    float into = dot(motion, normal);
    if (into >= -kRestingSpeed * step_place.w) {
        settle(particle, contact, motion - normal * min(into, 0.0));
        return;
    }

    particle.flags |= kHit;
    particle.age += setting(kLifeLoss) * particle.lifetime;
    uint result = setting_word(kCollisionResult);
    if (result == kResultBounce) {
        vec3 along = motion - normal * into;
        settle(particle, contact, along * (1.0 - setting(kFriction)) - normal * (into * setting(kBounce)));
    } else if (result == kResultStick) {
        settle(particle, contact, vec3(0.0));
        particle.flags |= kStuck;
    } else {
        settle(particle, contact, motion);
        expire(particle);
    }
}

// The forces on a particle besides the attractors, as `ParticleMotion3D::getAcceleration` adds them up.
vec3 acceleration_of(Particle3D particle) {
    float scale = step_place.w;
    vec3 acceleration = from_world_direction(step_gravity.xyz) * scale;
    if (particle.radial != 0.0 || particle.tangential != 0.0) {
        vec3 outward = particle.position - emitter_center();
        float reach = length(outward);
        vec3 around = cross(from_emitter_direction(vec3(0.0, 1.0, 0.0)), outward);
        float turning = length(around);
        acceleration += reach > 0.0 ? outward * (particle.radial / reach) : vec3(0.0);
        acceleration += turning > 0.0 ? around * (particle.tangential / turning) : vec3(0.0);
    }

    if (step_turbulence.x != 0.0) {
        float flow = step_update.y * step_turbulence.z;
        vec3 sampled = to_world(particle.position) * step_turbulence.y;
        vec3 push = vec3(simplex(sampled + vec3(flow, 0.0, 0.0)), simplex(sampled + vec3(-37.1, 11.3 + flow, 5.7)), simplex(sampled + vec3(71.9, -23.5, -41.3 + flow)));
        acceleration += from_world_direction(push) * (step_turbulence.x * scale);
    }

    return acceleration;
}

// Adds the pull of every attractor, and returns whether one of them removes the particle.
bool add_pulls(vec3 point, inout vec3 acceleration) {
    float scale = step_place.w;
    int count = int(setting_word(kAttractors));
    int first = int(setting_word(kAttractors + 1));
    for (int index = 0; index < count; ++index) {
        int at = first + index * kAttractorWords;
        vec3 placed = setting_triple(at);
        vec3 toward = (setting_word(at + 6) != 0u ? from_world(placed) : from_emitter(placed * scale)) - point;
        float distance_value = length(toward);
        float kill = setting(at + 5) * scale;
        if (kill > 0.0 && distance_value <= kill) {
            return true;
        }

        float reach = setting(at + 4) * scale;
        if (distance_value > 0.0 && distance_value < reach) {
            acceleration += toward * (setting(at + 3) * scale * (1.0 - distance_value / reach) / distance_value);
        }
    }

    return false;
}

// Each axis hits its own wall, so a particle in a corner bounces off both, and the walls meet in the middle of an area smaller than the particle.
void collide_with_area(inout Particle3D particle) {
    float reach = contact_radius(particle);
    vec3 lowest = setting_triple(kCollisionLow) * step_place.w;
    vec3 highest = setting_triple(kCollisionHigh) * step_place.w;
    vec3 middle = (lowest + highest) * 0.5;
    vec3 low = min(lowest + reach, middle);
    vec3 high = max(highest - reach, middle);
    for (int side = 0; side < 3; ++side) {
        vec3 along = vec3(side == 0 ? 1.0 : 0.0, side == 1 ? 1.0 : 0.0, side == 2 ? 1.0 : 0.0);
        vec3 inside = to_emitter(particle.position);
        float at = dot(inside, along);
        float from = dot(low, along);
        float to = dot(high, along);
        if (at < from) {
            collide(particle, from_emitter(inside + along * (from - at)), from_emitter_direction(along));
        } else if (at > to) {
            collide(particle, from_emitter(inside + along * (to - at)), from_emitter_direction(-along));
        }
    }
}

// Moves a particle for the seconds as `ParticleMotion3D::move` does, up to what it hits besides the ground, and returns whether it goes on to the ground and the bounds of the emitter.
bool move(inout Particle3D particle, float seconds) {
    particle.age += seconds;
    particle.flags &= ~kHit;
    if ((particle.flags & kStuck) != 0u) {
        return false;
    }

    vec3 acceleration = acceleration_of(particle);
    if (add_pulls(particle.position, acceleration)) {
        expire(particle);
        return false;
    }

    vec4 push = push_at(particle.position);
    float grip = vector_size.w;
    if (grip == 0.0) {
        acceleration += push.xyz;
    }

    float life = life_of(particle);
    vec3 motion = (particle.velocity + acceleration * seconds) * exp(-step_gravity.w * seconds);
    if (grip > 0.0) {
        motion += (push.xyz - motion) * (push.w * (1.0 - exp(-grip * seconds)));
    }

    vec3 point = particle.position + motion * (ease_down(kSpeedCurve, kHasSpeedCurve, life) * seconds);
    settle(particle, point, motion);
    if (!is_in_range(point, motion)) {
        return false;
    }

    particle.rotation += particle.spin * (ease_down(kSpinCurve, kHasSpinCurve, life) * seconds);
    uint collision = setting_word(kCollisionType);
    if (collision == kCollisionFloor) {
        vec3 inside = to_emitter(particle.position);
        float floor_y = setting(kCollisionY) * step_place.w + contact_radius(particle);
        if (inside.y < floor_y) {
            collide(particle, from_emitter(vec3(inside.x, floor_y, inside.z)), from_emitter_direction(vec3(0.0, 1.0, 0.0)));
        }
    } else if (collision == kCollisionBounds) {
        collide_with_area(particle);
    }

    return true;
}

// Ends a particle that left the bounds of the emitter, or brings it back on the other side.
void keep_in_bounds(inout Particle3D particle) {
    if (!has_flag(kHasBounds)) {
        return;
    }

    vec3 low = setting_triple(kBoundsLow) * step_place.w;
    vec3 high = setting_triple(kBoundsHigh) * step_place.w;
    vec3 inside = to_emitter(particle.position);
    if (all(greaterThanEqual(inside, low)) && all(lessThanEqual(inside, high))) {
        return;
    }

    if (!has_flag(kWrapBounds)) {
        expire(particle);
        return;
    }

    vec3 size = high - low;
    vec3 shifted = inside - low;
    vec3 wrapped = low + shifted - size * floor(shifted / max(size, vec3(1e-20)));
    settle(particle, from_emitter(clamp(wrapped, low, high)), particle.velocity);
}
@end

@block particles3d_depth
@sample_type particles3d_depth unfilterable_float
@sampler_type particles3d_depth_sampler nonfiltering
layout(binding=1) uniform texture2D particles3d_depth;
layout(binding=1) uniform sampler particles3d_depth_sampler;

// The distance along the camera that the view shows at a pixel, 0 where it shows no surface and outside of it.
float seen_distance(ivec2 pixel, ivec2 extent) {
    if (!all(greaterThanEqual(pixel, ivec2(0))) || !all(lessThan(pixel, extent))) {
        return 0.0;
    }
    return texelFetch(sampler2D(particles3d_depth, particles3d_depth_sampler), pixel, 0).r;
}

vec3 seen_point(ivec2 pixel, float distance, ivec2 extent) {
    return haylen_view_point(vec2(pixel) + 0.5, distance, vec4(vec2(extent), 0.0, 0.0), depth_projection, depth_offsets);
}

// The way along the surface from a pixel to the next one, taken on the side whose distance differs less, so the slope never spans the edge between two surfaces, or zeros when neither side shows one.
vec3 seen_slope(ivec2 pixel, ivec2 along, float distance, ivec2 extent) {
    float after = seen_distance(pixel + along, extent);
    float before = seen_distance(pixel - along, extent);
    if (after <= 0.0 && before <= 0.0) {
        return vec3(0.0);
    }

    vec3 here = seen_point(pixel, distance, extent);
    bool forward = before <= 0.0 || (after > 0.0 && abs(after - distance) <= abs(before - distance));
    return forward ? seen_point(pixel + along, after, extent) - here : here - seen_point(pixel - along, before, extent);
}

// Stops a particle on the surface that the view shows where the particle stands, in the space of the camera of that view. The view knows only the front of a surface, so a particle farther from it than the thickness goes on, in front of the surface or behind it. A surface without a slope to read faces the camera.
void collide_with_depth(inout Particle3D particle) {
    if (depth_eye.w <= 0.0) {
        return;
    }

    ivec2 extent = textureSize(sampler2D(particles3d_depth, particles3d_depth_sampler), 0);
    vec3 point = to_world(particle.position);
    vec3 reach = point - depth_eye.xyz;
    vec3 inside = vec3(dot(depth_axes[0].xyz, reach), dot(depth_axes[1].xyz, reach), dot(depth_axes[2].xyz, reach));
    if (inside.z >= 0.0) {
        return;
    }

    ivec2 pixel = ivec2(floor(haylen_view_pixel(inside, vec4(vec2(extent), 0.0, 0.0), depth_projection, depth_offsets)));
    float distance = seen_distance(pixel, extent);
    if (distance <= 0.0) {
        return;
    }

    vec3 seen = seen_point(pixel, distance, extent);
    if (length(inside - seen) >= depth_eye.w) {
        return;
    }

    vec3 across = cross(seen_slope(pixel, ivec2(1, 0), distance, extent), seen_slope(pixel, ivec2(0, 1), distance, extent));
    float steepness = length(across);
    vec3 normal = steepness > 0.0 ? across / steepness : vec3(0.0, 0.0, 1.0);

    // The rays of a camera without perspective, whose w never changes, all run along its axis.
    vec3 toward = depth_offsets.z == 0.0 ? vec3(0.0, 0.0, 1.0) : -seen;
    normal = dot(normal, toward) < 0.0 ? -normal : normal;
    float gap = dot(inside - seen, normal) - contact_radius(particle);
    if (gap < 0.0) {
        vec3 turned = depth_axes[0].xyz * normal.x + depth_axes[1].xyz * normal.y + depth_axes[2].xyz * normal.z;
        collide(particle, from_world(point - turned * gap), from_world_direction(turned));
    }
}
@end

@block particles3d_ground_words
layout(binding=3) readonly buffer particles3d_ground {
    uint ground_words[];
};
@end

@block particles3d_ground
vec3 ground_sample(int column, int row) {
    int side = int(ground_words[0]);
    vec3 offset = uintBitsToFloat(uvec3(ground_words[1], ground_words[2], ground_words[3]));
    vec3 scale = uintBitsToFloat(uvec3(ground_words[4], ground_words[5], ground_words[6]));
    return offset + scale * vec3(float(column), uintBitsToFloat(ground_words[kHeightHeader + row * side + column]), float(row));
}

bool ground_hole(int column, int row) {
    int side = int(ground_words[0]);
    int place = row * side + column;
    return ground_words[7] != 0u && ((ground_words[kHeightHeader + side * side + place / 32] >> uint(place % 32)) & 1u) != 0u;
}

// Stops a particle on the triangle of the heights under it, as `ParticleMotion3D::collideWithHeights` does, where two triangles share the diagonal of each cell from its first corner to the opposite one.
void collide_with_heights(inout Particle3D particle) {
    int side = int(ground_words[0]);
    if (side < 2) {
        return;
    }

    vec3 point = to_world(particle.position);
    vec3 offset = uintBitsToFloat(uvec3(ground_words[1], ground_words[2], ground_words[3]));
    vec3 scale = uintBitsToFloat(uvec3(ground_words[4], ground_words[5], ground_words[6]));
    vec2 across = (point.xz - offset.xz) / scale.xz;
    float last = float(side - 1);
    if (!(across.x >= 0.0 && across.x <= last && across.y >= 0.0 && across.y <= last)) {
        return;
    }

    int column = min(int(across.x), side - 2);
    int row = min(int(across.y), side - 2);
    bool near_x = across.x - float(column) >= across.y - float(row);
    int middle_column = near_x ? column + 1 : column;
    int middle_row = near_x ? row : row + 1;
    if (ground_hole(column, row) || ground_hole(middle_column, middle_row) || ground_hole(column + 1, row + 1)) {
        return;
    }

    vec3 corner = ground_sample(column, row);
    vec3 middle = ground_sample(middle_column, middle_row) - corner;
    vec3 opposite = ground_sample(column + 1, row + 1) - corner;
    vec3 normal = normalize(near_x ? cross(opposite, middle) : cross(middle, opposite));

    // The distance to the plane of the triangle under the particle, below 0 for a particle under the ground.
    float gap = dot(point - corner, normal) - contact_radius(particle);
    if (gap < 0.0) {
        collide(particle, from_world(point - normal * gap), from_world_direction(normal));
    }
}

// A distance of a field, which packs two samples in a word.
float field_sample(ivec3 at) {
    int place = (at.z * int(ground_words[1]) + at.y) * int(ground_words[0]) + at.x;
    vec2 pair = unpackHalf2x16(ground_words[kFieldHeader + place / 2]);
    return place % 2 == 0 ? pair.x : pair.y;
}

// Stops a particle on the surface of the distance field, as `ParticleMotion3D::collideWithField` does, toward where the blend of the samples around it grows. A particle deeper than the band of the field stays as it is.
void collide_with_field(inout Particle3D particle) {
    ivec3 samples = ivec3(int(ground_words[0]), int(ground_words[1]), int(ground_words[2]));
    if (samples.x < 2) {
        return;
    }

    vec3 point = to_world(particle.position);
    vec3 lowest = field_place.xyz + uintBitsToFloat(uvec3(ground_words[4], ground_words[5], ground_words[6]));
    vec3 inside = (point - lowest) / uintBitsToFloat(ground_words[3]);
    if (!all(greaterThanEqual(inside, vec3(0.0))) || !all(lessThanEqual(inside, vec3(samples - 1)))) {
        return;
    }

    ivec3 corner = min(ivec3(inside), samples - 2);
    vec3 share = inside - vec3(corner);
    vec4 near = vec4(field_sample(corner), field_sample(corner + ivec3(0, 1, 0)), field_sample(corner + ivec3(0, 0, 1)), field_sample(corner + ivec3(0, 1, 1)));
    vec4 far = vec4(field_sample(corner + ivec3(1, 0, 0)), field_sample(corner + ivec3(1, 1, 0)), field_sample(corner + ivec3(1, 0, 1)), field_sample(corner + ivec3(1, 1, 1)));
    vec4 rows = mix(near, far, share.x);
    vec2 layers = mix(rows.xz, rows.yw, share.y);
    float gap = mix(layers.x, layers.y, share.z) - contact_radius(particle);
    vec4 across = far - near;
    vec2 across_layers = mix(across.xz, across.yw, share.y);
    vec2 up = rows.yw - rows.xz;
    vec3 slope = vec3(mix(across_layers.x, across_layers.y, share.z), mix(up.x, up.y, share.z), layers.y - layers.x);
    float steepness = length(slope);
    if (gap < 0.0 && steepness > 0.0) {
        vec3 normal = slope / steepness;
        collide(particle, from_world(point - normal * gap), from_world_direction(normal));
    }
}

void collide_with_ground(inout Particle3D particle) {
    uint type = setting_word(kCollisionType);
    if (type == kCollisionHeights) {
        collide_with_heights(particle);
    } else if (type == kCollisionField) {
        collide_with_field(particle);
    } else if (type == kCollisionDepth) {
        collide_with_depth(particle);
    }
}
@end

@block particles3d_birth
vec3 on_sphere(inout uint seed) {
    float height = next_range(seed, -1.0, 1.0);
    float turn = next_range(seed, 0.0, kTau);
    float across = sqrt(max(0.0, 1.0 - height * height));
    return vec3(across * cos(turn), across * sin(turn), height);
}

vec3 outward_of(vec3 offset, inout uint seed) {
    float reach = length(offset);
    return reach > 0.0 ? offset / reach : on_sphere(seed);
}

// A direction within the angle around the axis, evenly over the cap.
vec3 in_cone(vec3 axis, float angle, inout uint seed) {
    vec3 helper = abs(axis.x) < 0.9 ? vec3(1.0, 0.0, 0.0) : vec3(0.0, 1.0, 0.0);
    vec3 first = normalize(cross(axis, helper));
    vec3 second = cross(axis, first);
    float cosine = next_range(seed, cos(angle), 1.0);
    float sine = sqrt(max(0.0, 1.0 - cosine * cosine));
    float turn = next_range(seed, 0.0, kTau);
    return axis * cosine + (first * cos(turn) + second * sin(turn)) * sine;
}

// The turn from the `y` axis to a direction of length 1.
vec4 turn_from_up(vec3 direction) {
    if (direction.y < -0.999999) {
        return vec4(1.0, 0.0, 0.0, 0.0);
    }

    return normalize(vec4(cross(vec3(0.0, 1.0, 0.0), direction), 1.0 + direction.y));
}

vec3 box_point(vec3 size, inout uint seed) {
    float x = next_range(seed, -size.x, size.x);
    float y = next_range(seed, -size.y, size.y);
    float z = next_range(seed, -size.z, size.z);
    return vec3(x, y, z);
}

// Each pair of faces takes its share of the area of the box.
vec3 pick_on_box(vec3 size, inout uint seed, out vec3 outward) {
    vec3 areas = size.yzx * size.zxy;
    float along = next_float(seed) * (areas.x + areas.y + areas.z);
    float side = next_float(seed) < 0.5 ? 1.0 : -1.0;
    vec3 point = box_point(size, seed);
    vec3 face = along < areas.x ? vec3(1.0, 0.0, 0.0) : (along - areas.x < areas.y ? vec3(0.0, 1.0, 0.0) : vec3(0.0, 0.0, 1.0));
    outward = face * side;
    return mix(point, size * side, face);
}

// Picks a place of a mesh by the running sums of the areas of its triangles, of the lengths of the ways through its inside or of the lengths of its edges, which come before the corners, the ends and the normals of each.
vec3 pick_on_mesh(uint shape, inout uint seed, out vec3 outward) {
    int count = int(setting_word(kPlaces));
    int sums = int(setting_word(kPlaces + 1));
    float target = next_float(seed) * setting(sums + count - 1);
    int low = 0;
    int high = count - 1;
    while (low < high) {
        int middle = (low + high) / 2;
        if (setting(sums + middle) > target) {
            high = middle;
        } else {
            low = middle + 1;
        }
    }

    float share = next_float(seed);
    if (shape == kShapeMesh) {
        int at = sums + count + low * 18;
        float other = next_float(seed);
        if (share + other > 1.0) {
            share = 1.0 - share;
            other = 1.0 - other;
        }

        vec3 a = setting_triple(at);
        vec3 b = setting_triple(at + 3);
        vec3 c = setting_triple(at + 6);
        vec3 normal = setting_triple(at + 9) * (1.0 - share - other) + setting_triple(at + 12) * share + setting_triple(at + 15) * other;
        float normal_length = length(normal);
        outward = normal_length > 1e-6 ? normal / normal_length : normalize(cross(b - a, c - a));
        return a * (1.0 - share - other) + b * share + c * other;
    }

    // A way through the inside and an edge both lie between two ends, each with the normal of its end.
    int at = sums + count + low * 12;
    outward = setting_triple(share < 0.5 ? at + 6 : at + 9);
    return mix(setting_triple(at), setting_triple(at + 3), share);
}

// Where a particle starts around the emitter before the emitter scales and turns it, and the way it leaves, as `SpawnShape3D::pick` picks them.
vec3 pick_place(inout uint seed, out vec3 leaving) {
    uint shape = setting_word(kShape);
    uint mode = setting_word(kDirectionMode);
    vec3 size = setting_triple(kShapeSize);
    vec4 turn = vec4(setting_triple(kShapeTurn), setting(kShapeTurn + 3));
    vec3 direction = setting_triple(kDirection);
    float half_spread = min(setting(kSpread) * 0.5, kPi);
    if (shape == kShapeCone) {
        // The particles start on the base of the cone or along its length and leave along the line from its base through where they start.
        float share = sqrt(next_float(seed));
        float around = next_range(seed, 0.0, kTau);
        vec3 out_way = vec3(cos(around), 0.0, sin(around));
        float lean = share * half_spread;
        vec3 way = vec3(0.0, cos(lean), 0.0) + out_way * sin(lean);
        vec3 start = out_way * (share * size.x) + way * (next_float(seed) * size.y);
        vec4 aim = turn_from_up(direction);
        leaving = turn_by(turn, turn_by(aim, mode == kModeInward ? -way : way));
        return turn_by(turn, turn_by(aim, start));
    }

    vec3 offset = vec3(0.0);
    vec3 outward;
    if (shape == kShapeSphere || shape == kShapeHemisphere) {
        offset = on_sphere(seed) * size.x;
        offset *= has_flag(kShapeSurface) ? 1.0 : pow(next_float(seed), 1.0 / 3.0);
        offset.y = shape == kShapeHemisphere ? abs(offset.y) : offset.y;
        outward = outward_of(offset, seed);
    } else if (shape == kShapeBox) {
        if (has_flag(kShapeSurface)) {
            offset = pick_on_box(size, seed, outward);
        } else {
            offset = box_point(size, seed);
            outward = outward_of(offset, seed);
        }
    } else if (shape == kShapeRing) {
        float around = next_range(seed, 0.0, kTau);
        outward = vec3(cos(around), 0.0, sin(around));
        float section = next_range(seed, 0.0, kTau);
        float inside = setting(kShapeThickness) * 0.5 * sqrt(next_float(seed));
        offset = outward * (size.x + cos(section) * inside) + vec3(0.0, sin(section) * inside, 0.0);
    } else if (shape == kShapeMesh || shape == kShapeMeshVolume || shape == kShapeMeshEdge) {
        offset = pick_on_mesh(shape, seed, outward);
    } else {
        outward = on_sphere(seed);
    }

    offset = turn_by(turn, offset);
    outward = turn_by(turn, outward);
    if (mode == kModeOutward) {
        direction = outward;
    } else if (mode == kModeInward) {
        direction = -outward;
    } else if (mode == kModeTangent) {
        // A particle on the axis has no way around it, so it leaves toward any side.
        vec3 around = cross(vec3(0.0, 1.0, 0.0), offset);
        float turning = length(around);
        direction = turning > 0.0 ? around / turning : vec3(0.0, 0.0, -1.0);
    }

    leaving = half_spread > 0.0 ? in_cone(direction, half_spread, seed) : direction;
    return offset;
}

// The tint that a new particle takes, where the spawned count numbers the particle among every particle the emitter spawned.
vec4 pick_tint(inout uint seed, uint spawned, float cycle) {
    int count = int(setting_word(kTints));
    if (count == 0) {
        return vec4(1.0);
    }

    int first = int(setting_word(kTints + 1));
    uint mode = setting_word(kTintMode);
    if (mode == 0u) {
        return color_of(first + 4 * int(next_word(seed) % uint(count)));
    }

    if (mode == 1u) {
        return color_of(first + 4 * int(spawned % uint(count)));
    }

    return color_of(first + 4 * min(int(cycle * float(count)), count - 1));
}

// Makes a particle where the emitter spawns it, as `EmitterSimulation3D::spawnParticle` does. A particle whose place or velocity is past the range of floats ends at its birth.
Particle3D spawn_particle(inout uint seed, vec3 origin, vec3 inherited, vec4 tint, uint spawned, float cycle) {
    float scale = step_place.w;
    vec3 leaving;
    vec3 offset = pick_place(seed, leaving) * scale;
    Particle3D particle;
    particle.position = has_flag(kLocalSpace) ? offset : origin + turn_by(step_turn, offset);
    particle.velocity = from_emitter_direction(leaving) * (pick(seed, kSpeed) * scale) + from_world_direction(inherited);
    particle.age = 0.0;
    particle.lifetime = pick(seed, kLifetime);
    particle.start_size = pick(seed, kStartSize) * scale;
    particle.end_size = has_flag(kHasEndSizeScale) ? particle.start_size * pick(seed, kEndSizeScale) : pick(seed, kEndSize) * scale;
    particle.rotation = pick(seed, kRotation);
    particle.spin = pick(seed, kSpin);
    particle.radial = pick(seed, kRadial) * scale;
    particle.tangential = pick(seed, kTangential) * scale;
    particle.tint = pick_tint(seed, spawned, cycle) * tint;
    particle.aspect = pick(seed, kAspect);
    int frames = int(setting_word(kFrames));
    particle.frame = frames > 0 ? next_word(seed) % uint(frames) : 0u;
    particle.axis = has_flag(kHasAxis) ? from_emitter_direction(setting_triple(kAxis)) : on_sphere(seed);
    particle.flags = 0u;
    if (!is_finite(particle.position) || !is_finite(particle.velocity)) {
        particle.position = emitter_center();
        particle.velocity = vec3(0.0);
        expire(particle);
    }

    return particle;
}
@end

@block particles3d_triggers
@include_block particles_firing

// The records of the sub-emitters lie in the state of their parent in the order of the particles that fire them, as the simulation on the CPU spawns them. A dispatch counts the records that each particle fires and a scan turns the counts of its workgroups into where they start, then a second dispatch fires them again from the same seeds and writes each record in its place, so the order never depends on which workgroup ran first.
// Writes the records that one firing of the sub-emitter asks for from the place on, where the particle was the seconds ago in the world, with the velocity and the color it passes on, as `EmitterSimulation3D::trigger` does, and the records past the room of the sub-emitter stay out.
void write_records(int sub, uint first, uint count, Particle3D particle, float lived) {
    int at = int(setting_word(kSubEmitters + 1)) + sub * kSubEmitterWords;
    uint capacity = setting_word(at + 7);
    vec3 velocity_now = to_world_direction(eased_velocity(particle));
    vec3 where = to_world(particle.position) - velocity_now * lived;
    vec3 inherited = velocity_now * setting(at + 5);
    vec4 tint = setting_word(at + 6) != 0u ? particle_color(particle) : vec4(1.0);
    int region = int(state_words[kRecords]) + int(setting_word(at + 8)) * kTriggerWords;
    for (uint slot = first; slot < min(first + count, capacity); ++slot) {
        int record = region + int(slot) * kTriggerWords;
        state_words[record] = floatBitsToUint(where.x);
        state_words[record + 1] = floatBitsToUint(where.y);
        state_words[record + 2] = floatBitsToUint(where.z);
        state_words[record + 3] = floatBitsToUint(lived);
        state_words[record + 4] = floatBitsToUint(inherited.x);
        state_words[record + 5] = floatBitsToUint(inherited.y);
        state_words[record + 6] = floatBitsToUint(inherited.z);
        state_words[record + 7] = packHalf2x16(tint.rg);
        state_words[record + 8] = packHalf2x16(tint.ba);
    }
}

// Fires the sub-emitter for the particle at the index in the phase and gives in `total` how many records the firings ask for, writing them from the place on when `write` holds.
void fire(int sub, Particle3D particle, uint index, uint phase, uint first, bool write, out uint total) {
    Firing firing = begin_firing(sub, particle.flags, particle.age, particle.lifetime, index, phase);
    total = 0u;
    for (uint repeat = 0u; repeat < firing.times && total < firing.capacity; ++repeat) {
        uint count = next_firing(firing, sub);
        if (write) {
            write_records(sub, first + total, count, particle, firing_age(firing, repeat));
        }

        total = min(total + count, firing.capacity);
    }
}

// Returns how many records the firings of the sub-emitter for the particle at the index ask for in the phase, or none for an index past the particles.
uint fire_count(bool valid, int sub, Particle3D particle, uint index, uint phase) {
    uint total = 0u;
    if (valid) {
        fire(sub, particle, index, phase, 0u, false, total);
    }

    return total;
}
@end

@block particles3d_load
Particle3D load_particle(uint index) {
    uint first = index * 5u;
    return particles3d_unpack(particles_list[first], particles_list[first + 1u], particles_list[first + 2u], particles_list[first + 3u], particles_list[first + 4u]);
}
@end

@block particles3d_store
void store_particle(uint index, Particle3D particle) {
    for (int part = 0; part < 5; ++part) {
        particles_list[index * 5u + uint(part)] = particles3d_part(particle, part);
    }
}
@end

// The points of the trails, three floats each, where the ring of each particle takes the room of the longest trail.
@block particles3d_trail_points
@include_block particles_trails

uint trail_word(uint particle, uint slot) {
    return (particle * step_counts().w + slot) * 3u;
}
@end

@block particles3d_state_buffer
layout(binding=1) buffer particles3d_state {
    uint state_words[];
};
@end

@block particles3d_inputs_buffer
layout(binding=2) readonly buffer particles3d_inputs {
    uint inputs_words[];
};
@end

@cs particles3d_clear_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=1) in;

layout(binding=0) buffer particles3d_state {
    uint state_words[];
};

@include_block particles_clear_main
@end

@cs particles3d_shift_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) buffer particles3d_particles {
    uvec4 particles_list[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint state_words[];
};

// Moves the particles to an origin of the world that moved, so each one stays where it was in the world.
void main() {
    uint index = gl_GlobalInvocationID.x;
    if (index >= state_words[kCount]) {
        return;
    }

    vec3 position = uintBitsToFloat(particles_list[index * 5u].xyz);
    vec3 moved = (position - step_place.xyz) - before_place.xyz;
    particles_list[index * 5u].xyz = floatBitsToUint(moved);
}
@end

@cs particles3d_shift_trails_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) buffer particles3d_trails {
    float trail_values[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint state_words[];
};

@include_block particles3d_trail_points

// Moves the points of the trails to an origin of the world that moved, as the particles move.
void main() {
    uint index = gl_GlobalInvocationID.x;
    if (index >= state_words[kCount]) {
        return;
    }

    for (uint slot = 0u; slot < step_counts().w; ++slot) {
        uint word = trail_word(index, slot);
        vec3 position = vec3(trail_values[word], trail_values[word + 1u], trail_values[word + 2u]);
        vec3 moved = (position - step_place.xyz) - before_place.xyz;
        trail_values[word] = moved.x;
        trail_values[word + 1u] = moved.y;
        trail_values[word + 2u] = moved.z;
    }
}
@end

@cs particles3d_plan_cs
@include_block particles3d_settings
layout(local_size_x=1) in;

layout(binding=0) buffer particles3d_state {
    uint state_words[];
};

layout(binding=1) buffer particles3d_arguments {
    uint argument_words[];
};

@include_block particles_plan_main
@end

@cs particles3d_simulate_cs
@include_block particles3d_record
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) buffer particles3d_particles {
    uvec4 particles_list[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint state_words[];
};

@include_block particles3d_inputs_buffer
@include_block particles3d_reading
@include_block particles3d_noise
@include_block particles3d_vectors
@include_block particles3d_motion
@include_block particles3d_ground_words
@include_block haylen_view3d
@include_block particles3d_depth
@include_block particles3d_ground
@include_block particles3d_load
@include_block particles3d_store

void main() {
    uint index = gl_GlobalInvocationID.x;
    if (index >= state_words[kCount]) {
        return;
    }

    Particle3D particle = load_particle(index);
    if (move(particle, step_update.x)) {
        collide_with_ground(particle);
        keep_in_bounds(particle);
    }

    store_particle(index, particle);
}
@end

@cs particles3d_mark_cs
@include_block particles3d_record
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) readonly buffer particles3d_particles {
    uvec4 particles_list[];
};

@include_block particles3d_state_buffer
@include_block particles3d_inputs_buffer
@include_block particles3d_reading
@include_block particles3d_triggers
@include_block particles3d_load
@include_block particles_scan

// Counts the particles of the workgroup that live and the records that they fire for each sub-emitter, which the scan places.
void main() {
    uint index = gl_GlobalInvocationID.x;
    uint group = gl_WorkGroupID.x;
    bool valid = index < state_words[kPrevious];
    Particle3D particle = load_particle(valid ? index : 0u);
    uint total = sum_workgroup(valid && particle.age < particle.lifetime ? 1u : 0u);
    if (gl_LocalInvocationID.x == 0u) {
        state_words[block_of(0, group)] = total;
    }

    int subs = int(setting_word(kSubEmitters));
    for (int sub = 0; sub < subs; ++sub) {
        total = sum_workgroup(fire_count(valid, sub, particle, index, kPhaseStep));
        if (gl_LocalInvocationID.x == 0u) {
            state_words[block_of(sub + 1, group)] = total;
        }
    }
}
@end

@cs particles3d_scan_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) buffer particles3d_state {
    uint state_words[];
};

layout(binding=1) buffer particles3d_arguments {
    uint argument_words[];
};

@include_block particles3d_inputs_buffer
@include_block particles_reading
@include_block particles_scan
@include_block particles_scan_main
@end

@cs particles3d_compact_cs
@include_block particles3d_record
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) readonly buffer particles3d_from {
    uvec4 particles_list[];
};

layout(binding=3) writeonly buffer particles3d_to {
    uvec4 compacted_list[];
};

@include_block particles3d_state_buffer
@include_block particles3d_inputs_buffer
@include_block particles3d_reading
@include_block particles3d_triggers
@include_block particles3d_load
@include_block particles_scan

// Moves the particles that live into the other buffer in the order they were born, and writes the records that they fire for each sub-emitter where the scan placed them.
void main() {
    uint index = gl_GlobalInvocationID.x;
    uint group = gl_WorkGroupID.x;
    bool valid = index < state_words[kPrevious];
    Particle3D particle = load_particle(valid ? index : 0u);
    bool lives = valid && particle.age < particle.lifetime;
    uint total;
    uint place = scan_workgroup(lives ? 1u : 0u, total);
    if (lives) {
        uint to = state_words[block_of(0, group)] + place;
        for (int part = 0; part < 5; ++part) {
            compacted_list[to * 5u + uint(part)] = particles3d_part(particle, part);
        }
    }

    int subs = int(setting_word(kSubEmitters));
    for (int sub = 0; sub < subs; ++sub) {
        uint count = fire_count(valid, sub, particle, index, kPhaseStep);
        uint first = scan_workgroup(count, total) + state_words[block_of(sub + 1, group)];
        if (count > 0u) {
            fire(sub, particle, index, kPhaseStep, first, true, count);
        }
    }
}
@end

@cs particles3d_compact_trails_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) readonly buffer particles3d_particles {
    uvec4 particles_list[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint state_words[];
};

layout(binding=2) readonly buffer particles3d_trails_from {
    float trail_values[];
};

layout(binding=3) writeonly buffer particles3d_trails_to {
    float compacted_values[];
};

@include_block particles_scan
@include_block particles3d_trail_points

// Moves the trails of the particles that live with them into the other buffer of trails, from the buffer of particles before the compaction.
void main() {
    uint index = gl_GlobalInvocationID.x;
    bool valid = index < state_words[kPrevious];
    uint first = (valid ? index : 0u) * 5u;
    float age = uintBitsToFloat(particles_list[first].w);
    float lifetime = uintBitsToFloat(particles_list[first + 1u].w);
    bool lives = valid && age < lifetime;
    uint total;
    uint place = scan_workgroup(lives ? 1u : 0u, total);
    if (!lives) {
        return;
    }

    uint to = trail_word(state_words[block_of(0, gl_WorkGroupID.x)] + place, 0u);
    uint from = trail_word(index, 0u);
    for (uint word = 0u; word < step_counts().w * 3u; ++word) {
        compacted_values[to + word] = trail_values[from + word];
    }
}
@end

@cs particles3d_spawn_cs
@include_block particles3d_record
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) buffer particles3d_particles {
    uvec4 particles_list[];
};

@include_block particles3d_state_buffer
@include_block particles3d_inputs_buffer
@include_block particles3d_reading
@include_block particles3d_noise
@include_block particles3d_vectors
@include_block particles3d_motion
@include_block particles3d_ground_words
@include_block haylen_view3d
@include_block particles3d_depth
@include_block particles3d_ground
@include_block particles3d_birth
@include_block particles3d_triggers
@include_block particles3d_store
@include_block particles_scan

// Makes the newborn at the place of the emission, in the order of its requests, where each request spreads its particles along its way and over its seconds, as `EmitterSimulation3D::spawn` does, and moves it for the seconds it lived. The first pass writes the newborn after the particles that the compaction kept and counts the records it fires, and the second pass makes it again from the same seed and writes those records.
void main() {
    uint index = gl_GlobalInvocationID.x;
    uint group = gl_WorkGroupID.x;
    uint made = state_words[kMade];
    bool valid = index < made;
    uint first_made = state_words[kMadeFirst];
    int request = index < first_made ? 0 : 1;
    uint place = request == 0 ? index : index - first_made;
    uint count = request == 0 ? first_made : made - first_made;
    float share = valid ? float(place + 1u) / float(count) : 1.0;
    vec4 from = spawn_from[request];
    vec4 to = spawn_to[request];
    vec4 motion = spawn_motion[request];
    float lived = to.w + from.w * (1.0 - share);
    uint seed = hash_word(step_counts().y ^ hash_word(index) ^ 0xB5297A4Du);
    Particle3D particle = spawn_particle(seed, mix(from.xyz, to.xyz, share), motion.xyz, spawn_tint[request], state_words[kSpawnedBefore] + index, motion.w);
    if (lived > 0.0 && move(particle, lived)) {
        collide_with_ground(particle);
        keep_in_bounds(particle);
    }

    bool records = step_births().w != 0u;
    if (valid && !records) {
        store_particle(state_words[kKept] + index, particle);
    }

    int subs = int(setting_word(kSubEmitters));
    for (int sub = 0; sub < subs; ++sub) {
        uint fired = fire_count(valid, sub, particle, index, kPhaseBirth);
        uint total;
        uint first = scan_workgroup(fired, total);
        if (!records && gl_LocalInvocationID.x == 0u) {
            state_words[block_of(sub + 1, group)] = total;
        } else if (records && fired > 0u) {
            fire(sub, particle, index, kPhaseBirth, first + state_words[block_of(sub + 1, group)], true, fired);
        }
    }
}
@end

@cs particles3d_burst_plan_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=1) in;

layout(binding=0) buffer particles3d_state {
    uint state_words[];
};

layout(binding=1) buffer particles3d_arguments {
    uint argument_words[];
};

@include_block particles_burst_plan_main
@end

@cs particles3d_births_plan_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=1) in;

layout(binding=0) buffer particles3d_state {
    uint state_words[];
};

layout(binding=1) buffer particles3d_arguments {
    uint argument_words[];
};

layout(binding=2) readonly buffer particles3d_parent {
    uint parent_words[];
};

@include_block particles_births_plan_main
@end

@cs particles3d_births_cs
@include_block particles3d_record
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) buffer particles3d_particles {
    uvec4 particles_list[];
};

@include_block particles3d_state_buffer
@include_block particles3d_inputs_buffer

layout(binding=3) readonly buffer particles3d_parent {
    uint parent_words[];
};

layout(binding=4) readonly buffer particles3d_ground {
    uint ground_words[];
};

@include_block particles3d_reading
@include_block particles3d_noise
@include_block particles3d_vectors
@include_block particles3d_motion
@include_block haylen_view3d
@include_block particles3d_depth
@include_block particles3d_ground
@include_block particles3d_birth
@include_block particles3d_triggers
@include_block particles3d_store
@include_block particles_scan

// Makes the particles that the records of the parent ask for, each where its record places it with the velocity and the tint it passes on, and moves it for the seconds the record says it lived. The first pass writes the newborn after the particles of the sub-emitter and counts the records it fires, and the second pass makes it again from the same seed and writes those records.
void main() {
    uint index = gl_GlobalInvocationID.x;
    uint group = gl_WorkGroupID.x;
    bool valid = index < state_words[kMade];
    int record = int(step_births().y) + int(valid ? index : 0u) * kTriggerWords;
    vec3 where = uintBitsToFloat(uvec3(parent_words[record], parent_words[record + 1], parent_words[record + 2]));
    float lived = uintBitsToFloat(parent_words[record + 3]);
    vec3 inherited = uintBitsToFloat(uvec3(parent_words[record + 4], parent_words[record + 5], parent_words[record + 6]));
    vec4 tint = vec4(unpackHalf2x16(parent_words[record + 7]), unpackHalf2x16(parent_words[record + 8]));
    uint seed = hash_word(step_counts().y ^ hash_word(index) ^ 0x68E31DA4u);
    Particle3D particle = spawn_particle(seed, where, inherited, tint, state_words[kSpawnedBefore] + index, spawn_motion[0].w);
    if (lived > 0.0 && move(particle, lived)) {
        collide_with_ground(particle);
        keep_in_bounds(particle);
    }

    bool records = step_births().w != 0u;
    if (valid && !records) {
        store_particle(state_words[kKept] + index, particle);
    }

    int subs = int(setting_word(kSubEmitters));
    for (int sub = 0; sub < subs; ++sub) {
        uint fired = fire_count(valid, sub, particle, index, kPhaseBirth);
        uint total;
        uint first = scan_workgroup(fired, total);
        if (!records && gl_LocalInvocationID.x == 0u) {
            state_words[block_of(sub + 1, group)] = total;
        } else if (records && fired > 0u) {
            fire(sub, particle, index, kPhaseBirth, first + state_words[block_of(sub + 1, group)], true, fired);
        }
    }
}
@end

@cs particles3d_sample_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) buffer particles3d_particles {
    uvec4 particles_list[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint state_words[];
};

layout(binding=2) writeonly buffer particles3d_trails {
    float trail_values[];
};

@include_block particles3d_trail_points

// Writes where each particle is at the newest slot of its trail and counts the point, as `ParticleStore3D::sampleTrails` does once the clock of the trails passes the time between two points.
void main() {
    uint index = gl_GlobalInvocationID.x;
    if (index >= state_words[kCount]) {
        return;
    }

    vec3 position = uintBitsToFloat(particles_list[index * 5u].xyz);
    uint word = trail_word(index, step_counts().z);
    trail_values[word] = position.x;
    trail_values[word + 1u] = position.y;
    trail_values[word + 2u] = position.z;
    particles_list[index * 5u + 4u].w = count_trail_point(particles_list[index * 5u + 4u].w);
}
@end

@cs particles3d_keys_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) readonly buffer particles3d_particles {
    uvec4 particles_list[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint state_words[];
};

layout(binding=2) writeonly buffer particles3d_keys {
    float keys_list[];
};

layout(binding=3) writeonly buffer particles3d_order {
    uint order_list[];
};

// Writes how far each particle is from the viewer, squared, and its number, which the sort of the frame orders from the farthest on, with a distance below 0 for the places past the live particles.
void main() {
    uint index = gl_GlobalInvocationID.x;
    if (index >= spawn_counts().z) {
        return;
    }

    vec3 toward = uintBitsToFloat(particles_list[index * 5u].xyz) - step_viewer.xyz;
    keys_list[index] = index < state_words[kCount] ? dot(toward, toward) : -1.0;
    order_list[index] = index;
}
@end

@cs particles3d_gather_cs
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) readonly buffer particles3d_from {
    uvec4 particles_list[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint state_words[];
};

layout(binding=2) readonly buffer particles3d_order {
    uint order_list[];
};

layout(binding=3) writeonly buffer particles3d_to {
    uvec4 gathered_list[];
};

// Lays the live particles out in the order of the sort, in the buffer that the next compaction overwrites.
void main() {
    uint index = gl_GlobalInvocationID.x;
    if (index >= min(spawn_counts().z, state_words[kCount])) {
        return;
    }

    uint from = order_list[index];
    for (uint part = 0u; part < 5u; ++part) {
        gathered_list[index * 5u + part] = particles_list[from * 5u + part];
    }
}
@end

@cs particles3d_copies_cs
#define HAYLEN_COPIES_BINDING 3
@include_block particles3d_record
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) readonly buffer particles3d_particles {
    uvec4 particles_list[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint state_words[];
};

@include_block particles3d_inputs_buffer
@include_block haylen_copies3d
@include_block particles3d_reading
@include_block particles3d_load

float particle_angle(Particle3D particle) {
    float angle_step = setting(kRotationStep);
    float turned = particle.rotation / max(angle_step, 1e-20);
    return angle_step > 0.0 ? sign(turned) * floor(abs(turned) + 0.5) * angle_step : particle.rotation;
}

// The frame of a particle as the corner and the size of its region, or no region without frames, as `ParticleLook3D::getFrame` picks it.
vec4 particle_frame(Particle3D particle) {
    uint count = setting_word(kFrames);
    if (count == 0u) {
        return vec4(0.0);
    }

    uint played = uint(min(particle.age * setting(kFrameRate), 1.0e9));
    uint mode = setting_word(kFrameMode);
    uint frame = mode == 0u ? min(uint(life_of(particle) * float(count)), count - 1u) : (mode == 1u ? played % count : (mode == 2u ? (particle.frame + played) % count : particle.frame % count));
    return color_of(int(setting_word(kFrames + 1)) + int(frame) * 4);
}

// The axes of a quad, which hold what the surface of the particles turns it by, as `EmitterView3D::placeQuad` lays them out.
mat3 quad_axes(Particle3D particle, vec2 extent, vec3 motion) {
    uint facing = setting_word(kFacing);
    if (facing == kFacingVelocity) {
        float speed = length(motion);
        vec3 along = speed > 0.0 ? motion / speed : vec3(0.0, 1.0, 0.0);
        vec3 aside = normalize(cross(abs(along.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0), along));
        return mat3(along * (extent.x + speed * setting(kStretch)), aside * extent.y, cross(along, aside) * extent.y);
    }

    float angle = particle_angle(particle);
    float c = cos(angle);
    float s = sin(angle);
    if (facing == kFacingHorizontal) {
        return mat3(vec3(c, 0.0, -s) * extent.x, vec3(-s, 0.0, -c) * extent.y, vec3(0.0, extent.y, 0.0));
    }

    return mat3(vec3(c, s, 0.0) * extent.x, vec3(-s, c, 0.0) * extent.y, vec3(length(extent)));
}

// The axes of a mesh, turned along its motion or around its own axis, as `EmitterView3D::placeMesh` turns it.
mat3 mesh_axes(Particle3D particle, vec2 extent) {
    float angle = particle_angle(particle);
    float c = cos(angle);
    float s = sin(angle);
    if (setting_word(kFacing) == kFacingVelocity) {
        vec3 motion = to_world_direction(particle.velocity);
        float speed = length(motion);
        vec3 along = speed > 0.0 ? motion / speed : vec3(0.0, 0.0, -1.0);
        vec3 right = normalize(cross(along, abs(along.y) < 0.99 ? vec3(0.0, 1.0, 0.0) : vec3(1.0, 0.0, 0.0)));
        vec3 up = cross(right, along);
        return mat3((right * c + up * s) * extent.x, (up * c - right * s) * extent.y, -along * extent.y);
    }

    vec4 turn = vec4(particle.axis * sin(angle * 0.5), cos(angle * 0.5));
    vec3 right = to_world_direction(turn_by(turn, vec3(1.0, 0.0, 0.0)));
    vec3 up = to_world_direction(turn_by(turn, vec3(0.0, 1.0, 0.0)));
    return mat3(right * extent.x, up * extent.y, cross(right, up) * extent.y);
}

mat4 placed(mat3 axes, vec3 at) {
    return mat4(vec4(axes[0], 0.0), vec4(axes[1], 0.0), vec4(axes[2], 0.0), vec4(at, 1.0));
}

// Writes the copy of each live particle and clears the copies past them, since the batch draws as many as may live.
void main() {
    uint drawn = gl_GlobalInvocationID.x;
    uint count = state_words[kCount];
    if (drawn >= spawn_counts().z) {
        return;
    }

    if (drawn >= count) {
        haylen_clear_copy(drawn);
        return;
    }

    Particle3D particle = load_particle(has_flag(kNewestFirst) ? count - 1u - drawn : drawn);
    float size = size_at(particle, life_of(particle));
    vec2 extent = vec2(size * particle.aspect, size);
    vec3 velocity_now = eased_velocity(particle);
    mat3 axes = has_flag(kDrawsMesh) ? mesh_axes(particle, extent) : quad_axes(particle, extent, to_world_direction(velocity_now));

    // A particle was where its velocity brought it from, or where it was born when it is younger than the frame.
    vec3 earlier = particle.position - velocity_now * min(step_viewer.w, particle.age);
    vec3 before = has_flag(kLocalSpace) ? before_place.xyz + turn_by(before_turn, earlier) : earlier;
    vec4 custom_data = particle_frame(particle);
    custom_data.x += has_flag(kDrawsMesh) ? 0.0 : float(setting_word(kFacing));
    haylen_write_copy(drawn, placed(axes, to_world(particle.position)), placed(axes, before), linear_color(particle_color(particle)), custom_data, float(drawn % 255u + 1u) / 255.0);
}
@end

@cs particles3d_ribbons_cs
@include_block particles3d_record
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=128) in;

layout(binding=0) readonly buffer particles3d_particles {
    uvec4 particles_list[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint state_words[];
};

@include_block particles3d_inputs_buffer

layout(binding=3) readonly buffer particles3d_trails {
    float trail_values[];
};

layout(binding=4) writeonly buffer particles3d_vertices {
    float vertex_values[];
};

@include_block particles3d_reading
@include_block particles3d_load
@include_block particles3d_trail_points
@include_block particles_trail_color

// The point of the ribbon of a particle in the space of the particles, from the particle at 0 through the points of its trail, the newest first.
vec3 ribbon_point(uint index, vec3 head, uint point) {
    if (point == 0u) {
        return head;
    }

    uint word = trail_word(index, trail_slot(point - 1u));
    return vec3(trail_values[word], trail_values[word + 1u], trail_values[word + 2u]);
}

// The way from the point behind to the point ahead, which skips the points that lie on this one, as `RibbonMesh3D::getDirection` does.
vec3 ribbon_way(uint index, vec3 head, uint points, uint point) {
    vec3 here = ribbon_point(index, head, point);
    vec3 before = here;
    for (uint other = point; other > 0u && before == here; --other) {
        before = ribbon_point(index, head, other - 1u);
    }

    vec3 after = here;
    for (uint other = point + 1u; other <= points && after == here; ++other) {
        after = ribbon_point(index, head, other);
    }

    vec3 way = to_world_direction(before - after);
    float size = length(way);
    return size > 0.0 ? way / size : vec3(0.0, 0.0, -1.0);
}

// A vertex as an interleaved mesh of positions, normals, tangents, texture coordinates and colors holds it.
void write_vertex(uint vertex, vec3 position, vec4 tangent, vec2 uv, vec4 color) {
    float values[16] = float[16](position.x, position.y, position.z, 0.0, 1.0, 0.0, tangent.x, tangent.y, tangent.z, tangent.w, uv.x, uv.y, color.r, color.g, color.b, color.a);
    for (uint value = 0u; value < 16u; ++value) {
        vertex_values[vertex * 16u + value] = values[value];
    }
}

// Writes the pair of vertices of one point of the ribbon of a particle on the line of its trail, as `RibbonMesh3D` writes them, where the surface of the trails turns the ribbon toward the camera. The points past a trail lie on its last one and the ribbons past the live particles on the origin, so their triangles cover nothing.
void main() {
    uint id = gl_GlobalInvocationID.x;
    uint row = step_counts().w + 1u;
    uint index = id / row;
    if (index >= spawn_counts().z) {
        return;
    }

    if (index >= state_words[kCount]) {
        write_vertex(id * 2u, vec3(0.0), vec4(0.0), vec2(0.0), vec4(0.0));
        write_vertex(id * 2u + 1u, vec3(0.0), vec4(0.0), vec2(0.0), vec4(0.0));
        return;
    }

    Particle3D particle = load_particle(index);
    uint points = trail_points(particle.flags);
    uint point = min(id % row, points);
    vec3 at = to_world(ribbon_point(index, particle.position, point));
    float place = float(point) / float(step_counts().w);
    float half_width = mix(setting(kTrailWidths), setting(kTrailWidths + 1), place) * step_place.w * 0.5;
    vec4 tangent = vec4(ribbon_way(index, particle.position, points, point), half_width);
    vec4 color = linear_color(trail_color(place) * particle_color(particle));
    write_vertex(id * 2u, at, tangent, vec2(place, 0.0), color);
    write_vertex(id * 2u + 1u, at, tangent, vec2(place, 1.0), color);
}
@end

@cs particles3d_lights_cs
@include_block particles3d_record
@include_block particles3d_params
@include_block particles3d_settings
layout(local_size_x=64) in;

layout(binding=0) readonly buffer particles3d_particles {
    uvec4 particles_list[];
};

@include_block particles3d_state_buffer
@include_block particles3d_inputs_buffer
@include_block particles3d_reading
@include_block particles3d_load

// Writes where the particles that shine are, spread over all of them, with their color, which the CPU reads back for the lights of the world.
void main() {
    uint light = gl_GlobalInvocationID.x;
    uint count = state_words[kCount];
    uint most = min(setting_word(kLights), count);
    if (light >= setting_word(kLights)) {
        return;
    }

    int word = int(setting_word(kReports)) + int(light) * kReportWords;
    vec4 color = vec4(0.0);
    vec3 at = vec3(0.0);
    if (light < most) {
        Particle3D particle = load_particle(uint(float(light) * (float(count) / float(most))));
        color = particle_color(particle);
        at = to_world(particle.position);
    }

    state_words[word] = floatBitsToUint(at.x);
    state_words[word + 1] = floatBitsToUint(at.y);
    state_words[word + 2] = floatBitsToUint(at.z);
    state_words[word + 3] = floatBitsToUint(color.r);
    state_words[word + 4] = floatBitsToUint(color.g);
    state_words[word + 5] = floatBitsToUint(color.b);
    state_words[word + 6] = floatBitsToUint(color.a);
}
@end

@program particles3d_clear particles3d_clear_cs
@program particles3d_shift particles3d_shift_cs
@program particles3d_shift_trails particles3d_shift_trails_cs
@program particles3d_plan particles3d_plan_cs
@program particles3d_simulate particles3d_simulate_cs
@program particles3d_mark particles3d_mark_cs
@program particles3d_scan particles3d_scan_cs
@program particles3d_compact particles3d_compact_cs
@program particles3d_compact_trails particles3d_compact_trails_cs
@program particles3d_spawn particles3d_spawn_cs
@program particles3d_burst_plan particles3d_burst_plan_cs
@program particles3d_births_plan particles3d_births_plan_cs
@program particles3d_births particles3d_births_cs
@program particles3d_sample particles3d_sample_cs
@program particles3d_keys particles3d_keys_cs
@program particles3d_gather particles3d_gather_cs
@program particles3d_copies particles3d_copies_cs
@program particles3d_ribbons particles3d_ribbons_cs
@program particles3d_lights particles3d_lights_cs
