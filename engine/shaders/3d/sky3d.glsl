// The sky queue of a 3D view, which draws behind its surfaces at the farthest depth, so only the pixels that no surface covers take it. The program `sky3d_image` shows the flat background image of the camera as light, fitted to the view, over the clear color, the program `sky3d_panorama` shows a panorama of the camera around the view, looking along the direction of each pixel into an equirectangular image of the whole turn or of the half turn in front, the program `sky3d_environment` shows the background of the environment of the view, its sky blurred by the roughness levels of its reflection cube, the program `sky3d_ground` shows such a background whose lower half lies on a ground that the camera moves over, and the program `sky3d_bodies` shows the background of an environment whose sky holds the sun and the moon of the world, a gradient or an atmosphere, with the stars of the night of an atmosphere. The program `sky3d_depth` draws first in a view whose background has a depth, which it writes into the depth of the view with the background image, so the surfaces behind what the image shows hide behind it. The program `sky3d_fog` draws last and lays the fog of the view in front of the background, whatever drew it. Every program also compiles with `stereo` for a view of two eyes that a pass of two views draws at once, where each eye looks at the environment and the panorama through its own matrix and shows its own background image with its own depth, reading the half of its eye of a stereo image.
@include haylen/3d/draw3d.glsl
@include haylen/3d/tone3d.glsl
@include haylen/3d/air3d.glsl
@include haylen/3d/media3d.glsl
@include haylen/3d/skyground3d.glsl
@include haylen/3d/clouds3d.glsl
@include haylen/noise.glsl

@feature stereo HAYLEN_STEREO
@feature clouds HAYLEN_CLOUDS

@block sky3d_show
// The light of a texel of the background image. The settings: the factor of the light, which holds the intensity and the exposure, 1 for a view of 8 bits, which keeps its light compressed, 1 for an image that the fit contains, and 1 for an image of sRGB values that the sampler does not decode. The fourth number of the pixels is 1 for a view whose format holds no light below 0. The image draws premultiplied by its alpha over the clear color.
vec4 sky3d_light(vec4 texel, vec4 settings, vec4 pixels) {
    vec3 light = settings.w > 0.5 ? haylen_decode_srgb(texel.rgb) : texel.rgb;
    light = min(light * settings.x, vec3(kHaylenBrightestLight));
    if (pixels.w > 0.5) {
        light = haylen_fit_gamut(light, vec3(0.2126, 0.7152, 0.0722));
    }
    if (settings.y > 0.5) {
        light = light / (1.0 + light);
    }
    return vec4(light * texel.a, texel.a);
}

// The texture coordinates of the image of a background at a point of the view, from 0 at the top-left to 1 at the bottom-right, through the rows of a 2D affine transform.
vec2 sky3d_place(vec4 across, vec4 down, vec2 point) {
    return vec2(dot(across.xyz, vec3(point, 1.0)), dot(down.xyz, vec3(point, 1.0)));
}

bool sky3d_outside(vec2 uv) {
    return any(lessThan(uv, vec2(0.0))) || any(greaterThan(uv, vec2(1.0)));
}

// The coordinates of the half of a stereo image that an eye reads, from coordinates of 0 to 1 over the image of one eye. The settings of the eye: the layout, 0 for one image, 1 side by side and 2 top and bottom, then the eye, 0 for the left eye and 1 for the right. The coordinates stay half a texel inside the half of the eye along the cut, so the filter never mixes in the image of the other eye.
vec2 sky3d_eye_half(vec4 stereo, vec2 uv, vec2 texels) {
    if (stereo.x > 1.5) {
        float inset = 1.0 / texels.y;
        return vec2(uv.x, (clamp(uv.y, inset, 1.0 - inset) + stereo.y) * 0.5);
    }
    if (stereo.x > 0.5) {
        float inset = 1.0 / texels.x;
        return vec2((clamp(uv.x, inset, 1.0 - inset) + stereo.y) * 0.5, uv.y);
    }
    return uv;
}

// The scale that the half of an eye gives the slopes of the coordinates of one eye.
vec2 sky3d_half_scale(vec4 stereo) {
    return stereo.x > 1.5 ? vec2(1.0, 0.5) : (stereo.x > 0.5 ? vec2(0.5, 1.0) : vec2(1.0));
}
@end

