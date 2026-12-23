// The records of the copies of a batch that a compute program writes and `RenderWorld3D::setBatch` draws, in the layout that `haylen_instance3d` of `haylen/3d/draw3d.glsl` reads. A program defines `HAYLEN_COPIES_BINDING` as the binding of the buffer, pastes the block in with `@include_block haylen_copies3d` and writes a record for each copy with `haylen_write_copy`, or clears it with `haylen_clear_copy`, since a record of zeros draws nothing.
@block haylen_copies3d
layout(binding=HAYLEN_COPIES_BINDING) writeonly buffer haylen_copies {
    float haylen_copy_floats[];
};

void haylen_write_copy_row(uint first, vec4 row) {
    haylen_copy_floats[first] = row.x;
    haylen_copy_floats[first + 1u] = row.y;
    haylen_copy_floats[first + 2u] = row.z;
    haylen_copy_floats[first + 3u] = row.w;
}

void haylen_write_copy_matrix(uint first, mat4 model) {
    haylen_write_copy_row(first, vec4(model[0].x, model[1].x, model[2].x, model[3].x));
    haylen_write_copy_row(first + 4u, vec4(model[0].y, model[1].y, model[2].y, model[3].y));
    haylen_write_copy_row(first + 8u, vec4(model[0].z, model[1].z, model[2].z, model[3].z));
}

// Writes the copy of the number: its matrix in the world now and in the frame before, which the motion of the view reads, its tint in linear light, its custom data and its identity, above 0 and at most 1, which tells it from the copies around it in the G-buffer.
void haylen_write_copy(uint number, mat4 model, mat4 previous, vec4 tint, vec4 custom_data, float identity) {
    uint first = number * 36u;
    haylen_write_copy_matrix(first, model);
    haylen_write_copy_row(first + 12u, tint);
    haylen_write_copy_matrix(first + 16u, previous);
    haylen_write_copy_row(first + 28u, custom_data);
    haylen_write_copy_row(first + 32u, vec4(0.0, 0.0, 0.0, identity));
}

void haylen_clear_copy(uint number) {
    uint first = number * 36u;
    for (uint row = 0u; row < 9u; ++row) {
        haylen_write_copy_row(first + row * 4u, vec4(0.0));
    }
}
@end
