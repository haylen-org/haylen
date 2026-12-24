// What the kernels of the particles of 2D and of 3D share, whatever the dimension: the words of the state of an emitter, the reading of its settings, the random numbers, the curves and the colors over the life, the rings and the colors of the trails, the firings of the sub-emitters, the scan of a workgroup and the programs that count and plan. A package declares its buffers as `state_words`, `argument_words`, `inputs_words` and `parent_words`, names the places of its settings, of its flags and of its arguments with the names that these blocks read, gives the words of a step through `step_counts`, `step_births` and `spawn_counts`, with the seconds of the step in `step_update.x`, and then pastes the blocks in.
@block particles_words
// The words of the state: the count of the live particles, the ones the last compaction kept, the ones the last spawn made and how many of them the first request made, every particle the emitter spawned and the count before the last spawn, the count before the step, where the two regions of the trails, the sums of the workgroups, the records of the sub-emitters and the counts of the records lie, with the most workgroups and the count of the sub-emitters, which the emitter writes once, and for each sub-emitter the records that the step fires and the records that the births fire after them.
const int kCount = 0;
const int kKept = 1;
const int kMade = 2;
const int kMadeFirst = 3;
const int kSpawned = 4;
const int kSpawnedBefore = 5;
const int kPrevious = 6;
const int kTrails = 7;
const int kBlocks = 8;
const int kGroups = 9;
const int kRecords = 10;
const int kSubCount = 11;
const int kTriggerCounts = 12;

// The flags of a particle.
const uint kStuck = 1u;
const uint kHit = 2u;
const uint kTrailShift = 8u;

// The triggers of the sub-emitters, in the order of their enum, and the phases of a step that fire them: the lives, the hits and the deaths of the step, then the births.
const uint kTriggerBirth = 0u;
const uint kTriggerDeath = 1u;
const uint kTriggerCollision = 2u;
const uint kTriggerAlive = 3u;
const uint kPhaseStep = 0u;
const uint kPhaseBirth = 1u;

const float kTau = 6.2831853;
const float kPi = 3.1415927;
const int kCurveSamples = 64;
const int kSubEmitterWords = 12;
@end

@block particles_reading
float setting(int index) {
    return uintBitsToFloat(inputs_words[index]);
}

uint setting_word(int index) {
    return inputs_words[index];
}

vec2 setting_pair(int index) {
    return vec2(setting(index), setting(index + 1));
}

bool has_flag(uint flag) {
    return (setting_word(kFlags) & flag) != 0u;
}

// The random numbers of a step come from the seed of the step and the place of the invocation, so every invocation draws its own sequence.
uint hash_word(uint value) {
    uint state = value * 747796405u + 2891336453u;
    uint word = ((state >> ((state >> 28u) + 4u)) ^ state) * 277803737u;
    return (word >> 22u) ^ word;
}

uint next_word(inout uint seed) {
    seed = hash_word(seed);
    return seed;
}

float next_float(inout uint seed) {
    return float(next_word(seed) >> 8u) / 16777216.0;
}

float next_range(inout uint seed, float low, float high) {
    return low + (high - low) * next_float(seed);
}

float pick(inout uint seed, int index) {
    float low = setting(index);
    float high = setting(index + 1);
    return low == high ? low : next_range(seed, low, high);
}

uint pick_count(inout uint seed, uint low, uint high) {
    return low == high ? low : low + next_word(seed) % (high - low + 1u);
}
@end

@block particles_life
// The curves of the emitter come as 64 samples from the start to the end of the life, between which the curve runs straight.
float curve_at(int index, float life) {
    int first = int(setting_word(index));
    float place = clamp(life, 0.0, 1.0) * float(kCurveSamples - 1);
    int low = min(int(place), kCurveSamples - 2);
    float low_value = setting(first + low);
    return low_value + (setting(first + low + 1) - low_value) * (place - float(low));
}

float ease_down(int curve, uint flag, float life) {
    return has_flag(flag) ? 1.0 - curve_at(curve, life) : 1.0;
}

vec4 unpack_color(uint packed) {
    return unpackUnorm4x8(packed);
}

vec4 color_of(int first) {
    return vec4(setting(first), setting(first + 1), setting(first + 2), setting(first + 3));
}