@block sky3d_cube
layout(binding=0) uniform textureCube environment_cube;
layout(binding=0) uniform sampler environment_sampler;

// The light of the sky along a direction of the world, which the quaternion turns into the cube, with the settings of `sky3d_environment_fs`.
vec4 sky3d_cube_light(vec3 direction, vec4 turn, vec4 settings) {
    vec3 turned = direction + 2.0 * cross(turn.xyz, cross(turn.xyz, direction) + turn.w * direction);
    vec3 light = min(textureLod(samplerCube(environment_cube, environment_sampler), turned, settings.z).rgb * settings.x, vec3(kHaylenBrightestLight));
    if (settings.w > 0.5) {
        light = haylen_fit_gamut(light, vec3(0.2126, 0.7152, 0.0722));
    }
    if (settings.y > 0.5) {
        light = light / (1.0 + light);
    }
    return vec4(light, 1.0);
}
@end

@block sky3d_vertex
@requires multiview feature=stereo
layout(binding=1) uniform haylen_sky3d_vs_params {
    // The farthest depth of the graphics API in its first number, and for a view of two eyes the matrix of each eye that the vertex stage of the environment reads in the place of `to_world` of the block of its fragment stage.
    vec4 far_depth;
#ifdef HAYLEN_STEREO
    mat4 eye_to_world[2];
#endif
};

// A single triangle covers the view at the farthest depth.
vec4 sky3d_corner() {
    vec2 corner = vec2(float((gl_VertexIndex << 1) & 2), float(gl_VertexIndex & 2));
    return vec4(corner * 2.0 - 1.0, far_depth.x, 1.0);
}
@end

@vs sky3d_vs
@include_block sky3d_vertex

#ifdef HAYLEN_STEREO
// The eye that draws the pixel, which picks the background of its eye.
flat out int sky_eye;
#endif

void main() {
    gl_Position = sky3d_corner();
#ifdef HAYLEN_STEREO
    sky_eye = int(gl_ViewIndex);
#endif
}
@end

@vs sky3d_environment_vs
@include_block sky3d_vertex

#ifdef HAYLEN_STEREO
// The point of the world on the near plane of the eye that each corner of the triangle shows, before the division by its w, which reaches each pixel exact, since the triangle lies at a w of 1.
out vec4 sky_near;
#endif

void main() {
    gl_Position = sky3d_corner();
#ifdef HAYLEN_STEREO
    sky_near = eye_to_world[gl_ViewIndex] * vec4(gl_Position.xy, 1.0, 1.0);
#endif
}
@end

@vs sky3d_panorama_vs
@include_block sky3d_vertex

#ifdef HAYLEN_STEREO
// The point of the world on the near plane of the eye that each corner of the triangle shows, before the division by its w, and the eye that draws the pixel, which picks the background of its eye.
out vec4 sky_near;
flat out int sky_eye;
#endif

void main() {
    gl_Position = sky3d_corner();
#ifdef HAYLEN_STEREO
    sky_near = eye_to_world[gl_ViewIndex] * vec4(gl_Position.xy, 1.0, 1.0);
    sky_eye = int(gl_ViewIndex);
#endif
}
@end

@fs sky3d_image_fs
// The rows of the 2D affine transform that takes a point of the view, from 0 at the top-left to 1 at the bottom-right, to the texture coordinates of the image of one eye, which holds the fit and the transform of the background, the settings and the pixels of `sky3d_light`, whose first two numbers are the size of the view, and the settings of the eye of `sky3d_eye_half`. A view of two eyes takes the rows and the settings of each eye, and the image of the second eye.
#ifdef HAYLEN_STEREO
layout(binding=0) uniform haylen_sky3d_image_params {
    vec4 eye_across[2];
    vec4 eye_down[2];
    vec4 eye_settings[2];
    vec4 pixels;
    vec4 eye_stereo[2];
};
layout(binding=1) uniform texture2D second_image;
layout(binding=1) uniform sampler second_sampler;
flat in int sky_eye;
#else
layout(binding=0) uniform haylen_sky3d_image_params {
    vec4 across;
    vec4 down;
    vec4 settings;
    vec4 pixels;
    vec4 stereo;
};
#endif
layout(binding=0) uniform texture2D background_image;
layout(binding=0) uniform sampler background_sampler;

