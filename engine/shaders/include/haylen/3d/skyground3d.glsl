// The ground that the lower half of a sky lies on, which the background of a view and its motion meet alike.
@block haylen_sky_ground3d
// The point of the picture that an eye sees along a direction, from the place over the middle of the ground that the picture was seen from, whose height is the second number of the ground after the radius of its dome. The eye stands at its place from the middle of the ground, inside the dome. The ray meets the ground, or the dome that stands on the rim of the ground, and the two meet in the rim, so no seam shows. An eye under the ground, as the one of a mirror that lies on it, sees through it.
vec3 haylen_sky_ground(vec3 eye, vec3 direction, vec2 ground) {
    float along = dot(eye, direction);
    float reach = sqrt(max(along * along + ground.x * ground.x - dot(eye, eye), 0.0)) - along;
    if (direction.y < 0.0 && eye.y > 0.0) {
        reach = min(reach, -eye.y / direction.y);
    }
    return eye + direction * reach - vec3(0.0, ground.y, 0.0);
}
@end
