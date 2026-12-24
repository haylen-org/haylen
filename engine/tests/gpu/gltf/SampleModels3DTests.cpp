#include <gtest/gtest.h>

#include <algorithm>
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
#include "haylen/core/Json.hpp"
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
    // A model whose files Haylen refuses, with the reason and a part of the sentence that each of them fails with.
    struct Refused {
        std::string folder;
        std::string reason;
        std::string sentence;
    };

    // A graphics API that starts on this machine, and whether its device draws with the processor.
    struct StartedApi {
        gpu::Api api;
        bool isProcessor;
    };

    static constexpr std::string_view kModels = "Models";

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
                apis.push_back({.api = api, .isProcessor = test::GpuFixture::isProcessor(device->getAdapterName())});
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

    // The list of the refused models, which the command reads too, since it prepares none of them.
    [[nodiscard]] static std::optional<Refused> findRefused(std::string_view file) {
        const core::Json list = core::Json::parse(test::TestFiles::readText(test::TestPaths::getData() / "gltf" / "refused-samples.json"));
        for (const core::Json& entry : list) {
            Refused refused{.folder = entry.at("folder"), .reason = entry.at("reason"), .sentence = entry.at("sentence")};
            if (file.starts_with(refused.folder)) {
                return refused;
            }
        }

        return std::nullopt;
    }

    // The graphics APIs that draw a file: every one that starts here, besides the ones that `slow-samples.json` names for the file and whose device draws with the processor.
    [[nodiscard]] static std::vector<gpu::Api> getApis(std::string_view file) {
        const core::Json list = core::Json::parse(test::TestFiles::readText(test::TestPaths::getData() / "gltf" / "slow-samples.json"));
        std::vector<gpu::Api> drawing;
        for (const StartedApi& started : apis) {
            const std::string_view name = core::EnumNames<gpu::Api>::name(started.api);
            // clang-format off
            const bool slow = started.isProcessor && std::ranges::any_of(list, [file, name](const core::Json& entry) {
                return file.starts_with(entry.at("folder").get<std::string>()) && entry.at("graphicsApi").get<std::string>() == name;
            });
            // clang-format on
            if (!slow) {
                drawing.push_back(started.api);
            }
        }

        return drawing;
    }

    // Whether the file is the first one of its model, whose other files hold the same model in other encodings.
    [[nodiscard]] static bool isFirstOfItsModel(std::string_view file) {
        const std::string_view folder = file.substr(0, file.find('/', kModels.size() + 1) + 1);
        const std::vector<std::string> files = getFiles();
        return *std::ranges::find_if(files, [folder](const std::string& other) { return other.starts_with(folder); }) == file;
    }

    // A file that loads again fails the test, so a corrected sample leaves the list.
    static void expectRefusal(const std::string& file, const Refused& refused) {
        test::SampleView3D view(apis.front().api, openSamples());
        try {
            view.place(file);
            ADD_FAILURE() << "The file loaded, although \"refused-samples.json\" lists it as refused: " << refused.reason;
        } catch (const std::exception& error) {
            EXPECT_NE(std::string_view(error.what()).find(refused.sentence), std::string_view::npos) << error.what();
        }
    }

    // Writes a file into a folder of the output at the path of the sample, whose folders tell the model and the variant.
    static void keep(std::span<const std::uint8_t> bytes, std::string_view folder, const std::string& sample, std::string_view name) {
        const std::u8string directory(sample.begin(), sample.begin() + static_cast<std::ptrdiff_t>(io::Path::directory(sample).size()));
        const std::filesystem::path path = test::TestPaths::getGltfTestOutput() / folder / directory / name;
        std::filesystem::create_directories(path.parent_path());
        test::TestFiles::write(path, bytes);
    }

    static inline std::vector<StartedApi> apis;
};

TEST_P(SampleModels3DTest, LoadsAndDrawsAlikeOnEveryGraphicsApi) {
    const std::string& file = GetParam();
    if (const std::optional<Refused> refused = findRefused(file)) {
        expectRefusal(file, *refused);
        return;
    }

    const std::vector<gpu::Api> drawing = getApis(file);
    if (drawing.empty()) {
        GTEST_SKIP() << "Every graphics API of this run draws with the processor, which \"slow-samples.json\" lists as too slow for the file.";
    }

    std::optional<graphics::Image> first;
    for (const gpu::Api api : drawing) {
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
                EXPECT_LE(difference.differing, kTolerance.allowedPixels) << "The image differs from the one of \"" << core::EnumNames<gpu::Api>::name(drawing.front()) << "\" by up to " << difference.largest << " in a channel.";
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