out vec4 frag_color;

@include_block haylen_gamut3d
@include_block haylen_srgb
@include_block sky3d_show

void main() {
    vec2 point = gl_FragCoord.xy / pixels.xy;
#ifdef HAYLEN_STEREO
    vec4 across = eye_across[sky_eye];
    vec4 down = eye_down[sky_eye];
    vec4 settings = eye_settings[sky_eye];
#endif

    // The image is read before the bars of a contained image discard their pixels, so its lookup keeps the slopes of its texture coordinates in every pixel. Both images of a view of two eyes are read in every pixel for the same reason, and the eye takes its own.
    vec2 uv = sky3d_place(across, down, point);
#ifdef HAYLEN_STEREO
    vec4 texel = texture(sampler2D(background_image, background_sampler), sky3d_eye_half(eye_stereo[0], uv, vec2(textureSize(sampler2D(background_image, background_sampler), 0))));
    vec4 second = texture(sampler2D(second_image, second_sampler), sky3d_eye_half(eye_stereo[1], uv, vec2(textureSize(sampler2D(second_image, second_sampler), 0))));
    texel = sky_eye == 0 ? texel : second;
#else
    vec4 texel = texture(sampler2D(background_image, background_sampler), sky3d_eye_half(stereo, uv, vec2(textureSize(sampler2D(background_image, background_sampler), 0))));
#endif
    if (settings.z > 0.5 && sky3d_outside(uv)) {
        discard;
    }

    frag_color = sky3d_light(texel, settings, pixels);
}
@end

@fs sky3d_depth_fs
// The image of the background as `sky3d_image_fs` takes it, whose third number of the pixels is 1 where the view shows the image and 0 where it keeps its clear color, the rows of the 2D affine transform that takes a point of the view to the texture coordinates of the depth, the terms of the projection that take a distance along the view to the depth of the graphics API, its numbers at the third column and the fourth column of its third and fourth rows, and the place of the depth: the farthest depth, and 1 for a graphics API whose depth runs from -1 to 1, which the depth range of the pass takes from 0 to 1. A view of two eyes takes the rows, the settings and the terms of each eye, and the image and the depth of the second eye. The depth reads the image of the view whole, while the image reads the half of its eye.
#ifdef HAYLEN_STEREO
layout(binding=0) uniform haylen_sky3d_depth_params {
    vec4 eye_across[2];
    vec4 eye_down[2];
    vec4 eye_settings[2];
    vec4 pixels;
    vec4 eye_stereo[2];
    vec4 eye_depth_across[2];
    vec4 eye_depth_down[2];
    vec4 eye_depth_terms[2];
    vec4 depth_place;
};
layout(binding=2) uniform texture2D second_image;
layout(binding=2) uniform sampler second_sampler;
layout(binding=3) uniform texture2D second_depth;
layout(binding=3) uniform sampler second_depth_sampler;
flat in int sky_eye;
#else
layout(binding=0) uniform haylen_sky3d_depth_params {
    vec4 across;
    vec4 down;
    vec4 settings;
    vec4 pixels;
    vec4 stereo;
    vec4 depth_across;
    vec4 depth_down;
    vec4 depth_terms;
    vec4 depth_place;
};
#endif
layout(binding=0) uniform texture2D background_image;
layout(binding=0) uniform sampler background_sampler;
layout(binding=1) uniform texture2D background_depth;
layout(binding=1) uniform sampler depth_sampler;

out vec4 frag_color;

@include_block haylen_gamut3d
@include_block haylen_srgb
@include_block sky3d_show

