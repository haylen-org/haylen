#include <gtest/gtest.h>

#include <algorithm>
#include <array>
#include <cctype>
#include <cstdint>
#include <exception>
#include <filesystem>
#include <iostream>
#include <memory>
#include <optional>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <vector>

#include "gpu/support/GpuFixture.hpp"
#include "gpu/support/ImageComparison.hpp"
#include "gpu/support/LoggedErrors.hpp"
#include "gpu/support/OffscreenSurface.hpp"
#include "gpu/support/SampleView3D.hpp"
#include "haylen/core/EnumNames.hpp"
#include "haylen/gpu/Device.hpp"
#include "haylen/graphics/Image.hpp"
#include "haylen/io/Package.hpp"
#include "haylen/io/Path.hpp"
#include "support/Environment.hpp"
#include "support/TestFiles.hpp"
#include "support/TestPaths.hpp"

namespace haylen::graphics3d {

// Loads and draws every file of the official sample models of glTF, which the environment variable `HAYLEN_GLTF_SAMPLES` names the app folder of and which `haylen engine test --gltf` downloads, on every graphics API of the build that starts on this machine. The images stay in the folder of the output for a person to look at beside the official ones, and the first file of each model is written into a GLB file there, which the command hands the official validator.
class SampleModels3DTest : public ::testing::TestWithParam<std::string> {
  public:
    // The glTF files of the samples by their asset paths, such as `Models/Avocado/glTF-Binary/Avocado.glb`, in alphabetical order.
    [[nodiscard]] static std::vector<std::string> getFiles() {
        std::vector<std::string> files = openSamples()->listAssets(kModels);
        std::erase_if(files, [](const std::string& file) { return !file.ends_with(".gltf") && !file.ends_with(".glb"); });
        return files;
    }

    // The model and the variant of a file, such as `Avocado_glTF_Binary`, in the letters that the name of a test may hold.
    [[nodiscard]] static std::string nameFile(const ::testing::TestParamInfo<std::string>& info) {
        std::string name(io::Path::directory(info.param).substr(kModels.size() + 1));
        std::ranges::replace_if(name, [](char letter) { return std::isalnum(static_cast<unsigned char>(letter)) == 0; }, '_');
        return name;
    }

  protected:
    // A model whose files require an extension that Haylen does not read, so each of them fails with a sentence that names it.
    struct Refused {
        std::string_view folder;
        std::string_view extension;
    };

    static constexpr std::string_view kModels = "Models";
    static constexpr std::array<Refused, 1> kRefused{{{.folder = "Models/SpecGlossVsMetalRough/", .extension = "KHR_materials_pbrSpecularGlossiness"}}};

    // The fewest pixels that a model changes in the view without it.
    static constexpr int kFewestPixels = 64;

    // How far the images of two graphics APIs of one machine may lie apart, which rasterize edges, filter textures and round light each in their way: half of a percent of the pixels of the view.
    static constexpr test::ImageComparison::Tolerance kTolerance{.channel = 10, .allowedPixels = 1310};

    // Finds the graphics APIs that start here once for every file, since a device that cannot start says so only as it is made.
    static void SetUpTestSuite() {
        apis.clear();
        for (const gpu::Api api : test::GpuFixture::getTestedApis()) {
            std::unique_ptr<test::OffscreenSurface> surface;
            try {
                const std::unique_ptr<gpu::Device> device = test::GpuFixture::makeDevice(api, surface);
                apis.push_back(api);
            } catch (const std::runtime_error& error) {
                std::cout << "The device of \"" << core::EnumNames<gpu::Api>::name(api) << "\" cannot start on this machine: " << error.what() << '\n';
            }
        }

        ASSERT_FALSE(apis.empty()) << "No graphics API that the run asks for starts on this machine.";
    }

    [[nodiscard]] static std::shared_ptr<const io::Package> openSamples() {
        const std::string folder = test::Environment::get("HAYLEN_GLTF_SAMPLES");
        if (folder.empty()) {
            throw std::runtime_error("The variable \"HAYLEN_GLTF_SAMPLES\" names no folder of the sample models of glTF. Run the tests with \"haylen engine test --gltf\", which downloads them.");
        }

        return io::Package::openDirectory(std::filesystem::path(folder));
    }

    [[nodiscard]] static const Refused* findRefused(std::string_view file) {
        const auto* const found = std::ranges::find_if(kRefused, [file](const Refused& refused) { return file.starts_with(refused.folder); });
        return found == kRefused.end() ? nullptr : found;
    }

    // Whether the file is the first one of its model, whose other files hold the same model in other encodings.
    [[nodiscard]] static bool isFirstOfItsModel(std::string_view file) {
        const std::string_view folder = file.substr(0, file.find('/', kModels.size() + 1) + 1);
        const std::vector<std::string> files = getFiles();
        return *std::ranges::find_if(files, [folder](const std::string& other) { return other.starts_with(folder); }) == file;
    }

    static void expectRefusal(const std::string& file, std::string_view extension) {
        test::SampleView3D view(apis.front(), openSamples());
        try {
            view.place(file);
            ADD_FAILURE() << "The file loaded, although it requires the extension \"" << extension << "\".";
        } catch (const std::exception& error) {
            EXPECT_NE(std::string_view(error.what()).find(extension), std::string_view::npos) << error.what();
        }
    }

    // Writes a file into a folder of the output at the path of the sample, whose folders tell the model and the variant.
    static void keep(std::span<const std::uint8_t> bytes, std::string_view folder, const std::string& sample, std::string_view name) {
        const std::u8string directory(sample.begin(), sample.begin() + static_cast<std::ptrdiff_t>(io::Path::directory(sample).size()));
        const std::filesystem::path path = test::TestPaths::getGltfTestOutput() / folder / directory / name;
        std::filesystem::create_directories(path.parent_path());
        test::TestFiles::write(path, bytes);
    }

    static inline std::vector<gpu::Api> apis;
};

TEST_P(SampleModels3DTest, LoadsAndDrawsAlikeOnEveryGraphicsApi) {
    const std::string& file = GetParam();
    if (const Refused* refused = findRefused(file)) {
        expectRefusal(file, refused->extension);
        return;
    }

    std::optional<graphics::Image> first;
    for (const gpu::Api api : apis) {
        const std::string name(core::EnumNames<gpu::Api>::name(api));
        SCOPED_TRACE(name);
        test::LoggedErrors errors;
        {
            test::SampleView3D view(api, openSamples());
            const graphics::Image empty = view.draw();
            view.place(file);
            const graphics::Image drawn = view.draw();
            keep(drawn.encodePng(), "captures", file, name + ".png");
            EXPECT_GE(test::ImageComparison::compare(drawn, empty, 0).differing, kFewestPixels) << "The view of the model shows nothing.";

            if (first) {
                const test::ImageComparison::Result difference = test::ImageComparison::compare(drawn, *first, kTolerance.channel);
                EXPECT_LE(difference.differing, kTolerance.allowedPixels) << "The image differs from the one of \"" << core::EnumNames<gpu::Api>::name(apis.front()) << "\" by up to " << difference.largest << " in a channel.";
            } else {
                first = drawn;
                if (isFirstOfItsModel(file)) {
                    keep(view.write(), "exported", file, "model.glb");
                }
            }
        }
        errors.reportAsFailures();
    }
}

INSTANTIATE_TEST_SUITE_P(Gltf, SampleModels3DTest, ::testing::ValuesIn(SampleModels3DTest::getFiles()), SampleModels3DTest::nameFile);

} // namespace haylen::graphics3d
