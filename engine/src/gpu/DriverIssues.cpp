#include "gpu/DriverIssues.hpp"

#include <algorithm>
#include <array>
#include <charconv>
#include <system_error>

namespace haylen::gpu {

std::span<const DriverIssues::Entry> DriverIssues::getEntries() noexcept {
    static constexpr auto kEntries = std::to_array<Entry>({
        {
            .api = Api::Vulkan,
            .issue = Issue::AvoidApi,
            .renderer = "PowerVR Rogue GE8320",
            .lastVersionNumber = 5776728,
            .reason = "The Vulkan driver of the PowerVR Rogue GE8320 fails some pipelines with \"VK_ERROR_OUT_OF_HOST_MEMORY\" and stops for good inside \"vkCreateGraphicsPipelines\" on others, which the driver 1.13@5776728 of Android 13 showed.",
        },
        {
            .api = Api::Vulkan,
            .issue = Issue::UnboundedAcquire,
            .renderer = "Adreno (TM) 610",
            .lastVersionNumber = 0x8019F000,
            .reason = "The Vulkan swapchain of the Adreno 610 with the driver 512.415 takes no timeout in \"vkAcquireNextImageKHR\" but an endless one, which it waits for whatever the call asks, and logs \"non-infinite timeouts not yet implemented\" at every other timeout, which a phone of Android 11 showed in every frame.",
        },
        {
            .api = Api::Vulkan,
            .issue = Issue::StoreKeptDepth,
            .renderer = "Adreno (TM) 630",
            .lastVersionNumber = 0x8014B000,
            .reason = "The Vulkan driver of the Adreno 630 reads the depth that a pass keeps as cleared when the pass discards that depth and clears the stencil of a format without stencil, which the driver 512.331 of Android 9 showed, while a pass that also stores the depth and keeps the stencil reads the depth it kept.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::NoFloatFiltering,
            .renderer = "Xclipse",
            .reason = "The ANGLE of the Xclipse GPUs names \"OES_texture_float_linear\" but samples the 32-bit float formats with the nearest texel, which the ANGLE of the Xclipse 530 of Android 14 showed.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::FlushEachPass,
            .renderer = "Mali-G72",
            .version = "v1.r19p0",
            .reason = "The OpenGL ES driver r19p0 of the Mali-G72 resets the context as guilty in some draws of a pass that follows another pass whose commands it still holds, and loses the frame, which the Mali-G72 of Android 10 showed, while a flush at the end of each pass keeps every pass.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::NoGpuDisjoint,
            .renderer = "AMD Radeon",
            .version = "25.10.",
            .reason = "The OpenGL ES driver of AMD names \"GL_EXT_disjoint_timer_query\" and measures its queries, but refuses \"GL_GPU_DISJOINT_EXT\" in every getter with \"GL_INVALID_ENUM\", which the driver 25.10 of the AMD Radeon PRO V620 on Linux showed, so the GPU timer reads no disjoint state there, as on OpenGL.",
        },
        {
            .api = Api::OpenGl,
            .issue = Issue::CompileOnCallingThread,
            .renderer = "Radeon",
            .version = "Core Profile Context",
            .reason = "The OpenGL driver of AMD hangs the GPU in the first frames that draw with new programs while its compiler threads still work on shaders it compiled before, so a GPU reset loses the context, which the drivers 25.10 on Linux and 25.1.1 on Windows of the AMD Radeon PRO V620 showed in every run with an empty shader cache, while the same frames finish with the compiling on the thread that asks for it.",
        },
        {
            .api = Api::OpenGl,
            .issue = Issue::LosesFirstViewOfLaterLayers,
            .renderer = "Radeon",
            .version = "Core Profile Context",
            .reason = "The OpenGL driver of AMD loses the draws of the first view of a pass of two views that starts at the second layer of an array and of both views of one that starts later, while it clears their layers, which the driver of the AMD Radeon PRO V620 on Windows showed in every run and format, while the passes that start at the first layer keep both views, so such a pass draws into an array view that starts at its layer.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::ClearLayersByDrawing,
            .renderer = "Android Emulator OpenGL ES Translator (Google SwiftShader)",
            .version = "SwiftShader 4.0.0",
            .reason = "The OpenGL ES translator of the Android emulator on SwiftShader 4.0.0.1 clears, reads and blits the first layer of an array or a volume texture whatever layer the framebuffer attaches, while its draws reach that layer, which the x86_64 images of Android 17 showed on a Linux host, so a pass clears an attachment at a later layer by drawing.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::BlitLayersByDrawing,
            .renderer = "Adreno (TM) 610",
            .version = "V@415.0",
            .reason = "The OpenGL ES driver 415.0 of the Adreno 610 lands every blit into an array texture in the first layer of the mip level, whatever layer the framebuffer attaches, while its clears, draws and reads reach that layer, which a phone of Android 10 showed, so a pass resolves into a later layer by drawing.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::FlushCopiesBeforeCompute,
            .renderer = "Adreno (TM) 610",
            .version = "V@415.0",
            .reason = "The OpenGL ES driver 415.0 of the Adreno 610 runs a dispatch before a \"glCopyBufferSubData\" in front of it when a dispatch came before that copy too, so the copy reads what the later dispatch wrote, which a phone of Android 10 showed, where a memory barrier changed nothing and a flush after the copy kept the order.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::BindWrittenUniforms,
            .renderer = "Adreno (TM) 610",
            .version = "V@415.0",
            .reason = "The OpenGL ES driver 415.0 of the Adreno 610 runs a dispatch inside a \"GL_TIME_ELAPSED\" query with the uniforms of the dispatch before it when their buffer changed and stayed bound and a flush came between them, which a phone of Android 10 showed, while a binding of the same range, a storage buffer and a draw read the new bytes, so a write to a uniform buffer binds it again.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::ClearUnneededContents,
            .renderer = "Adreno (TM) 610",
            .version = "V@415.0",
            .reason = "The OpenGL ES driver 415.0 of the Adreno 610 loses a pass that starts with \"glInvalidateFramebuffer\" when an earlier pass of the frame cleared the same framebuffer inside a timer query, so the target keeps the cleared color, which a phone of Android 10 showed, while a clear in place of the invalidate, a flush between the two passes and a discard at the end of a pass keep it, so a pass clears the attachments whose contents it does not need.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::NoBlockCopies,
            .renderer = "Android Emulator OpenGL ES Translator (ANGLE",
            .reason = "The OpenGL ES translator of the Android emulator on ANGLE drops the blocks that \"glCompressedTexSubImage3D\" takes from the start of a buffer, whose offset of 0 it reads as no data, and those of a level smaller than a block when the call names one layer, without an error, which the arm64 image of Android 17 showed on macOS, so no compressed format takes blocks from a buffer there.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::RefusesKeptPrograms,
            .renderer = "Android Emulator OpenGL ES Translator (ANGLE",
            .reason = "The OpenGL ES translator of the Android emulator on ANGLE hands over the code of a program and links no program from it, in the same context and without a reason, which the arm64 image of Android 17 showed on macOS, so the device keeps no programs there and compiles them in every run.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::NoDepthLayers,
            .renderer = "Android Emulator OpenGL ES Translator (Google SwiftShader)",
            .version = "SwiftShader 4.0.0",
            .reason = "The OpenGL ES translator of the Android emulator on SwiftShader 4.0.0.1 lands the draws of a pass into a layer after the first of a depth texture of an array in another layer, for every depth format, so the depth drawn into the third layer of an array of three reads in the second one and the third one keeps none, which the x86_64 images of Android 17 showed on a Linux host, so a pass draws depth only into the first layer there.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::ClearSamplesByDrawing,
            .renderer = "Google SwiftShader",
            .version = "SwiftShader 4.0.0",
            .reason = "The OpenGL ES of SwiftShader 4.0.0.1, which the Android emulator draws through on a Linux host, clears only one sample of a multisampled renderbuffer of the sRGB, 10-bit and float formats, so its resolve reads the clear color divided by the count of samples, while its draws reach every sample, and a draw whose draw buffers leave the first attachment out reaches only one sample of a later attachment in every format, which the x86_64 images of Android 17 and SwiftShader on Linux showed, so a pass clears a multisampled attachment by drawing into a framebuffer that holds it alone.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::MakeFloatDepthWithStencil,
            .renderer = "Google SwiftShader",
            .version = "SwiftShader 4.0.0",
            .reason = "The OpenGL ES of SwiftShader 4.0.0.1, which the Android emulator draws through on a Linux host, writes the depth that a draw gives a texture of \"GL_DEPTH_COMPONENT32F\" in other places than its lookups read, so a plane drawn into the left half reads as every other whole row, while its clears and the other depth formats keep their texels, so a texture of 32-bit float depth takes a stencil plane there.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::NoColorlessFragmentDepth,
            .renderer = "Google SwiftShader",
            .version = "SwiftShader 4.0.0",
            .reason = "The OpenGL ES of SwiftShader 4.0.0.1, which the Android emulator draws through on a Linux host, skips the fragment stage of a draw whose color writes are all closed, whether by \"glColorMask\" or by \"GL_NONE\" draw buffers, and with it the depth that the stage writes through \"gl_FragDepth\", which the OpenGL ES 3.0 of its Linux libraries showed, so a depth prepass with logarithmic depth leaves the depth of clip space, which the lit draws fail against, and 3D views skip the depth prepass with logarithmic depth there.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::NoDepthReadsBesideComparisons,
            .renderer = "Android Emulator OpenGL ES Translator (Google SwiftShader)",
            .version = "SwiftShader 4.0.0",
            .reason = "The OpenGL ES translator of the Android emulator on SwiftShader 4.0.0.1 breaks the comparisons of a draw that also samples a depth texture through a sampler that does not compare, any depth texture, so every light that reads a shadow map comes out as 0, against GLSL ES 3.00 and OpenGL ES 3.0, which give each unit the comparison of its own sampler, which the x86_64 images of Android 17 showed on a Linux host, so 3D views draw without shadows there.",
        },
        {
            .api = Api::OpenGlEs,
            .issue = Issue::NoLargeComputePrograms,
            .renderer = "SwiftShader Device",
            .reason = "The OpenGL ES of ANGLE on SwiftShader never finishes the compute program that traces the paths of 3D, which the Android emulator showed on Linux, where it held 13 GB of memory after 12 minutes and still compiled, so 3D views trace no paths there.",
        },
        {
            .api = Api::OpenGl,
            .issue = Issue::NoAnisotropy,
            .renderer = "llvmpipe",
            .lastVersionNumber = makeMesaVersion(26, 0, 4095),
            .reason = "The llvmpipe of Mesa up to 26.0 takes the samples and the level of detail of anisotropic filtering from the slopes of the coordinate between neighboring pixels and ignores the slopes that \"textureGrad\" gives it, which Mesa 26.0.8 on Linux showed, where a lookup at points that jump from one pixel to the next read the smallest level.",
        },
        {
            .api = Api::Vulkan,
            .issue = Issue::NoObjectNames,
            .renderer = "GFXStream",
            .lastVersionNumber = makeMesaVersion(24, 2, 4095),
            .reason = "The gfxstream Vulkan driver of Mesa 24.2 in the Android emulator reads the handle of an image that \"vkSetDebugUtilsObjectNameEXT\" names as an object of the Vulkan runtime of Mesa, which its images are not, and crashes on a null pointer, which the x86_64 image of Android Automotive 16 showed on a Linux host, so objects take no names there.",
        },
        {
            .api = Api::WebGl2,
            .issue = Issue::LosesReadFramebuffer,
            .version = "Chromium",
            .reason = "The WebGL2 of Chrome now and then reads from another framebuffer than the one that the page bound to \"READ_FRAMEBUFFER\" and refuses every blit with \"INVALID_OPERATION\" until the page binds it again, which Chrome 159 on macOS showed, so the device binds that framebuffer before every blit and readback.",
        },
        {
            .api = Api::WebGl2,
            .issue = Issue::InvalidatesEveryLayer,
            .version = "WebGL",
            .reason = "The WebGL2 of a browser that draws through ANGLE on Metal loses every layer of a mip level of an array or a volume texture once \"glInvalidateFramebuffer\" names one of them, against OpenGL ES 3.0, which invalidates the attached layer alone, which Chrome 159 on macOS showed, and a page cannot tell which browsers draw that way, so a pass clears a layer whose contents it does not need and keeps one that it would discard.",
        },
        {
            .api = Api::WebGl2,
            .issue = Issue::RefusesIndexReads,
            .version = "Chromium",
            .reason = "The WebGL2 of Chrome reports \"INVALID_OPERATION\" once a fence passes a copy into a buffer of indices whose usage says that the page reads it, although the bytes arrive right, since it binds that buffer to a target that takes no indices, which Chrome 159 on macOS showed, so the device reads indices back through a buffer whose usage names a copy.",
        },
        {
            .api = Api::WebGl2,
            .issue = Issue::AsksDeletedPrograms,
            .version = "Chromium",
            .reason = "The WebGL2 of Chrome reports \"INVALID_VALUE\" for a program that the page deletes while the driver still links it, since the browser reads the result of the link from the program that is gone, which Chrome 159 on macOS showed, so the device deletes such a program once the driver is done with it.",
        },
    });
    return kEntries;
}

std::optional<std::string_view> DriverIssues::find(const Driver& driver, Issue issue) noexcept {
    const std::span<const Entry> entries = getEntries();
    // clang-format off
    const auto entry = std::ranges::find_if(entries, [&](const Entry& candidate) {
        return matches(candidate, driver, issue);
    });
    // clang-format on
    if (entry == entries.end()) {
        return std::nullopt;
    }

    return entry->reason;
}

std::uint64_t DriverIssues::readMesaVersion(std::string_view version) noexcept {
    constexpr std::string_view kMarker = "Mesa ";
    const std::size_t start = version.find(kMarker);
    if (start == std::string_view::npos) {
        return 0;
    }

    // The version reads as numbers between dots, such as 26.0.8 in `Mesa 26.0.8-1ubuntu0.3`, and a part that is missing counts as 0.
    std::array<std::uint32_t, 3> parts{};
    const char* position = version.data() + start + kMarker.size();
    const char* const end = version.data() + version.size();
    for (std::size_t index = 0; index < parts.size(); ++index) {
        const std::from_chars_result read = std::from_chars(position, end, parts[index]);
        if (read.ec != std::errc() && index == 0) {
            return 0;
        }

        if (read.ec != std::errc()) {
            break;
        }

        position = read.ptr;
        if (position == end || *position != '.') {
            break;
        }

        ++position;
    }

    return makeMesaVersion(parts[0], parts[1], parts[2]);
}

bool DriverIssues::matches(const Entry& entry, const Driver& driver, Issue issue) noexcept {
    if (entry.api != driver.api || entry.issue != issue || driver.renderer.find(entry.renderer) == std::string_view::npos) {
        return false;
    }

    if (!entry.version.empty() && driver.version.find(entry.version) == std::string_view::npos) {
        return false;
    }

    return entry.lastVersionNumber == 0 || driver.versionNumber <= entry.lastVersionNumber;
}

} // namespace haylen::gpu