void main() {
    vec2 point = gl_FragCoord.xy / pixels.xy;
#ifdef HAYLEN_STEREO
    vec4 across = eye_across[sky_eye];
    vec4 down = eye_down[sky_eye];
    vec4 settings = eye_settings[sky_eye];
    vec4 depth_across = eye_depth_across[sky_eye];
    vec4 depth_down = eye_depth_down[sky_eye];
    vec4 depth_terms = eye_depth_terms[sky_eye];
#endif
    vec2 uv = sky3d_place(across, down, point);
#ifdef HAYLEN_STEREO
    vec4 texel = texture(sampler2D(background_image, background_sampler), sky3d_eye_half(eye_stereo[0], uv, vec2(textureSize(sampler2D(background_image, background_sampler), 0))));
    vec4 second = texture(sampler2D(second_image, second_sampler), sky3d_eye_half(eye_stereo[1], uv, vec2(textureSize(sampler2D(second_image, second_sampler), 0))));
    texel = sky_eye == 0 ? texel : second;
#else
    vec4 texel = texture(sampler2D(background_image, background_sampler), sky3d_eye_half(stereo, uv, vec2(textureSize(sampler2D(background_image, background_sampler), 0))));
#endif
    bool shown = pixels.z > 0.5 && !(settings.z > 0.5 && sky3d_outside(uv));
    frag_color = shown ? sky3d_light(texel, settings, pixels) : vec4(0.0);

    // A pixel without a measured distance keeps the farthest depth, so every surface draws over it.
    vec2 depth_uv = sky3d_place(depth_across, depth_down, point);
    float meters = textureLod(sampler2D(background_depth, depth_sampler), depth_uv, 0.0).r;
#ifdef HAYLEN_STEREO
    float second_meters = textureLod(sampler2D(second_depth, second_depth_sampler), depth_uv, 0.0).r;
    meters = sky_eye == 0 ? meters : second_meters;
#endif
    if (meters <= 0.0 || sky3d_outside(depth_uv)) {
        gl_FragDepth = depth_place.x;
        return;
    }

    float depth = (-meters * depth_terms.x + depth_terms.y) / (-meters * depth_terms.z + depth_terms.w);
    gl_FragDepth = depth_place.y > 0.5 ? depth * 0.5 + 0.5 : depth;
}
@end

@fs sky3d_environment_fs
// The matrix that takes a point of the image of the view in clip space, whose depth it sets to the near plane, to the point of the world of a camera that stands at the origin and turns as the view turns, the scale and offset that take a pixel of the view to that point, the settings: the factor of the light, which holds the intensity of the background and the exposure, 1 for a view of 8 bits, which keeps its light compressed, the mip level of the cube that gives the blur, and 1 for a view whose format holds no light below 0, and the inverse of the rotation of the background as a quaternion, which takes a direction of the world back into the cube that holds the sky without its rotation.
layout(binding=0) uniform sky3d_environment_params {
    mat4 to_world;
    vec4 place;
    vec4 settings;
    vec4 turn;
};

#ifdef HAYLEN_STEREO
in vec4 sky_near;
#endif

out vec4 frag_color;

@include_block haylen_gamut3d
@include_block sky3d_cube

void main() {
    // The camera of the matrix stands at the origin, so the point on the near plane gives the direction of the pixel.
#ifdef HAYLEN_STEREO
    vec4 near = sky_near;
#else
    vec2 point = gl_FragCoord.xy * place.xy + place.zw;
    vec4 near = to_world * vec4(point, 1.0, 1.0);
#endif
    frag_color = sky3d_cube_light(normalize(near.xyz / near.w), turn, settings);
}
@end

@fs sky3d_ground_fs
// The matrix, the place, the settings and the turn of `sky3d_environment_fs`, then the ground that the lower half of the sky lies on: the radius of the dome over it and the height over it that the sky was seen from, and the place of each eye from the middle of the ground, which stands inside the dome.
layout(binding=0) uniform sky3d_ground_params {
    mat4 to_world;
    vec4 place;
    vec4 settings;
    vec4 turn;
    vec4 ground;
    vec4 eye[2];
};

#ifdef HAYLEN_STEREO
in vec4 sky_near;
flat in int sky_eye;
#endif

out vec4 frag_color;

@include_block haylen_gamut3d
@include_block sky3d_cube
@include_block haylen_sky_ground3d

