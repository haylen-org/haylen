import re
from typing import ClassVar

from haylen.core.repository import Repository


class SdlConditionsTest:
    """The SDL layer holds only SDL, so a condition on the system in a source of `engine/src/runtime/sdl` only chooses what SDL itself offers on that system, such as its hints, its subsystems, the properties of its windows or the context of OpenGL that it makes. What a platform does around SDL reaches the layer as a service or as a part that the entry of the platform hands the runtime, and lives in the folders of the platforms, such as `sdl/apple` and `sdl/linux`."""

    FOLDER = Repository.ENGINE / "src" / "runtime" / "sdl"
    CONDITION = re.compile(r"^\s*#\s*(?:if|ifdef|ifndef|elif)\b\s*(.*?)\s*$", re.MULTILINE)
    SYSTEM_MACRO = re.compile(r"\b(?:_WIN32|_WIN64|__APPLE__|__MACH__|TARGET_OS_\w+|__ANDROID__|__EMSCRIPTEN__|__linux__|__unix__)\b")
    # Each condition that a source may hold, with the resource of SDL that it chooses.
    ALLOWED: ClassVar[dict[str, dict[str, str]]] = {
        "Events.hpp": {
            "defined(__APPLE__)": "The header of the targets of Apple that the next conditions read.",
            "defined(__APPLE__) && TARGET_OS_TV": "SDL reports the touch surface of the Apple TV remote as touches.",
            "defined(__APPLE__) && !TARGET_OS_OSX": "SDL reports the states of the app of UIKit as events.",
        },
        "GlContext.cpp": {
            "defined(_WIN32)": "SDL hands on the answers of `wglGetProcAddress` that are no address, and the device context of the window of Windows that SDL opened.",
            "defined(__linux__)": "The EGL objects that SDL made on Linux, or the properties of the window of X11 that SDL opened.",
            "defined(__EMSCRIPTEN__)": "The context that SDL makes on a page is a WebGL2 context, which the browser may lose.",
        },
        "GlContext.hpp": {
            "defined(__EMSCRIPTEN__)": "The context that SDL makes on a page is a WebGL2 context, which the browser may lose.",
        },
        "Hints.cpp": {
            "defined(__APPLE__)": "The header of the targets of Apple that the next conditions read.",
            "defined(__EMSCRIPTEN__)": "The hints of SDL that name the canvas of the page.",
            "!defined(__APPLE__) || TARGET_OS_OSX": "The hints of the gamepads of SDL, which UIKit apps do not start.",
            "defined(__linux__)": "The hint of SDL that orders the window systems of Linux.",
        },
        "Runtime.cpp": {
            "!defined(__APPLE__) || TARGET_OS_OSX": "The gamepads of SDL, which UIKit apps do not start.",
            "defined(_WIN32) || defined(__linux__)": "The text input of SDL, through which Windows and Linux type.",
        },
        "Runtime.hpp": {
            "defined(__APPLE__)": "The header of the targets of Apple that the next conditions read.",
            "!defined(__APPLE__) || TARGET_OS_OSX": "The gamepads of SDL, which UIKit apps do not start.",
            "defined(_WIN32) || defined(__linux__)": "The text input of SDL, through which Windows and Linux type.",
        },
        "Window.cpp": {
            "defined(__APPLE__)": "SDL counts the desktop of macOS in points, and the header of the targets of Apple.",
            "defined(__APPLE__) && TARGET_OS_OSX": "The property of the window of AppKit that SDL opened.",
            "defined(_WIN32)": "The property of the window of Windows that SDL opened.",
            "defined(__linux__)": "The properties of the window of X11 or Wayland that SDL opened.",
            "defined(__EMSCRIPTEN__)": "The canvas that SDL draws into, whose size the page decides, and its WebGL2 context.",
        },
    }

    @staticmethod
    def conditions(text: str) -> list[str]:
        """The conditions on the system that a source holds, without the directive."""
        return [condition for condition in SdlConditionsTest.CONDITION.findall(text) if SdlConditionsTest.SYSTEM_MACRO.search(condition)]

    def test_the_sdl_layer_asks_the_system_only_for_resources_of_sdl(self):
        found = []
        for path in sorted([*SdlConditionsTest.FOLDER.glob("*.cpp"), *SdlConditionsTest.FOLDER.glob("*.hpp")]):
            allowed = SdlConditionsTest.ALLOWED.get(path.name, {})
            found += [f"{path.relative_to(Repository.ROOT).as_posix()}: #if {condition}" for condition in SdlConditionsTest.conditions(path.read_text(encoding="utf-8")) if condition not in allowed]
        assert found == []

    def test_every_allowed_condition_is_still_in_its_source(self):
        unused = []
        for name, allowed in SdlConditionsTest.ALLOWED.items():
            held = set(SdlConditionsTest.conditions((SdlConditionsTest.FOLDER / name).read_text(encoding="utf-8")))
            unused += [f"{name}: {condition}" for condition in allowed if condition not in held]
        assert unused == []

    def test_the_scan_finds_every_condition_on_the_system(self):
        source = "#if defined(__APPLE__)\n#elif defined(_WIN32)\n#endif\n#if defined(NDEBUG)\n#endif\n#ifdef __EMSCRIPTEN__\n#endif\n  #  if TARGET_OS_TV\n#endif\n"
        assert SdlConditionsTest.conditions(source) == ["defined(__APPLE__)", "defined(_WIN32)", "__EMSCRIPTEN__", "TARGET_OS_TV"]
