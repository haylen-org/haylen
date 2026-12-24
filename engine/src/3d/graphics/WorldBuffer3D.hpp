#pragma once

#include <cstddef>
#include <cstdint>
#include <memory>
#include <unordered_set>
#include <vector>

#include "3d/graphics/Deformations3D.hpp"
#include "3d/graphics/InstanceAttributes3D.hpp"
#include "3d/graphics/InstanceRecord3D.hpp"
#include "3d/graphics/LinearTints3D.hpp"
#include "3d/graphics/RecordStream3D.hpp"
#include "haylen/3d/graphics/MeshInstance3D.hpp"
#include "haylen/3d/graphics/RenderWorld3D.hpp"
#include "haylen/graphics/Buffer.hpp"
#include "haylen/math/DVec3.hpp"
#include "haylen/math/Mat4.hpp"

namespace haylen::graphics3d {

// The vertex buffer that holds the record of every instance of a world, one at each place of the world, the buffers of the batches at the places of batched instances, whether a view of the frame draws the world and whether the instances changed in the frame. It keeps the world matrix that each record holds, which becomes the matrix of the frame before when the instance moves, and the places whose records hold a matrix of the frame before that differs from their own, which take their own as that of the frame before in the next frame. It keeps the time of the world in this frame and in the frame before, which the surface shaders read. It keeps a copy of every record, which the streams of the views gather the runs of their draws from, the revision of the records, which every write of a record moves to a number that no buffer held before, and the stream of the runs of the casters of the tiles of the shadow cache that draw the world in the frame.
struct WorldBuffer3D {
    // The vertex buffer of the copies of a batched instance, one record for each copy, with the identity of the instance it holds, the revision of its batch, the room it has for copies, the world matrix that each record holds, which becomes the matrix of the frame before when the copy moves, a copy of the records it holds, which leave out the hidden copies, the tints of the copies, the first texel of the attributes that those records count from, whether a compute program writes the buffer, which the app then keeps, and the generation of the blocks that the records follow, 0 for the order of the app.
    struct BatchBuffer {
        graphics::Buffer buffer;
        std::uint64_t identity = 0;
        std::size_t capacity = 0;
        std::vector<math::Mat4> transforms{};
        std::vector<InstanceRecord3D> records{};
        LinearTints3D tints{};
        float firstAttribute = 0.0F;
        bool written = false;
        std::uint32_t blocks = 0;
    };

    // An instance that waits for its pipelines: the instance, the signature of its programs and the number of the arrivals it came with.
    struct Arrival {
        MeshInstance3D instance{};
        std::uint64_t signature = 0;
        std::uint64_t number = 0;
    };

    std::weak_ptr<RenderWorld3D> world;
    graphics::Buffer buffer;
    std::size_t capacity = 0;
    std::vector<InstanceRecord3D> records{};
    LinearTints3D tints{};
    std::uint64_t revision = 0;
    bool drawn = false;
    bool changed = false;
    bool tracedChanged = false;
    bool timed = false;
    double time = 0.0;
    double previousTime = 0.0;
    math::DVec3 origin{};
    std::vector<math::Mat4> transforms{};
    std::vector<std::uint64_t> identities{};
    std::vector<std::uint32_t> moved{};
    std::vector<std::uint32_t> moving{};
    std::vector<BatchBuffer> batches{};
    Deformations3D deformations{};
    InstanceAttributes3D attributes{};
    RecordStream3D shadowStream{};

    // The keys of the cameras and the lights whose programs a view of the world drew through or a preparation readied.
    std::unordered_set<std::uint64_t> sights{};

    // The signatures of the programs that every view of the world draws through, and those that a preparation of the whole world readied for one camera, folded into the key of that camera. After them come the instances that joined while no view on the screen showed the world, one for each new signature, and the instances that wait for their pipelines.
    std::unordered_set<std::uint64_t> programs{};
    std::vector<MeshInstance3D> unseen{};
    std::vector<Arrival> arrivals{};

    // The scene that the rays of the world meet, which lives while a view traces its paths or sees a grid of light probes that follows the world, with a number that no other scene had.
    std::unique_ptr<TraceScene3D> scene{};
    std::uint64_t sceneNumber = 0;
};

} // namespace haylen::graphics3d
