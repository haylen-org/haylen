#include "haylen/3d/gltf/AccessorReader3D.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <format>
#include <stdexcept>

#include "3d/gltf/AccessorView3D.hpp"
#include "haylen/3d/gltf/GltfLimits3D.hpp"
#include "haylen/3d/gltf/GltfReadError3D.hpp"

namespace haylen::gltf {

std::vector<float> AccessorReader3D::readFloats(const GltfDocument3D& document, std::size_t accessor) {
    std::vector<float> values = readNumbers<float>(document, accessor);

    // Only doubles can hold a finite number that a float cannot, and the data that goes to the GPU is floats.
    if (document.accessors[accessor].componentType == GltfAccessor3D::ComponentType::Double) {
        const auto overflow = std::ranges::find_if(values, [](float value) { return std::isinf(value); });
        if (overflow != values.end()) {
            throw GltfReadError3D(GltfReadError3D::Problem::InvalidValue, std::format("The accessor {} of the glTF file \"{}\" holds a double beyond the range of a float, which the GPU takes. Keep its values within the range of a float, about 3.4e38, or read the accessor with \"readDoubles\".", accessor, document.file));
        }
    }

    return values;
}

std::vector<double> AccessorReader3D::readDoubles(const GltfDocument3D& document, std::size_t accessor) {
    return readNumbers<double>(document, accessor);
}

template <typename T> std::vector<T> AccessorReader3D::readNumbers(const GltfDocument3D& document, std::size_t accessor) {
    const AccessorView3D view(document, accessor);
    const std::size_t components = view.getComponents();
    if (view.getCount() > GltfLimits3D{}.maxBufferBytes / (components * sizeof(T))) {
        tooMany(document, accessor);
    }

    std::vector<T> values;
    values.reserve(static_cast<std::size_t>(view.getCount()) * components);
    const GltfAccessor3D::ComponentType componentType = view.getAccessor().componentType;
    const bool normalized = view.getAccessor().normalized;
    // clang-format off
    view.forEach([&](std::uint64_t, const std::array<double, AccessorView3D::kMaxComponents>& element) {
        for (std::size_t component = 0; component < components; ++component) {
            const double value = normalized ? AccessorView3D::normalize(componentType, element[component]) : element[component];
            values.push_back(static_cast<T>(value));
        }
    });
    // clang-format on
    return values;
}

std::vector<std::uint32_t> AccessorReader3D::readUnsigned(const GltfDocument3D& document, std::size_t accessor) {
    const AccessorView3D view(document, accessor);
    const GltfAccessor3D& found = view.getAccessor();
    const bool unsignedType = found.componentType == GltfAccessor3D::ComponentType::UnsignedByte || found.componentType == GltfAccessor3D::ComponentType::UnsignedShort || found.componentType == GltfAccessor3D::ComponentType::UnsignedInt;
    if (!unsignedType || found.normalized) {
        throw std::invalid_argument("The function that reads unsigned integers takes an accessor of unsigned integers that are not normalized.");
    }

    const std::size_t components = view.getComponents();
    if (view.getCount() > GltfLimits3D{}.maxBufferBytes / (components * sizeof(std::uint32_t))) {
        tooMany(document, accessor);
    }

    std::vector<std::uint32_t> values;
    values.reserve(static_cast<std::size_t>(view.getCount()) * components);
    // clang-format off
    view.forEach([&](std::uint64_t, const std::array<double, AccessorView3D::kMaxComponents>& element) {
        for (std::size_t component = 0; component < components; ++component) {
            values.push_back(static_cast<std::uint32_t>(element[component]));
        }
    });
    // clang-format on
    return values;
}

void AccessorReader3D::tooMany(const GltfDocument3D& document, std::size_t accessor) {
    throw GltfReadError3D(GltfReadError3D::Problem::LimitExceeded, std::format("The accessor {} of the glTF file \"{}\" gives more values than the {} bytes of numbers that the reader holds from one accessor. Split the model into smaller files.", accessor, document.file, GltfLimits3D{}.maxBufferBytes));
}

} // namespace haylen::gltf