// The color over the life, as the emitters blend it on the CPU.
vec4 color_at(float life) {
    int count = int(setting_word(kColors));
    int first = int(setting_word(kColors + 1));
    if (count == 1) {
        return color_of(first);
    }

    float progress = clamp(life, 0.0, 1.0);
    bool steps = has_flag(kColorSteps);
    int times = int(setting_word(kColorTimes));
    if (times == 0) {
        if (steps) {
            return color_of(first + 4 * min(int(progress * float(count)), count - 1));
        }

        float scaled = progress * float(count - 1);
        int index = min(int(scaled), count - 2);
        return mix(color_of(first + 4 * index), color_of(first + 4 * index + 4), scaled - float(index));
    }

    int after = 0;
    while (after < count && setting(times + after) <= progress) {
        after += 1;
    }

    if (after == 0) {
        return color_of(first);
    }

    int index = after - 1;
    if (index + 1 >= count || steps) {
        return color_of(first + 4 * index);
    }

    float span = setting(times + index + 1) - setting(times + index);
    return span > 0.0 ? mix(color_of(first + 4 * index), color_of(first + 4 * index + 4), (progress - setting(times + index)) / span) : color_of(first + 4 * index + 4);
}
@end

@block particles_trails
// The trail of a particle holds a ring of as many points as the fourth word of the step counts. Every sample writes the points of all the particles at the slot in the third word, so that slot holds the newest point, and the flags of a particle count its points.
uint trail_points(uint flags) {
    return (flags >> kTrailShift) & 0xFFu;
}

uint count_trail_point(uint flags) {
    uint points = min(trail_points(flags) + 1u, step_counts().w);
    return (flags & ~(0xFFu << kTrailShift)) | (points << kTrailShift);
}

// The slot of a point, from the newest one at 0.
uint trail_slot(uint point) {
    uint length_value = step_counts().w;
    return (step_counts().z + length_value - point) % length_value;
}
@end

@block particles_trail_color
// The color of a trail at a place from its head at 0 to its tail at 1.
vec4 trail_color(float place) {
    int count = int(setting_word(kTrailColors));
    int first = int(setting_word(kTrailColors + 1));
    if (count == 1) {
        return color_of(first);
    }

    float scaled = clamp(place, 0.0, 1.0) * float(count - 1);
    int index = min(int(scaled), count - 2);
    return mix(color_of(first + 4 * index), color_of(first + 4 * index + 4), scaled - float(index));
}
@end

@block particles_firing
// What a particle fires of a sub-emitter in one phase of a step: how many times, how long ago for a firing at one moment or over how many seconds they spread, the room of the sub-emitter and the random sequence that picks each count.
struct Firing {
    uint times;
    float lived;
    float spread;
    uint capacity;
    uint seed;
};

// Begins the firings of the sub-emitter for the particle at the index in the phase: a hit, every firing of the life of a particle that the step spreads along the way it went, and a death in the step, or a birth, which was the given seconds ago whatever age a hit or the bounds gave the particle since then. The seed of each particle and sub-emitter is the same in both dispatches of a phase.
Firing begin_firing(int sub, uint flags, float age, float lifetime, float since_birth, uint index, uint phase) {
    int at = int(setting_word(kSubEmitters + 1)) + sub * kSubEmitterWords;
    uint kind = setting_word(at);
    Firing firing;
    firing.times = 0u;
    firing.lived = 0.0;
    firing.spread = 0.0;
    firing.capacity = setting_word(at + 7);
    firing.seed = hash_word(step_counts().y ^ hash_word(index * 2u + phase) ^ hash_word(uint(sub) + 0x9E3779B9u));
    if (phase == kPhaseBirth) {
        // A newborn particle that hit a surface since it was born fires its hit too, since the next step forgets it.
        bool hit = kind == kTriggerCollision && (flags & kHit) != 0u;
        firing.times = kind == kTriggerBirth || hit ? 1u : 0u;
        firing.lived = hit ? 0.0 : since_birth;
    } else if (kind == kTriggerCollision) {
        firing.times = (flags & kHit) != 0u ? 1u : 0u;
    } else if (kind == kTriggerDeath) {
        firing.times = age >= lifetime ? 1u : 0u;
    } else if (kind == kTriggerAlive) {
        // The firings of a step spread over it along the way the particle went, so a fast particle leaves a stream instead of a clump every frame.
        float due = setting(at + 3) * step_update.x + next_float(firing.seed);
        firing.times = due < float(firing.capacity) ? uint(due) : firing.capacity;
        firing.spread = step_update.x;
    }

    return firing;
}

