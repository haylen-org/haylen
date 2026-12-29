#include <gtest/gtest.h>
#include <string_view>
#include <vector>

#include "gpu/DriverIssues.hpp"

namespace haylen::gpu {

class DriverIssuesTest : public ::testing::Test {
  protected:
    using Driver = DriverIssues::Driver;
    using Issue = DriverIssues::Issue;

    // An issue with drivers that have it and the drivers closest to them that do not: a newer version, another GPU of the maker, the same GPU through another graphics API or another driver of it.
    struct Case {
        std::string_view name;
        Issue issue;
        std::vector<Driver> having;
        std::vector<Driver> lacking;
    };

    static std::vector<Case> cases() {
        const std::string_view powerVr = "PowerVR Rogue GE8320";
        const std::string_view amd = "AMD Radeon Pro V620 MxGPU";
        const std::string_view amdMesa = "AMD Radeon Pro V620 MxGPU (radeonsi, navi21, LLVM 20.1.2, DRM 3.57, 6.8.0-1071-azure)";
        const std::string_view llvmpipe = "llvmpipe (LLVM 21.1.8, 256 bits)";
        const std::string_view gfxstream = "Goldfish GFXStream (SwiftShader Device (Subzero))";
        const Driver adreno{.api = Api::OpenGlEs, .renderer = "Adreno (TM) 830", .version = "OpenGL ES 3.2 V@0800.37"};
        const Driver olderAdreno{.api = Api::OpenGlEs, .renderer = "Adreno (TM) 610", .version = "OpenGL ES 3.2 V@415.0 (GIT@85037b7, I6e8b82193e, 1576796982) (Date:12/19/19)"};
        const Driver updatedAdreno{.api = Api::OpenGlEs, .renderer = "Adreno (TM) 610", .version = "OpenGL ES 3.2 V@0502.0 (GIT@09fef447e8, I1fe547a144, 1661493934) (Date:08/25/22)"};
        const Driver xclipse{.api = Api::OpenGlEs, .renderer = "ANGLE (Samsung Xclipse 530) on Vulkan 1.3.231"};
        // The translator of the Android emulator on SwiftShader 4.0.0 and on ANGLE, and SwiftShader without the translator.
        const Driver translator{.api = Api::OpenGlEs, .renderer = "Android Emulator OpenGL ES Translator (Google SwiftShader)", .version = "OpenGL ES 3.0 (OpenGL ES 3.0 SwiftShader 4.0.0.1)"};
        const Driver translatorOfAngle{.api = Api::OpenGlEs, .renderer = "Android Emulator OpenGL ES Translator (ANGLE (Google, Vulkan 1.3.0 (SwiftShader Device (LLVM 10.0.0) (0x0000C0DE)), SwiftShader driver-5.0.0))", .version = "OpenGL ES 3.1 (OpenGL ES 3.1.0 (ANGLE 2.1.1 git hash: fbf66f49c7cc))"};
        const Driver translatorInVulkan{.api = Api::Vulkan, .renderer = translator.renderer, .version = translator.version};
        const Driver swiftShader{.api = Api::OpenGlEs, .renderer = "Google SwiftShader", .version = "OpenGL ES 3.0 SwiftShader 4.0.0.1"};
        const Driver newerSwiftShader{.api = Api::OpenGlEs, .renderer = "Google SwiftShader", .version = "OpenGL ES 3.0 SwiftShader 4.1.0.7"};
        // Every browser names its version alone, whatever GPU it draws on.
        const Driver chrome{.api = Api::WebGl2, .renderer = "WebKit WebGL", .version = "OpenGL ES 3.0 (WebGL 2.0 (OpenGL ES 3.0 Chromium))"};
        const Driver safari{.api = Api::WebGl2, .renderer = "WebKit WebGL", .version = "OpenGL ES 3.0 (WebGL 2.0)"};
        const Driver mesaOfAmd{.api = Api::OpenGl, .renderer = amdMesa, .version = "4.6 (Core Profile) Mesa 25.2.8"};

        // clang-format off
        return {
            {.name = "AvoidApi", .issue = Issue::AvoidApi,
             .having = {{.api = Api::Vulkan, .renderer = powerVr, .versionNumber = 5776728}},
             .lacking = {{.api = Api::Vulkan, .renderer = powerVr, .versionNumber = 5776729}, {.api = Api::Vulkan, .renderer = "PowerVR D-Series DXT-48-1536", .versionNumber = 1}, {.api = Api::OpenGlEs, .renderer = powerVr, .versionNumber = 5776728}, xclipse}},
            {.name = "NoFloatFiltering", .issue = Issue::NoFloatFiltering, .having = {xclipse}, .lacking = {{.api = Api::OpenGlEs, .renderer = "Adreno (TM) 830"}}},
            {.name = "FlushEachPass", .issue = Issue::FlushEachPass,
             .having = {{.api = Api::OpenGlEs, .renderer = "Mali-G72", .version = "OpenGL ES 3.2 v1.r19p0-01rel0.###other-sha0123456789ABCDEF0###"}},
             .lacking = {{.api = Api::OpenGlEs, .renderer = "Mali-G72", .version = "OpenGL ES 3.2 v1.r38p1-01eac0"}, {.api = Api::Vulkan, .renderer = "Mali-G72", .version = "OpenGL ES 3.2 v1.r19p0"}}},
            {.name = "StoreKeptDepth", .issue = Issue::StoreKeptDepth,
             .having = {{.api = Api::Vulkan, .renderer = "Adreno (TM) 630", .versionNumber = 0x8014B000}},
             .lacking = {{.api = Api::Vulkan, .renderer = "Adreno (TM) 630", .versionNumber = 0x8014B001}, {.api = Api::Vulkan, .renderer = "Adreno (TM) 830", .versionNumber = 0x8014B000}, {.api = Api::OpenGlEs, .renderer = "Adreno (TM) 630", .versionNumber = 0x8014B000}}},
            {.name = "UnboundedAcquire", .issue = Issue::UnboundedAcquire,
             .having = {{.api = Api::Vulkan, .renderer = "Adreno (TM) 610", .versionNumber = 0x8019F000}},
             .lacking = {{.api = Api::Vulkan, .renderer = "Adreno (TM) 610", .versionNumber = 0x8019F001}, {.api = Api::Vulkan, .renderer = "Adreno (TM) 630", .versionNumber = 0x8014B000}, {.api = Api::OpenGlEs, .renderer = "Adreno (TM) 610", .versionNumber = 0x8019F000}}},
            {.name = "NoGpuDisjoint", .issue = Issue::NoGpuDisjoint,
             .having = {{.api = Api::OpenGlEs, .renderer = amd, .version = "OpenGL ES 3.2.0 25.10.251024 "}},
             .lacking = {{.api = Api::OpenGlEs, .renderer = amdMesa, .version = "OpenGL ES 3.2 Mesa 25.2.8"}, {.api = Api::OpenGl, .renderer = amd, .version = "4.6.0 Core Profile Context 25.10.251024"}, {.api = Api::OpenGlEs, .renderer = "Adreno (TM) 630", .version = "OpenGL ES 3.2 V@415.0"}}},
            {.name = "CompileOnCallingThread", .issue = Issue::CompileOnCallingThread,
             .having = {{.api = Api::OpenGl, .renderer = amd, .version = "4.6.0 Core Profile Context 25.10.251024"}, {.api = Api::OpenGl, .renderer = "AMD Radeon RX 6800 XT", .version = "4.6.0 Core Profile Context 25.1.1.250115"}},
             .lacking = {mesaOfAmd, {.api = Api::OpenGlEs, .renderer = amd, .version = "OpenGL ES 3.2.0 25.10.251024"}, {.api = Api::OpenGl, .renderer = "NVIDIA GeForce MX110/PCIe/SSE2", .version = "4.6.0 NVIDIA 596.86"}}},
            {.name = "LosesFirstViewOfLaterLayers", .issue = Issue::LosesFirstViewOfLaterLayers,
             .having = {{.api = Api::OpenGl, .renderer = amd, .version = "4.6.0 Core Profile Context 25.1.1.250115"}},
             .lacking = {mesaOfAmd, {.api = Api::Vulkan, .renderer = amd}, {.api = Api::OpenGl, .renderer = "NVIDIA GeForce MX110/PCIe/SSE2", .version = "4.6.0 NVIDIA 596.86"}}},
            {.name = "ClearLayersByDrawing", .issue = Issue::ClearLayersByDrawing, .having = {translator}, .lacking = {translatorOfAngle, translatorInVulkan, adreno}},
            {.name = "BlitLayersByDrawing", .issue = Issue::BlitLayersByDrawing, .having = {olderAdreno}, .lacking = {updatedAdreno, adreno, translatorOfAngle}},
            {.name = "FlushCopiesBeforeCompute", .issue = Issue::FlushCopiesBeforeCompute, .having = {olderAdreno}, .lacking = {updatedAdreno, adreno, translatorOfAngle}},
            {.name = "BindWrittenUniforms", .issue = Issue::BindWrittenUniforms, .having = {olderAdreno}, .lacking = {updatedAdreno, adreno, translatorOfAngle}},
            {.name = "ClearUnneededContents", .issue = Issue::ClearUnneededContents, .having = {olderAdreno}, .lacking = {updatedAdreno, adreno, translatorOfAngle}},
            {.name = "NoBlockCopies", .issue = Issue::NoBlockCopies, .having = {translatorOfAngle}, .lacking = {translator, swiftShader, olderAdreno, adreno}},
            {.name = "RefusesKeptPrograms", .issue = Issue::RefusesKeptPrograms, .having = {translatorOfAngle}, .lacking = {translator, swiftShader, olderAdreno, adreno}},
            {.name = "NoDepthLayers", .issue = Issue::NoDepthLayers, .having = {translator}, .lacking = {translatorOfAngle, swiftShader, adreno}},
            {.name = "ClearSamplesByDrawing", .issue = Issue::ClearSamplesByDrawing, .having = {translator, swiftShader}, .lacking = {translatorOfAngle, translatorInVulkan, adreno}},
            {.name = "MakeFloatDepthWithStencil", .issue = Issue::MakeFloatDepthWithStencil, .having = {translator, swiftShader}, .lacking = {newerSwiftShader, translatorOfAngle, translatorInVulkan, adreno}},
            {.name = "NoColorlessFragmentDepth", .issue = Issue::NoColorlessFragmentDepth, .having = {translator, swiftShader}, .lacking = {newerSwiftShader, translatorOfAngle, translatorInVulkan, adreno}},
            {.name = "NoDepthReadsBesideComparisons", .issue = Issue::NoDepthReadsBesideComparisons, .having = {translator}, .lacking = {translatorOfAngle, translatorInVulkan, {.api = Api::OpenGlEs, .renderer = "Mesa Intel(R) UHD Graphics 620 (KBL GT2)", .version = "OpenGL ES 3.2 Mesa 26.0.8"}, adreno}},
            {.name = "NoLargeComputePrograms", .issue = Issue::NoLargeComputePrograms, .having = {translatorOfAngle}, .lacking = {{.api = Api::Vulkan, .renderer = gfxstream}, xclipse, adreno}},
            {.name = "NoAnisotropy", .issue = Issue::NoAnisotropy,
             .having = {ofMesa(llvmpipe, "4.5 (Core Profile) Mesa 26.0.8-1ubuntu0.3"), ofMesa("llvmpipe (LLVM 19.1.1, 128 bits)", "4.5 (Core Profile) Mesa 25.2.8")},
             .lacking = {ofMesa(llvmpipe, "4.5 (Core Profile) Mesa 26.1.0-devel (git-56997723)"), {.api = Api::Vulkan, .renderer = llvmpipe, .versionNumber = (26U << 22U) | 8U}, mesaOfAmd}},
            {.name = "NoObjectNames", .issue = Issue::NoObjectNames,
             .having = {{.api = Api::Vulkan, .renderer = gfxstream, .versionNumber = 100671488}},
             .lacking = {{.api = Api::Vulkan, .renderer = gfxstream, .versionNumber = DriverIssues::readMesaVersion("Mesa 24.3.0")}, {.api = Api::Vulkan, .renderer = "SwiftShader Device (Subzero)", .versionNumber = 100671488}, {.api = Api::OpenGlEs, .renderer = gfxstream, .versionNumber = 100671488}}},
            {.name = "LosesReadFramebuffer", .issue = Issue::LosesReadFramebuffer, .having = {chrome}, .lacking = {safari, translatorOfAngle, adreno}},
            {.name = "InvalidatesEveryLayer", .issue = Issue::InvalidatesEveryLayer, .having = {chrome, safari}, .lacking = {translatorOfAngle, swiftShader, adreno}},
            {.name = "RefusesIndexReads", .issue = Issue::RefusesIndexReads, .having = {chrome}, .lacking = {safari, translatorOfAngle, adreno}},
            {.name = "AsksDeletedPrograms", .issue = Issue::AsksDeletedPrograms, .having = {chrome}, .lacking = {safari, translatorOfAngle, adreno}},
        };
        // clang-format on
    }