void main() {
#ifdef HAYLEN_STEREO
    vec4 near = sky_near;
    vec3 from = eye[sky_eye].xyz;
#else
    vec2 point = gl_FragCoord.xy * place.xy + place.zw;
    vec4 near = to_world * vec4(point, 1.0, 1.0);
    vec3 from = eye[0].xyz;
#endif
    vec3 met = haylen_sky_ground(from, normalize(near.xyz / near.w), ground.xy);
    frag_color = sky3d_cube_light(normalize(met), turn, settings);
}
@end

@fs sky3d_bodies_fs
// The matrix, the place, the settings and the turn of `sky3d_environment_fs`, then the sky: 1 for the table of an atmosphere, whose sharp sky the view shows, and 0 for the cube, how far a direction that looks at the horizon climbs in each meter, the rows of the table, and how strongly the sky of a gradient glows around each body. For the sun and the moon: the direction toward the body with the angle from the middle of its disk to its edge, the light of its disk with the angle that the blur of the background spreads it over, and how the logarithm of the share of the light that the air lets through changes from the middle of the disk to its top, its slope and its bend, since a disk that stands low is redder at its bottom. Then the direction toward the sun with 1 for a moon in its phase, the quaternion that turns a direction of the world into the sky of the stars, and the depth of the air straight up in red, green and blue with the light of the brightest stars, which is 0 for a sky without stars.
layout(binding=0) uniform sky3d_bodies_params {
    mat4 to_world;
    vec4 place;
    vec4 settings;
    vec4 turn;
    vec4 sky;
    vec4 toward[2];
    vec4 disk[2];
    vec4 slope[2];
    vec4 bend[2];
    vec4 sunward;
    vec4 star_turn;
    vec4 star_air;
};
layout(binding=0) uniform textureCube environment_cube;
layout(binding=0) uniform sampler environment_sampler;
layout(binding=1) uniform texture2D sky_table;
layout(binding=1) uniform sampler sky_table_sampler;

#ifdef HAYLEN_STEREO
in vec4 sky_near;
#endif

out vec4 frag_color;

@include_block haylen_gamut3d
@include_block haylen_media3d
@include_block haylen_air3d
@include_block haylen_noise
#ifdef HAYLEN_CLOUDS
@include_block haylen_cloud_shape3d
@include_block haylen_clouds3d
#endif

// The cells along each side of the six faces of the cube that the stars stand in, one star at most in each, and the share of the cells that hold one.
const float kStarCells = 72.0;
const float kStarShare = 0.3;

// The smallest angle in radians that a star spreads over, so a sharp view draws it as a small round point.
const float kStarSize = 5e-4;

// How bright a moon in its phase is at a point of its disk against a full moon, where `across` runs from the middle of the disk to the point in radii. The dust of the moon scatters the light of the sun by the angles at which it arrives and leaves, so a full moon shows a flat disk.
float moon_light(vec3 middle, vec3 across) {
    float leaving = sqrt(max(1.0 - dot(across, across), 0.0));
    float arriving = max(dot(across - middle * leaving, sunward.xyz), 0.0);
    return 2.0 * arriving / max(arriving + leaving, 1e-4);
}

// The light of a body in a direction. A sharp disk is a little darker toward its edge and holds all its light, a moon in its phase is dark where the sun does not reach it, and a blurred disk spreads the same light over a wider lobe.
vec3 body_light(int body, vec3 direction, float pixel) {
    float edge = toward[body].w;
    float angle = distance(direction, toward[body].xyz);
    float spread = disk[body].w;
    if (spread > 0.0) {
        return disk[body].rgb * (0.5 * edge * edge / (spread * spread)) * exp(-0.5 * angle * angle / (spread * spread));
    }
    if (edge <= 0.0 || angle > edge + pixel) {
        return vec3(0.0);
    }

    float across = min(angle / edge, 1.0);
    float rounded = (0.4 + 0.6 * sqrt(1.0 - across * across)) / 0.8;
    if (body == 1 && sunward.w > 0.5) {
        vec3 beside = direction - toward[body].xyz * dot(direction, toward[body].xyz);
        rounded = moon_light(toward[body].xyz, beside / max(edge, length(beside)));
    }
    float up = clamp((direction.y - toward[body].y) / edge, -1.0, 1.0);
    vec3 through = exp(up * (slope[body].rgb + up * bend[body].rgb));
    return disk[body].rgb * through * rounded * (1.0 - smoothstep(edge - 0.5 * pixel, edge + 0.5 * pixel, angle));
}

