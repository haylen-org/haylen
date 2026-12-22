// The sky queue of a 3D view, which draws behind its surfaces at the farthest depth, so only the pixels that no surface covers take it. The program `sky3d_image` shows the background image of the camera as light, fitted to the view, over the clear color, and the program `sky3d_environment` shows the background of the environment of the view, its sky blurred by the roughness levels of its reflection cube. The program `sky3d_depth` draws first in a view whose background has a depth, which it writes into the depth of the view with the background image, so the surfaces behind what the image shows hide behind it. Every program also compiles with `stereo` for a view of two eyes that a pass of two views draws at once, where each eye looks at the environment through its own matrix and shows its own background image with its own depth.
@include haylen/tone3d.glsl

@feature stereo HAYLEN_STEREO

@block sky3d_show
// The light of a texel of the background image. The settings: the factor of the light, which holds the intensity and the exposure, 1 for a view of 8 bits, which keeps its light compressed, 1 for an image that the fit contains, and 1 for an image of sRGB values that the sampler does not decode. The fourth number of the pixels is 1 for a view whose format holds no light below 0. The image draws premultiplied by its alpha over the clear color.
vec4 sky3d_light(vec4 texel, vec4 settings, vec4 pixels) {
    vec3 light = settings.w > 0.5 ? haylen_decode_srgb(texel.rgb) : texel.rgb;
    light *= settings.x;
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
@end

@block sky3d_vertex
@requires multiview feature=stereo
layout(binding=1) uniform sky3d_vs_params {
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

@fs sky3d_image_fs
// The rows of the 2D affine transform that takes a point of the view, from 0 at the top-left to 1 at the bottom-right, to the texture coordinates of the image, which holds the fit and the transform of the background, the settings and the pixels of `sky3d_light`, whose first two numbers are the size of the view. A view of two eyes takes the rows and the settings of each eye, and the image of the second eye.
#ifdef HAYLEN_STEREO
layout(binding=0) uniform sky3d_image_params {
    vec4 eye_across[2];
    vec4 eye_down[2];
    vec4 eye_settings[2];
    vec4 pixels;
};
layout(binding=1) uniform texture2D second_image;
layout(binding=1) uniform sampler second_sampler;
flat in int sky_eye;
#else
layout(binding=0) uniform sky3d_image_params {
    vec4 across;
    vec4 down;
    vec4 settings;
    vec4 pixels;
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
    vec4 texel = texture(sampler2D(background_image, background_sampler), uv);
#ifdef HAYLEN_STEREO
    vec4 second = texture(sampler2D(second_image, second_sampler), uv);
    texel = sky_eye == 0 ? texel : second;
#endif
    if (settings.z > 0.5 && sky3d_outside(uv)) {
        discard;
    }

    frag_color = sky3d_light(texel, settings, pixels);
}
@end

@fs sky3d_depth_fs
// The image of the background as `sky3d_image_fs` takes it, whose third number of the pixels is 1 where the view shows the image and 0 where it keeps its clear color, the rows of the 2D affine transform that takes a point of the view to the texture coordinates of the depth, the terms of the projection that take a distance along the view to the depth of the graphics API, its numbers at the third column and the fourth column of its third and fourth rows, and the place of the depth: the farthest depth, and 1 for a graphics API whose depth runs from -1 to 1, which the depth range of the pass takes from 0 to 1. A view of two eyes takes the rows, the settings and the terms of each eye, and the image and the depth of the second eye.
#ifdef HAYLEN_STEREO
layout(binding=0) uniform sky3d_depth_params {
    vec4 eye_across[2];
    vec4 eye_down[2];
    vec4 eye_settings[2];
    vec4 pixels;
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
layout(binding=0) uniform sky3d_depth_params {
    vec4 across;
    vec4 down;
    vec4 settings;
    vec4 pixels;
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
    vec4 texel = texture(sampler2D(background_image, background_sampler), uv);
#ifdef HAYLEN_STEREO
    vec4 second = texture(sampler2D(second_image, second_sampler), uv);
    texel = sky_eye == 0 ? texel : second;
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
// The matrix that takes a point of the image of the view in clip space, whose depth it sets to the near plane, to the point of the world of a camera that stands at the origin and turns as the view turns, the scale and offset that take a pixel of the view to that point, the settings: the factor of the light, which holds the intensity of the background and the exposure, 1 for a view of 8 bits, which keeps its light compressed, the mip level of the cube that gives the blur, and 1 for a view whose format holds no light below 0, and the cosine and the sine of the turn of the background around the up axis.
layout(binding=0) uniform sky3d_environment_params {
    mat4 to_world;
    vec4 place;
    vec4 settings;
    vec4 turn;
};
layout(binding=0) uniform textureCube environment_cube;
layout(binding=0) uniform sampler environment_sampler;

#ifdef HAYLEN_STEREO
in vec4 sky_near;
#endif

out vec4 frag_color;

@include_block haylen_gamut3d

void main() {
    // The camera of the matrix stands at the origin, so the point on the near plane gives the direction of the pixel.
#ifdef HAYLEN_STEREO
    vec4 near = sky_near;
#else
    vec2 point = gl_FragCoord.xy * place.xy + place.zw;
    vec4 near = to_world * vec4(point, 1.0, 1.0);
#endif
    vec3 direction = normalize(near.xyz / near.w);
    vec3 turned = vec3(turn.x * direction.x + turn.y * direction.z, direction.y, -turn.y * direction.x + turn.x * direction.z);
    vec3 light = textureLod(samplerCube(environment_cube, environment_sampler), turned, settings.z).rgb * settings.x;
    if (settings.w > 0.5) {
        light = haylen_fit_gamut(light, vec3(0.2126, 0.7152, 0.0722));
    }
    if (settings.y > 0.5) {
        light = light / (1.0 + light);
    }
    frag_color = vec4(light, 1.0);
}
@end

@program sky3d_image sky3d_vs sky3d_image_fs
@program sky3d_environment sky3d_environment_vs sky3d_environment_fs
@program sky3d_depth sky3d_vs sky3d_depth_fs
@variants sky3d_image [stereo]
@variants sky3d_environment [stereo]
@variants sky3d_depth [stereo]
