// The particles of 3D that an emitter simulates on the GPU, which the kernels of the engine and the kernels of the modules of plugins include. The block `particles3d_record` declares the record of a particle with the words that a buffer of particles keeps it in, and the block `particles3d_module` declares what the kernel of a module reads and writes: the particles of its emitter, which hold the live particles from the first record on in the order they were born, the count of the live particles in the first word of the state, and the step of the update. A module kernel runs in workgroups of 128 invocations, one invocation for each particle, and reads and writes the particles with `particles3d_load` and `particles3d_store`, as `docs/3d/particles.md` describes. The block `particles3d_options` declares the options of a module that takes any, which `particles3d_option` reads by their places.
@block particles3d_record
// A particle: its position in meters, in the world or relative to the emitter for an emitter in local space, its age in seconds, its velocity in meters per second, its lifetime in seconds, its sizes at birth and at the end of its life, its rotation and its spin in radians, its radial and tangential accelerations, the aspect of its width, the axis of length 1 that its mesh turns around, its tint, which may be brighter than white, the frame it starts on, and its flags, where the first bit marks a particle that stuck and the second one a particle that hit something in this step.
struct Particle3D {
    vec3 position;
    float age;
    vec3 velocity;
    float lifetime;
    float start_size;
    float end_size;
    float rotation;
    float spin;
    float radial;
    float tangential;
    float aspect;
    vec3 axis;
    vec4 tint;
    uint frame;
    uint flags;
};

// A direction of length 1 as the two numbers of the octahedron that it points through, and back.
vec2 particles3d_fold(vec3 direction) {
    vec2 folded = direction.xy / (abs(direction.x) + abs(direction.y) + abs(direction.z));
    vec2 side = vec2(folded.x >= 0.0 ? 1.0 : -1.0, folded.y >= 0.0 ? 1.0 : -1.0);
    return direction.z >= 0.0 ? folded : (1.0 - abs(folded.yx)) * side;
}

vec3 particles3d_unfold(vec2 folded) {
    vec3 direction = vec3(folded, 1.0 - abs(folded.x) - abs(folded.y));
    vec2 side = vec2(folded.x >= 0.0 ? 1.0 : -1.0, folded.y >= 0.0 ? 1.0 : -1.0);
    direction.xy = direction.z >= 0.0 ? direction.xy : (1.0 - abs(folded.yx)) * side;
    return normalize(direction);
}

// A particle lies in five words of four in a buffer of particles, with the floats as their bits, the axis folded into two numbers of 16 bits and the tint as four floats of 16 bits.
Particle3D particles3d_unpack(uvec4 first, uvec4 second, uvec4 third, uvec4 fourth, uvec4 fifth) {
    Particle3D particle;
    particle.position = uintBitsToFloat(first.xyz);
    particle.age = uintBitsToFloat(first.w);
    particle.velocity = uintBitsToFloat(second.xyz);
    particle.lifetime = uintBitsToFloat(second.w);
    particle.start_size = uintBitsToFloat(third.x);
    particle.end_size = uintBitsToFloat(third.y);
    particle.rotation = uintBitsToFloat(third.z);
    particle.spin = uintBitsToFloat(third.w);
    particle.radial = uintBitsToFloat(fourth.x);
    particle.tangential = uintBitsToFloat(fourth.y);
    particle.aspect = uintBitsToFloat(fourth.z);
    particle.axis = particles3d_unfold(unpackSnorm2x16(fourth.w));
    particle.tint = vec4(unpackHalf2x16(fifth.x), unpackHalf2x16(fifth.y));
    particle.frame = fifth.z;
    particle.flags = fifth.w;
    return particle;
}

// The words of the part of a particle, from 0 to 4, as `particles3d_unpack` reads them.
uvec4 particles3d_part(Particle3D particle, int part) {
    if (part == 0) {
        return floatBitsToUint(vec4(particle.position, particle.age));
    }

    if (part == 1) {
        return floatBitsToUint(vec4(particle.velocity, particle.lifetime));
    }

    if (part == 2) {
        return floatBitsToUint(vec4(particle.start_size, particle.end_size, particle.rotation, particle.spin));
    }

    if (part == 3) {
        return uvec4(floatBitsToUint(vec3(particle.radial, particle.tangential, particle.aspect)), packSnorm2x16(particles3d_fold(particle.axis)));
    }

    return uvec4(packHalf2x16(particle.tint.rg), packHalf2x16(particle.tint.ba), particle.frame, particle.flags);
}
@end

@block particles3d_module
@include_block particles3d_record

// The seconds of the update and the position of the emitter in the space of its particles, which is the origin for an emitter in local space.
layout(binding=0) uniform particles3d_step {
    vec4 particles3d_update;
};

layout(binding=0) buffer particles3d_particles {
    uvec4 particles3d_list[];
};

layout(binding=1) readonly buffer particles3d_state {
    uint particles3d_words[];
};

float particles3d_delta_seconds() {
    return particles3d_update.x;
}

vec3 particles3d_center() {
    return particles3d_update.yzw;
}

uint particles3d_count() {
    return particles3d_words[0];
}

Particle3D particles3d_load(uint index) {
    uint first = index * 5u;
    return particles3d_unpack(particles3d_list[first], particles3d_list[first + 1u], particles3d_list[first + 2u], particles3d_list[first + 3u], particles3d_list[first + 4u]);
}

void particles3d_store(uint index, Particle3D particle) {
    for (int part = 0; part < 5; ++part) {
        particles3d_list[index * 5u + uint(part)] = particles3d_part(particle, part);
    }
}
@end

@block particles3d_options
// The options that the emitter gives the module, in the order that the module declares them, each with its numbers from `x` on.
layout(binding=1) uniform particles3d_options {
    vec4 particles3d_option_list[16];
};

vec4 particles3d_option(int index) {
    return particles3d_option_list[index];
}
@end