// Picks how many particles the next firing asks for, none for one that its probability leaves out.
uint next_firing(inout Firing firing, int sub) {
    int at = int(setting_word(kSubEmitters + 1)) + sub * kSubEmitterWords;
    float probability = setting(at + 4);
    if (probability < 1.0 && !(next_float(firing.seed) < probability)) {
        return 0u;
    }

    return pick_count(firing.seed, setting_word(at + 1), setting_word(at + 2));
}

// The seconds since the firing of the number, which its particles lived already.
float firing_age(Firing firing, uint repeat) {
    return firing.spread > 0.0 ? firing.spread * float(firing.times - 1u - repeat) / float(firing.times) : firing.lived;
}
@end

@block particles_scan
// The workgroups of 128 invocations that scan their values, where each invocation of the workgroup reaches every call.
shared uint scan_values[128];

// Leaves in `scan_values` the sum of the values of each invocation and of the invocations before it in the workgroup.
void scan_inclusive(uint value) {
    uint local = gl_LocalInvocationID.x;
    scan_values[local] = value;
    barrier();
    for (uint step = 1u; step < 128u; step <<= 1u) {
        uint before = local >= step ? scan_values[local - step] : 0u;
        barrier();
        scan_values[local] += before;
        barrier();
    }
}

// Returns the sum of the values of the invocations before this one in the workgroup, and the sum of every value in `total`.
uint scan_workgroup(uint value, out uint total) {
    scan_inclusive(value);
    total = scan_values[127];
    uint inclusive = scan_values[gl_LocalInvocationID.x];
    barrier();
    return inclusive - value;
}

uint sum_workgroup(uint value) {
    scan_inclusive(value);
    uint total = scan_values[127];
    barrier();
    return total;
}

uint group_count(uint count) {
    return (count + 127u) / 128u;
}

// The place of the sum of a workgroup of an array of sums, where the first array counts the particles that live and each other one the records of a sub-emitter.
int block_of(int array, uint group) {
    return int(state_words[kBlocks]) + array * int(state_words[kGroups]) + int(group);
}
@end

@block particles_clear_main
// Ends every particle of the emitter and the records of its sub-emitters, in the order of the dispatches of the frame, and for a restart numbers the next particle as the first one, as the emitter on the CPU counts the particles it spawned from a restart on.
void main() {
    state_words[kCount] = 0u;
    state_words[kKept] = 0u;
    state_words[kMade] = 0u;
    state_words[kMadeFirst] = 0u;
    state_words[kPrevious] = 0u;
    if (step_births().w != 0u) {
        state_words[kSpawned] = 0u;
        state_words[kSpawnedBefore] = 0u;
    }

    for (uint sub = 0u; sub < state_words[kSubCount]; ++sub) {
        state_words[kTriggerCounts + int(sub) * 2] = 0u;
        state_words[kTriggerCounts + int(sub) * 2 + 1] = 0u;
    }
}
@end

@block particles_plan_main
void main() {
    uint count = state_words[kCount];
    state_words[kPrevious] = count;
    argument_words[kParticleGroups] = (count + 127u) / 128u;
    argument_words[kParticleGroups + 1] = 1u;
    argument_words[kParticleGroups + 2] = 1u;
}
@end

