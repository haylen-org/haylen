// The net of light that the waves of the water of 3D gather on what lies under it, a square that repeats, which `WaterCaustics3D` draws and the suns of the world shine through. A flat grid of light crosses the ripples of the water, which bend each of its corners aside, and where its cells shrink, fold and lie over each other their light adds up.
@vs watercaustics3d_vs
// The ripples: how many whole waves of each lie in the square along both axes, its phase, and how far it bends the light at most, as a share of the square. The grid: the cells along a side of the square, the cells that the grid goes on past each edge, so what bends into the square from its neighbors shines there too.
layout(binding=0) uniform watercaustics3d_params {
    vec4 caustic_ripples[10];
    vec4 caustic_grid;
};

out vec2 place;

void main() {
    int side = int(caustic_grid.x + 2.0 * caustic_grid.y + 0.5);
    int cell = gl_VertexIndex / 6;
    int index = gl_VertexIndex % 6;
    vec2 corner = vec2(index == 1 || index == 2 || index == 4 ? 1.0 : 0.0, index == 2 || index == 4 || index == 5 ? 1.0 : 0.0);
    place = (vec2(cell % side, cell / side) + corner - caustic_grid.y) / caustic_grid.x;

    vec2 bent = place;
    for (int ripple = 0; ripple < 10; ++ripple) {
        vec4 wave = caustic_ripples[ripple];
        bent += normalize(wave.xy) * wave.w * cos(6.2831853 * dot(wave.xy, place) + wave.z);
    }
    gl_Position = vec4(bent * 2.0 - 1.0, 0.0, 1.0);
}
@end

@fs watercaustics3d_fs
// The texels along a side of the picture and 1 over the light that it holds at most.
layout(binding=1) uniform watercaustics3d_look {
    vec4 caustic_look;
};

in vec2 place;
out vec4 frag_color;

// A pixel holds as much light as the area of the flat grid that shines on it, whose mean over the square stays 1.
void main() {
    vec2 across = dFdx(place);
    vec2 along = dFdy(place);
    float gathered = abs(across.x * along.y - across.y * along.x) * caustic_look.x * caustic_look.x;
    frag_color = vec4(vec3(gathered * caustic_look.y), 1.0);
}
@end

@program watercaustics3d watercaustics3d_vs watercaustics3d_fs
