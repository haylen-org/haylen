#include "content/ShaderSurvey.hpp"

#include <algorithm>
#include <memory>
#include <set>
#include <string_view>
#include <utility>

#include "haylen/3d/graphics/Features3D.hpp"
#include "haylen/graphics/ShaderPackageError.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/PackageReader.hpp"

namespace haylen::tools::content {

std::vector<ShaderSurvey::Package> ShaderSurvey::measure(const std::filesystem::path& folder) {
    const std::unique_ptr<io::Package> files = io::Package::openDirectory(folder);
    std::vector<Package> packages;
    for (const std::string& path : files->list("")) {
        if (!path.ends_with(".shader")) {
            continue;
        }

        try {
            const std::shared_ptr<const graphics::ShaderPackage> package = graphics::ShaderPackage::open(files->openReader(path));
            packages.push_back({.path = path, .stages = countStages(*package), .mixes = countMixes(*package), .listed = package->getGraphFeatures().has_value()});
        } catch (const graphics::ShaderPackageError& error) {
            throw graphics::ShaderPackageError(error.getProblem(), path);
        }
    }

    return packages;
}

// The targets of a package follow the shader languages, whose first value is none.
std::map<gpu::Language, std::size_t> ShaderSurvey::countStages(const graphics::ShaderPackage& package) {
    std::map<gpu::Language, std::size_t> counts;
    for (const graphics::ShaderPackage::Source& source : package.getSources()) {
        ++counts[static_cast<gpu::Language>(source.target + 1)];
    }

    return counts;
}

std::size_t ShaderSurvey::countMixes(const graphics::ShaderPackage& package) {
    using Features = graphics3d::Features3D;
    std::set<std::vector<std::string_view>> mixes;
    for (const graphics::ShaderPackage::Program& program : package.getPrograms()) {
        std::vector<std::string_view> names = package.getFeatureNames(program.key);
        std::erase_if(names, [](std::string_view name) { return std::ranges::find(Features::kShaderFeatures, name, &Features::ShaderFeature::name) == Features::kShaderFeatures.end(); });
        mixes.insert(std::move(names));
    }

    return mixes.size();
}

} // namespace haylen::tools::content