// The stars, which stand in the cells of a cube around the sky at places, brightnesses and tints that the number of each cell picks, few of them bright and many faint. The cells span nearly the same angle all over a face, and each star keeps clear of the edges of its cell, so a pixel asks its own cell alone. The air takes more of a star the lower it stands, and the moon hides those behind it.
vec3 star_light(vec3 direction, float pixel) {
    vec3 turned = direction + 2.0 * cross(star_turn.xyz, cross(star_turn.xyz, direction) + star_turn.w * direction);
    vec3 size = abs(turned);
    int axis = size.x >= size.y && size.x >= size.z ? 0 : (size.y >= size.z ? 1 : 2);
    vec3 face = axis == 0 ? turned.yzx : (axis == 1 ? turned.zxy : turned.xyz);
    int side = axis * 2 + (face.z < 0.0 ? 1 : 0);
    vec2 cells = (atan(face.xy / abs(face.z)) * (4.0 / 3.14159265) * 0.5 + 0.5) * kStarCells;
    ivec2 cell = ivec2(min(floor(cells), vec2(kStarCells - 1.0)));
    ivec3 name = ivec3(cell, side * 4);
    float picked = haylen_noise_unit(haylen_hash_cell3d(name)) / kStarShare;
    if (picked >= 1.0) {
        return vec3(0.0);
    }

    vec2 moved = vec2(haylen_noise_unit(haylen_hash_cell3d(name + ivec3(0, 0, 1))), haylen_noise_unit(haylen_hash_cell3d(name + ivec3(0, 0, 2))));
    vec2 spot = tan(((vec2(cell) + 0.2 + 0.6 * moved) / kStarCells * 2.0 - 1.0) * (3.14159265 / 4.0));
    vec3 star = normalize(vec3(spot, 1.0));
    vec3 seen = normalize(vec3(face.xy, abs(face.z)));
    float apart = distance(star, seen) / max(0.8 * pixel, kStarSize);
    float bright = min(0.02 / sqrt(max(picked, 1e-6)), 1.0) * exp(-apart * apart);
    vec3 tint = mix(vec3(1.0, 0.78, 0.58), vec3(0.68, 0.82, 1.0), haylen_noise_unit(haylen_hash_cell3d(name + ivec3(0, 0, 3))));

    float up = max(direction.y - sky.y, 0.0);
    vec3 through = exp(-star_air.rgb / (up + 0.025 * exp(-11.0 * up)));
    float moon = toward[1].w;
    float clear = smoothstep(moon - 0.5 * pixel, moon + 0.5 * pixel, distance(direction, toward[1].xyz));
    return tint * through * (bright * star_air.w * (moon > 0.0 ? clear : 1.0));
}

void main() {
#ifdef HAYLEN_STEREO
    vec4 near = sky_near;
#else
    vec2 point = gl_FragCoord.xy * place.xy + place.zw;
    vec4 near = to_world * vec4(point, 1.0, 1.0);
#endif
    vec3 direction = normalize(near.xyz / near.w);
    float pixel = max(length(dFdx(direction)), length(dFdy(direction)));
    vec3 light;
    if (sky.x > 0.5) {
        light = textureLod(sampler2D(sky_table, sky_table_sampler), haylen_air_sky_place(direction, sky.y, sky.z), 0.0).rgb;
    } else {
        vec3 turned = direction + 2.0 * cross(turn.xyz, cross(turn.xyz, direction) + turn.w * direction);
        light = textureLod(samplerCube(environment_cube, environment_sampler), turned, settings.z).rgb;
    }

    // The layers of clouds hide the stars, the sun and the moon behind them.
    float through = 1.0;
#ifdef HAYLEN_CLOUDS
    haylen_lay_clouds(direction, light, through);
#endif
    light *= settings.x;
    float above = smoothstep(sky.y - pixel, sky.y + pixel, direction.y);
    vec3 glow = vec3(1.0);
    vec3 disks = vec3(0.0);
    for (int body = 0; body < 2; ++body) {
        float facing = max(dot(direction, toward[body].xyz), 0.0);
        float strongest = max(disk[body].r, max(disk[body].g, disk[body].b));
        glow += strongest > 0.0 ? disk[body].rgb / strongest * (6.0 * pow(facing, 512.0) + 1.5 * pow(facing, 16.0)) * sky.w * above : vec3(0.0);
        float width = max(pixel, disk[body].w);
        disks += body_light(body, direction, pixel) * smoothstep(sky.y - width, sky.y + width, direction.y);
    }
    if (star_air.w > 0.0) {
        disks += star_light(direction, pixel) * above;
    }

    light = min(light * glow + disks * through, vec3(kHaylenBrightestLight));
    if (settings.w > 0.5) {
        light = haylen_fit_gamut(light, vec3(0.2126, 0.7152, 0.0722));
    }
    if (settings.y > 0.5) {
        light = light / (1.0 + light);
    }
    frag_color = vec4(light, 1.0);
}
@end