@block particles_scan_main
// Turns the sums of the workgroups of each array into where each workgroup starts, the count of the records of each sub-emitter, capped by its room, where a step clears the records that the births of the last step counted, and after a step the particles that the compaction keeps and the ones that the emission makes, in the order of its requests.
void main() {
    uint local = gl_LocalInvocationID.x;
    bool births = step_births().w != 0u;
    uint groups = group_count(births ? state_words[kMade] : state_words[kPrevious]);
    uint per = (groups + 127u) / 128u;
    uint first = min(local * per, groups);
    uint last = min(first + per, groups);
    int subs = int(setting_word(kSubEmitters));
    uint kept = 0u;
    for (int array = births ? 1 : 0; array <= subs; ++array) {
        uint sum = 0u;
        for (uint group = first; group < last; ++group) {
            sum += state_words[block_of(array, group)];
        }

        // The records that the births fire follow the records of the step.
        int counts = kTriggerCounts + (array - 1) * 2;
        uint after = births ? state_words[counts] : 0u;
        uint total;
        uint start = scan_workgroup(sum, total) + after;
        for (uint group = first; group < last; ++group) {
            uint value = state_words[block_of(array, group)];
            state_words[block_of(array, group)] = start;
            start += value;
        }

        if (array == 0) {
            kept = total;
        } else if (local == 0u) {
            int at = int(setting_word(kSubEmitters + 1)) + (array - 1) * kSubEmitterWords;
            state_words[births ? counts + 1 : counts] = min(total, setting_word(at + 7));
            if (!births) {
                state_words[counts + 1] = 0u;
            }
        }
    }

    if (births || local != 0u) {
        return;
    }

    uint room = setting_word(kMaxParticles) - min(kept, setting_word(kMaxParticles));
    uint made_first = min(spawn_counts().x, room);
    uint made = made_first + min(spawn_counts().y, room - made_first);
    uint count = kept + made;
    state_words[kKept] = kept;
    state_words[kMade] = made;
    state_words[kMadeFirst] = made_first;
    state_words[kSpawnedBefore] = state_words[kSpawned];
    state_words[kSpawned] += made;
    state_words[kCount] = count;
    argument_words[kBirthGroups] = group_count(made);
    argument_words[kBirthGroups + 1] = 1u;
    argument_words[kBirthGroups + 2] = 1u;
    argument_words[kLiveGroups] = group_count(count);
    argument_words[kLiveGroups + 1] = 1u;
    argument_words[kLiveGroups + 2] = 1u;
}
@end

@block particles_burst_plan_main
// Plans a burst that the app asks for between two steps after the particles that live, as many as the room takes, which the spawn makes as it makes the emission of a step. The records that the last step fired went to the sub-emitters already, so the burst starts the records of its sub-emitters again.
void main() {
    uint capacity = step_births().z;
    uint count = state_words[kCount];
    uint made = min(spawn_counts().x, capacity - min(count, capacity));
    state_words[kKept] = count;
    state_words[kMade] = made;
    state_words[kMadeFirst] = made;
    state_words[kSpawnedBefore] = state_words[kSpawned];
    state_words[kSpawned] += made;
    state_words[kCount] = count + made;
    for (uint sub = 0u; sub < state_words[kSubCount]; ++sub) {
        state_words[kTriggerCounts + int(sub) * 2] = 0u;
        state_words[kTriggerCounts + int(sub) * 2 + 1] = 0u;
    }

    argument_words[kBirthGroups] = (made + 127u) / 128u;
    argument_words[kBirthGroups + 1] = 1u;
    argument_words[kBirthGroups + 2] = 1u;
    argument_words[kLiveGroups] = (count + made + 127u) / 128u;
    argument_words[kLiveGroups + 1] = 1u;
    argument_words[kLiveGroups + 2] = 1u;
}
@end

@block particles_births_plan_main
// Plans the births of a sub-emitter from the records of its parent, which the step and the births of the parent wrote, as many as its room takes. The records that its own step fired went to its sub-emitters already, so its births start the records of its sub-emitters again.
void main() {
    uint capacity = step_births().z;
    uint records = min(parent_words[step_births().x] + parent_words[step_births().x + 1u], capacity);
    uint count = state_words[kCount];
    uint made = min(records, capacity - min(count, capacity));
    state_words[kKept] = count;
    state_words[kMade] = made;
    state_words[kMadeFirst] = made;
    state_words[kSpawnedBefore] = state_words[kSpawned];
    state_words[kSpawned] += made;
    state_words[kCount] = count + made;
    for (uint sub = 0u; sub < state_words[kSubCount]; ++sub) {
        state_words[kTriggerCounts + int(sub) * 2] = 0u;
    }

    argument_words[kBirthGroups] = (made + 127u) / 128u;
    argument_words[kBirthGroups + 1] = 1u;
    argument_words[kBirthGroups + 2] = 1u;
    argument_words[kLiveGroups] = (count + made + 127u) / 128u;
    argument_words[kLiveGroups + 1] = 1u;
    argument_words[kLiveGroups + 2] = 1u;
}
@end