    static Driver ofMesa(std::string_view renderer, std::string_view version) {
        return {.api = Api::OpenGl, .renderer = renderer, .version = version, .versionNumber = DriverIssues::readMesaVersion(version)};
    }
};

// Each issue belongs to the drivers that showed it alone, and the drivers closest to them keep what the issue takes away.
TEST_F(DriverIssuesTest, GivesEachIssueToTheDriversThatHaveItAlone) {
    for (const Case& each : cases()) {
        for (const Driver& driver : each.having) {
            EXPECT_TRUE(DriverIssues::find(driver, each.issue).has_value()) << each.name << " of " << driver.renderer << ", " << driver.version;
        }

        for (const Driver& driver : each.lacking) {
            EXPECT_FALSE(DriverIssues::find(driver, each.issue).has_value()) << each.name << " of " << driver.renderer << ", " << driver.version;
        }
    }
}

// The version of Mesa reads from the version text of its OpenGL and OpenGL ES as Mesa numbers its Vulkan drivers, and the text of another driver reads as 0.
TEST_F(DriverIssuesTest, ReadsTheVersionOfMesaFromTheVersionText) {
    EXPECT_EQ(DriverIssues::readMesaVersion("4.5 (Core Profile) Mesa 26.0.8-1ubuntu0.3"), (26U << 22U) | 8U);
    EXPECT_EQ(DriverIssues::readMesaVersion("OpenGL ES 3.2 Mesa 25.2.8"), (25U << 22U) | (2U << 12U) | 8U);
    EXPECT_EQ(DriverIssues::readMesaVersion("4.6 (Core Profile) Mesa 26.1-devel"), (26U << 22U) | (1U << 12U));
    EXPECT_EQ(DriverIssues::readMesaVersion("4.6.0 NVIDIA 596.86"), 0U);
    EXPECT_EQ(DriverIssues::readMesaVersion("4.5 Mesa x"), 0U);
    EXPECT_EQ(DriverIssues::readMesaVersion("4.5 Mesa 99999999999999999999.1"), 0U);
}

} // namespace haylen::gpu
