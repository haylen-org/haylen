// The faces of a cube that a pass draws one at a time, as the bakes of the sky and of its reflection do. A source includes this file and pastes `haylen_cube_face3d` into its fragment stage.

@block haylen_cube_face3d
// The direction from the middle of a cube through a pixel of one of its faces, in the order +X, -X, +Y, -Y, +Z and -Z, with the place of the pixel, the middle of a pixel at a half, and the side of the face in pixels, whose rows run from its top.
vec3 haylen_cube_face_direction(int face, vec2 pixel, float side) {
    vec2 place = (pixel / side) * 2.0 - 1.0;
    float u = place.x;
    float v = place.y;
    if (face == 0) {
        return normalize(vec3(1.0, -v, -u));
    }
    if (face == 1) {
        return normalize(vec3(-1.0, -v, u));
    }
    if (face == 2) {
        return normalize(vec3(u, 1.0, v));
    }
    if (face == 3) {
        return normalize(vec3(u, -1.0, -v));
    }
    if (face == 4) {
        return normalize(vec3(u, -v, 1.0));
    }
    return normalize(vec3(-u, -v, -1.0));
}
@end
