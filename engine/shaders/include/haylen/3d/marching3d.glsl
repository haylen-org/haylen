// The programs that put the surface of samples into the vertices of a `graphics3d::MarchingMesh3D`, as the walk of `procedural3d::MarchingCubes3D` does on the CPU. A package writes the samples with a program of its own from `marching3d_params`, and makes its other two programs of the blocks `marching3d_count` and `marching3d_surface`. The first writes how many triangles marching cubes put into each cell, which `graphics::GpuAlgorithms` turns into the first triangle of each one. The second writes the triangles of each cell at their places, so they keep one order in every frame, collapses the places past the last one and counts the triangles for the draw.
@block marching3d_params
layout(binding=0) uniform marching3d_grid {
    // The count of the sources that make the samples, such as balls, and of the triangles that the mesh holds.
    ivec4 grid_counts;

    // The first cell with samples, the count of those cells along each axis, and the cells of the whole box.
    ivec4 grid_first;
    ivec4 grid_cells;
    ivec4 grid_box;

    // The smallest corner of the box with the meters of a cell, and the values that the program of the samples takes.
    vec4 grid_origin;
    vec4 grid_levels;
};

int sampleIndex(ivec3 place) {
    return (place.z * (grid_cells.y + 1) + place.y) * (grid_cells.x + 1) + place.x;
}

vec3 samplePlace(ivec3 place) {
    return grid_origin.xyz + vec3(grid_first.xyz + place) * grid_origin.w;
}
@end

// The samples, below zero inside the surface, and the cases of marching cubes: four words for each choice of the corners inside, whose first thirty places of 4 bits name the edges of the triangles and whose last byte counts the triangles.
@block marching3d_cells
layout(binding=1) readonly buffer marching3d_samples {
    float field_values[];
};

layout(binding=2) readonly buffer marching3d_cases {
    uint case_words[];
};

// The corners of a cell carry their steps along x, y and z in their three bits.
ivec3 cornerStep(int corner) {
    return ivec3(corner & 1, (corner >> 1) & 1, (corner >> 2) & 1);
}

int findCase(ivec3 cell) {
    uint inside = 0u;
    for (int corner = 0; corner < 8; ++corner) {
        inside |= uint(field_values[sampleIndex(cell + cornerStep(corner))] < 0.0) << uint(corner);
    }

    return int(inside);
}

uint countTriangles(int inside) {
    return case_words[inside * 4 + 3] >> 24;
}
@end

// The body of the program `count`.
@block marching3d_count
@include_block marching3d_params
@include_block marching3d_cells
layout(local_size_x=4, local_size_y=4, local_size_z=4) in;

layout(binding=3) buffer marching3d_places {
    uint cell_places[];
};

void main() {
    ivec3 cell = ivec3(gl_GlobalInvocationID);
    if (any(greaterThanEqual(cell, grid_cells.xyz))) {
        return;
    }

    cell_places[(cell.z * grid_cells.y + cell.y) * grid_cells.x + cell.x] = countTriangles(findCase(cell));
}
@end

// The body of the program `surface` after `marching3d_params`. The program defines before it `void enterCell(vec3 low, vec3 high)`, which runs once for each cell with triangles, and `vec4 findColor(vec3 position)`, the linear color of a vertex of that cell.
@block marching3d_surface
@include_block marching3d_cells
layout(local_size_x=64) in;

// The first triangle of each cell, then the count of them all, and after the places of every cell of the box the count that the CPU reads to tell that some stayed out.
layout(binding=3) buffer marching3d_places {
    uint cell_places[];
};

// Ten floats for each vertex: its position, its normal and its linear color.
layout(binding=4) buffer marching3d_vertices {
    float vertex_values[];
};

// The arguments of the indirect draw of the mesh, whose first word counts its indices.
layout(binding=5) buffer marching3d_arguments {
    uint draw_words[];
};

float readSample(ivec3 place) {
    return field_values[sampleIndex(clamp(place, ivec3(0), grid_cells.xyz))];
}

// The slope between the samples beside a sample, which points out of the surface.
vec3 slope(ivec3 place) {
    ivec3 low = max(place - 1, ivec3(0));
    ivec3 high = min(place + 1, grid_cells.xyz);
    vec3 rise = vec3(readSample(place + ivec3(1, 0, 0)) - readSample(place - ivec3(1, 0, 0)), readSample(place + ivec3(0, 1, 0)) - readSample(place - ivec3(0, 1, 0)), readSample(place + ivec3(0, 0, 1)) - readSample(place - ivec3(0, 0, 1)));
    return rise / vec3(high - low);
}

void writeVertex(int vertex, vec3 position, vec3 normal, vec4 color) {
    int at = vertex * 10;
    vertex_values[at] = position.x;
    vertex_values[at + 1] = position.y;
    vertex_values[at + 2] = position.z;
    vertex_values[at + 3] = normal.x;
    vertex_values[at + 4] = normal.y;
    vertex_values[at + 5] = normal.z;
    vertex_values[at + 6] = color.x;
    vertex_values[at + 7] = color.y;
    vertex_values[at + 8] = color.z;
    vertex_values[at + 9] = color.w;
}

// An edge runs along its axis from one of the four corners that start the edges of that axis.
void writeEdge(ivec3 cell, int edge, int vertex) {
    int axis = edge / 4;
    int side = edge & 3;
    ivec3 from = cell + (axis == 0 ? ivec3(0, side & 1, side >> 1) : (axis == 1 ? ivec3(side & 1, 0, side >> 1) : ivec3(side & 1, side >> 1, 0)));
    ivec3 to = from + ivec3(axis == 0 ? 1 : 0, axis == 1 ? 1 : 0, axis == 2 ? 1 : 0);
    float start = readSample(from);
    float share = start / (start - readSample(to));
    vec3 position = mix(samplePlace(from), samplePlace(to), share);
    vec3 normal = mix(slope(from), slope(to), share);
    float size = length(normal);
    writeVertex(vertex, position, size > 0.0 ? normal / size : vec3(0.0, 1.0, 0.0), findColor(position));
}

void main() {
    int index = int(gl_GlobalInvocationID.x);
    int cells = grid_cells.x * grid_cells.y * grid_cells.z;
    int total = int(cell_places[cells]);
    if (index == 0) {
        cell_places[grid_box.x * grid_box.y * grid_box.z + 1] = uint(total);
        draw_words[0] = uint(min(total, grid_counts.y) * 3);
    }

    if (index < cells) {
        ivec3 cell = ivec3(index % grid_cells.x, (index / grid_cells.x) % grid_cells.y, index / (grid_cells.x * grid_cells.y));
        int inside = findCase(cell);
        int first = int(cell_places[index]);
        int count = min(int(countTriangles(inside)), grid_counts.y - first);
        if (count > 0) {
            enterCell(samplePlace(cell), samplePlace(cell + 1));
        }

        for (int corner = 0; corner < count * 3; ++corner) {
            uint word = case_words[inside * 4 + corner / 8];
            writeEdge(cell, int((word >> uint((corner & 7) * 4)) & 15u), first * 3 + corner);
        }
    }

    if (index < grid_counts.y && index >= total) {
        for (int corner = 0; corner < 3; ++corner) {
            writeVertex(index * 3 + corner, grid_origin.xyz, vec3(0.0, 1.0, 0.0), vec4(0.0));
        }
    }
}
@end