@fs sky3d_panorama_fs
// The matrix and the place of `sky3d_environment_fs`, then the image as `sky3d_image_fs` takes it, whose rows hold the transform of the background alone, and the turn of the panorama: the cosine and the sine of its turn around the up axis, and 1 for a panorama of the half turn in front. A view of two eyes takes the image, the settings and the turn of each eye, and the image of the second eye.
#ifdef HAYLEN_STEREO
layout(binding=0) uniform haylen_sky3d_panorama_params {
    mat4 to_world;
    vec4 place;
    vec4 eye_across[2];
    vec4 eye_down[2];
    vec4 eye_settings[2];
    vec4 pixels;
    vec4 eye_stereo[2];
    vec4 eye_turn[2];
};
layout(binding=1) uniform texture2D second_image;
layout(binding=1) uniform sampler second_sampler;
in vec4 sky_near;
flat in int sky_eye;
#else
layout(binding=0) uniform haylen_sky3d_panorama_params {
    mat4 to_world;
    vec4 place;
    vec4 across;
    vec4 down;
    vec4 settings;
    vec4 pixels;
    vec4 stereo;
    vec4 turn;
};
#endif
layout(binding=0) uniform texture2D background_image;
layout(binding=0) uniform sampler background_sampler;

out vec4 frag_color;

const float kPi = 3.14159265358979;

@include_block haylen_gamut3d
@include_block haylen_srgb
@include_block sky3d_show

void main() {
#ifdef HAYLEN_STEREO
    vec4 near = sky_near;
    vec4 across = eye_across[sky_eye];
    vec4 down = eye_down[sky_eye];
    vec4 settings = eye_settings[sky_eye];
    vec4 turn = eye_turn[sky_eye];
#else
    vec2 point = gl_FragCoord.xy * place.xy + place.zw;
    vec4 near = to_world * vec4(point, 1.0, 1.0);
#endif
    vec3 direction = normalize(near.xyz / near.w);
    vec3 turned = vec3(turn.x * direction.x + turn.y * direction.z, direction.y, -turn.y * direction.x + turn.x * direction.z);

    // The panorama runs around the up axis from negative z across its width, the whole turn or the half turn in front, and from straight up to straight down along its height.
    float longitude = atan(turned.x, -turned.z);
    float span = turn.z > 0.5 ? kPi : 2.0 * kPi;
    vec2 panorama = vec2(longitude / span + 0.5, acos(clamp(turned.y, -1.0, 1.0)) / kPi);
    vec2 uv = sky3d_place(across, down, panorama);

    // The longitude jumps by a whole turn behind the camera, so the slopes of the lookup come from the longitude that jumps in front of it wherever that one changes less, which keeps the mip level of the pixels along the seam.
    vec2 shifted = sky3d_place(across, down, vec2(fract(panorama.x + 0.5), panorama.y));
    vec2 across_slope = dFdx(uv);
    vec2 down_slope = dFdy(uv);
    vec2 shifted_across = dFdx(shifted);
    vec2 shifted_down = dFdy(shifted);
    across_slope = dot(shifted_across, shifted_across) < dot(across_slope, across_slope) ? shifted_across : across_slope;
    down_slope = dot(shifted_down, shifted_down) < dot(down_slope, down_slope) ? shifted_down : down_slope;

    // Both images of a view of two eyes are read in every pixel, so their lookups keep their slopes, and the eye takes its own.
#ifdef HAYLEN_STEREO
    vec2 first_scale = sky3d_half_scale(eye_stereo[0]);
    vec2 second_scale = sky3d_half_scale(eye_stereo[1]);
    vec4 texel = textureGrad(sampler2D(background_image, background_sampler), sky3d_eye_half(eye_stereo[0], uv, vec2(textureSize(sampler2D(background_image, background_sampler), 0))), across_slope * first_scale, down_slope * first_scale);
    vec4 second = textureGrad(sampler2D(second_image, second_sampler), sky3d_eye_half(eye_stereo[1], uv, vec2(textureSize(sampler2D(second_image, second_sampler), 0))), across_slope * second_scale, down_slope * second_scale);
    texel = sky_eye == 0 ? texel : second;
#else
    vec2 scale = sky3d_half_scale(stereo);
    vec4 texel = textureGrad(sampler2D(background_image, background_sampler), sky3d_eye_half(stereo, uv, vec2(textureSize(sampler2D(background_image, background_sampler), 0))), across_slope * scale, down_slope * scale);
#endif

    // A panorama of the half turn leaves the clear color behind the camera.
    if (abs(longitude) > span * 0.5) {
        discard;
    }

    frag_color = sky3d_light(texel, settings, pixels);
}
@end

@fs sky3d_fog_fs
// The matrix and the place of `sky3d_environment_fs`, then the direction that a camera of parallel rays looks along with 1 in its fourth number.
layout(binding=0) uniform sky3d_fog_params {
    mat4 to_world;
    vec4 place;
    vec4 facing;
};
#ifdef HAYLEN_STEREO
// The position of each eye of a view of two eyes.
layout(binding=2) uniform sky3d_fog_eyes {
    vec4 fog_eyes[2];
};
in vec4 sky_near;
flat in int sky_eye;
#define haylen_draw_eye fog_eyes[sky_eye].xyz
#endif

out vec4 frag_color;

@include_block haylen_gamut3d
@include_block haylen_view_lights3d
@include_block haylen_media3d
@include_block haylen_air3d
@include_block haylen_view_fog3d

// The fog lies over whatever background the view shows, along the ray of each pixel, premultiplied by the share of it that it hides.
void main() {
#ifdef HAYLEN_STEREO
    vec4 near = sky_near;
#else
    vec4 near = to_world * vec4(gl_FragCoord.xy * place.xy + place.zw, 1.0, 1.0);
#endif
#ifdef HAYLEN_STEREO
    int eye = sky_eye;
#else
    int eye = 0;
#endif
    vec3 from;
    vec3 direction;
    haylen_fog_pixel_ray(near.xyz / near.w, facing, from, direction);
    vec4 fog = haylen_fog_background(from, direction, gl_FragCoord.xy, eye);
    float hidden = 1.0 - fog.a;
    frag_color = vec4(haylen_view_light(fog.rgb / max(hidden, 1e-6)) * hidden, hidden);
}
@end

@program sky3d_image sky3d_vs sky3d_image_fs
@program sky3d_panorama sky3d_panorama_vs sky3d_panorama_fs
@program sky3d_environment sky3d_environment_vs sky3d_environment_fs
@program sky3d_ground sky3d_panorama_vs sky3d_ground_fs
@program sky3d_bodies sky3d_environment_vs sky3d_bodies_fs
@program sky3d_depth sky3d_vs sky3d_depth_fs
@program sky3d_fog sky3d_panorama_vs sky3d_fog_fs
@variants sky3d_image [stereo]
@variants sky3d_panorama [stereo]
@variants sky3d_environment [stereo]
@variants sky3d_ground [stereo]
@variants sky3d_bodies [stereo] [clouds]
@variants sky3d_depth [stereo]
@variants sky3d_fog [stereo]
