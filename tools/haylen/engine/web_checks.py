import json
import os
import re
import shutil
import tempfile
from collections.abc import Callable
from pathlib import Path
from typing import ClassVar

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.unsupported_target_error import UnsupportedTargetError
from haylen.core.folders import Folders
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.core.tooling_context import ToolingContext
from haylen.engine.caching_handler import CachingHandler
from haylen.engine.headless_browser import HeadlessBrowser
from haylen.engine.headless_firefox import HeadlessFirefox
from haylen.engine.served_site import ServedSite
from haylen.engine.side_module_check import SideModuleCheck
from haylen.engine.suite_shard import SuiteShard
from haylen.engine.web_start_report import WebStartReport
from haylen.model.configuration import Configuration
from haylen.model.graphics_api import GraphicsApi
from haylen.model.package_layout import PackageLayout
from haylen.model.product_request import ProductRequest
from haylen.model.web_site_files import WebSiteFiles
from haylen.pipeline.app_pipeline import AppPipeline
from haylen.pipeline.report_printer import ReportPrinter
from haylen.sdk.host_tools import HostTools
from haylen.sdk.sdk_catalog import SdkCatalog
from haylen.sdk.sdk_selector import SdkSelector
from haylen.toolchains.emscripten import Emscripten


class WebChecks:
    """The checks of the web: apps of `engine/tests/data` whose sites the web backend builds, with the runtime of the web player or in Release with a runtime of their own, whose pages a headless browser opens while a driver of `engine/tests/web` follows the steps that each page reports. The error screen check runs on WebGPU and on WebGL2, or on the API that `api` names, and the others draw through the first API that starts, or through the one that `api` names."""

    TARGET = "web"
    # The whole log of every page whose check failed, which the error of the check names and continuous integration keeps with the failed job, and the lines of it that the error shows.
    PAGE_LOGS = Repository.LOGS / "web-checks"
    SHOWN_LOG_LINES = 20
    DATA = Repository.ENGINE / "tests" / "data"
    DRIVERS = Repository.ENGINE / "tests" / "web"
    # The error screen check: an app that stops with an error at a key, whose page opens in a browser that lets the page write the clipboard, one that refuses it and one that treats the page as no secure context, on each graphics API, since a restart makes a new GPU device.
    ERROR_SCREEN_STEPS: ClassVar[dict[str, list[str]]] = {
        "granted": ["ready", "drew on after a canvas of the page", "stopped", "copied", "restarted by the key", "stopped again", "restarted by a click"],
        "refused": ["ready", "stopped", "refused"],
        "insecure": ["ready", "stopped", "refused"],
    }
    ERROR_SCREEN_BROWSERS: ClassVar[dict[str, str]] = {
        "granted": "lets the page write the clipboard",
        "refused": "refuses the clipboard",
        "insecure": "treats the page as no secure context",
    }
    # The mode that opens on every graphics API, since its restarts make new GPU devices, while the clipboard of the other modes works the same whatever draws the page.
    ERROR_SCREEN_EVERY_API = "granted"
    # A page that names a graphics API that the engine does not know shows the reason instead of waiting for an app that never starts.
    UNKNOWN_API_STEPS: ClassVar[list[str]] = ["reported", "shown"]
    # The wake lock check: an app that keeps the screen on from its start and lets it sleep at a key, in a browser that grants the wake lock, one that refuses it and one without its API, which only warns while the app runs on.
    WAKE_LOCK_STEPS: ClassVar[dict[str, list[str]]] = {
        "granted": ["ready", "taken", "taken when shown", "released when the app lets the screen sleep"],
        "refused": ["ready", "warned", "runs on"],
        "missing": ["ready", "warned", "runs on"],
    }
    WAKE_LOCK_BROWSERS: ClassVar[dict[str, str]] = {"granted": "grants the wake lock", "refused": "refuses the wake lock", "missing": "has no Screen Wake Lock API"}
    # The screens check: an app that asks to see every screen at a key, in a browser with two screens that grants the permission "window-management", one that denies it and one without the Window Management API.
    SCREENS_STEPS: ClassVar[dict[str, list[str]]] = {
        "granted": ["ready", "sees every screen"],
        "denied": ["ready", "refused"],
        "missing": ["ready", "unsupported"],
    }
    # The two screens of the browser, side by side.
    TWO_SCREENS = "--screen-info={1280x800}{1280x800}"
    SCREENS_BROWSERS: ClassVar[dict[str, str]] = {"granted": "grants every screen", "denied": "denies every screen", "missing": "has no Window Management API"}
    # The canvas check: a page in a desktop window of density 2 whose canvas, of a window that `haylen.json` keeps from resizing, fills the page and follows a resize and a move to a screen of density 1, when the first graphics API starts, when the browser offers no WebGPU adapter, so the window of WebGL2 opens on the canvas after the window of WebGPU closed, and in the Worker mode.
    CANVAS_STEPS: ClassVar[dict[str, list[str]]] = {
        "first": ["ready", "fills the page", "follows a resize", "follows the density"],
        "fallback": ["ready", "fell back to WebGL2", "fills the page", "follows a resize", "follows the density"],
        "worker": ["ready", "fills the page", "follows a resize", "follows the density"],
        "noGraphics": ["showed the failure"],
    }
    CANVAS_BROWSERS: ClassVar[dict[str, str]] = {
        "first": "starts the graphics API of the page",
        "fallback": "offers no WebGPU adapter",
        "worker": "runs the app in the Worker mode",
        "noGraphics": "offers no graphics API to the canvas of the app",
    }
    # The densities of the screens of the canvas check whose pixels are no whole number in each point, as on many phones and on desktops at 125 percent, and the steps of their windows, which the driver sizes.
    CANVAS_DENSITIES = ("1.25", "2.75")
    CANVAS_WINDOWS: ClassVar[list[str]] = ["ready", *(f"draws every pixel of a window of {size}" for size in ("803 by 707", "806 by 711", "811 by 723", "905 by 634", "907 by 641", "1001 by 777"))]
    # The text input check: a field that the app focuses on its own opens no keyboard of a phone, under the turn screen, without a tap or right after a tap on a button, and takes the keys of a desktop at once, then a press and a release that arrive at once on each field of a sheet, by a finger of a phone or by the mouse of a desktop, and keys typed right after them, which must reach the field pressed, also a text field while another one edits through the same text field of the page and the secret field while a text field edits, and a text area whose paragraph scrolls under a finger or the wheel and that keeps editing and taking the keys after it.
    TEXT_INPUT_STEPS: ClassVar[dict[str, list[str]]] = {
        "touch": [
            "ready",
            "the app focused a field",
            "no field takes the focus under the turn screen",
            "the field that the app focused waits for a tap",
            "the app focused the second field",
            "a field that the app focused after a tap on a button waits for a tap",
            "the first field took the keys",
            "the second text field took the keys",
            "the secret field took the keys",
            "the field of the page selects its text",
            "the engine heard a move of the caret before it wrote over it",
            "the field took the keys pressed before the engine edited it",
            "the text area took a tap and the keys",
            "the text area scrolled",
            "the text area keeps editing after it scrolled",
            "the text area took the keys after it scrolled",
        ],
        "mouse": [
            "ready",
            "the app focused a field",
            "the field that the app focused takes the keys at once",
            "the first field took the keys",
            "the second text field took the keys",
            "the secret field took the keys",
            "the field of the page selects its text",
            "the engine heard a move of the caret before it wrote over it",
            "the field took the keys pressed before the engine edited it",
            "the text area took a tap and the keys",
            "the text area scrolled",
            "the text area keeps editing after it scrolled",
            "the text area took the keys after it scrolled",
        ],
    }
    TEXT_INPUT_BROWSERS: ClassVar[dict[str, str]] = {"touch": "emulates a phone with a touch screen", "mouse": "clicks with the mouse of a desktop"}
    # The gestures check: the fingers of a tablet with a touch screen reach the gesture arena of the UI, so a tap presses a button, a drag that starts on a tile scrolls its shelf and presses nothing, and the finger of a touch stick stays with the stick past its circle while a second finger turns the camera of the app, on the page and in the Worker mode.
    GESTURES_STEPS: ClassVar[list[str]] = [
        "ready",
        "the page keeps the touch from the gestures of the browser",
        "a tap presses the button",
        "a drag that starts on a tile scrolls the shelf",
        "the stick keeps its finger past its circle while a second finger turns the camera",
        "leaves the keys of the browser to it",
        "the drag presses no tile",
    ]
    # The native views check: the element of a focusable native view of the layered mode lies in the mirror of the UI for screen readers in the place of its node and on the box of its node, a click on the view reaches the view, the menu that opens over the view takes its clicks, Tab and Shift and Tab pass through the controls of the view in the order of the GUI, the view follows its node as the list around it scrolls, and the node reports the failure of a view that takes no parameters when they change, on the page and in the Worker mode.
    NATIVE_VIEWS_STEPS: ClassVar[list[str]] = [
        "ready",
        "the mirror holds the view in the place of its node",
        "the view lies on its node",
        "a click on the view reaches the view",
        "the menu opens",
        "the menu over the view takes its clicks",
        "the button before the view takes the focus",
        "Tab enters the view at its first control",
        "Tab moves among the controls of the view",
        "Tab leaves the view for the control after its node",
        "Shift and Tab enter the view at its last control",
        "Shift and Tab move among the controls of the view",
        "Shift and Tab leave the view for the control before its node",
        "the view follows its node through a scroll",
        "a view that takes no parameters fails when they change",
    ]
    # The calendar check: the day that starts the weeks and the clock of a few languages, in a browser that tells the week of `Intl.Locale` and in one that does not, whose first day comes from the data of the CLDR, and the numbers and the name of a month that a browser alone writes in another way than its language.
    CALENDAR_STEPS: ClassVar[dict[str, list[str]]] = {
        "told": ["ready", "monday for German", "sunday for American English", "saturday for the Arabic of Egypt", "the numbers of a language", "the Greek name of a month"],
        "untold": ["ready", "monday for German", "sunday for American English", "saturday for the Arabic of Egypt"],
    }
    CALENDAR_BROWSERS: ClassVar[dict[str, str]] = {"told": "tells the week of a language", "untold": "does not tell the week of a language"}
    # The audio route check: the mix of an app that follows the output takes the layout of the speakers of the page, rounded down to a layout of the mixer, and follows the speakers that the person plugs in, while the page hands the destination of its context the channels of the output. A long frame leaves a queue of sound that outlasts the next one. The audio session of the page takes the requests of the app and tells it an interruption. A key starts the sound that a browser held back since the page asked for it outside of an input. All hold on the page and in the Worker mode.
    AUDIO_ROUTE_STEPS: ClassVar[list[str]] = [
        "ready",
        "plays the speakers of the page",
        "hands the destination the channels of the output",
        "follows speakers that the person plugs in",
        "follows speakers that the person plugs in in its layout",
        "tells no route change for the first speakers",
        "rounds the speakers down to a layout of the mixer",
        "rounds the speakers down to a layout of the mixer in its layout",
        "tells headphones of the same speakers",
        "plays along with other apps",
        "takes the session of a music player",
        "hears an interruption",
        "hears its end",
        "plays again after the interruption",
        "hears another interruption",
        "ends an interruption that the browser never ends at a key",
        "plays before it refuses the sound that a call keeps",
        "refuses the sound that a call keeps",
        "plays before it gives the sound back to an app that asks",
        "gives the sound back to an app that asks",
        "queues more sound than a long frame takes",
        "waits for a resume that the browser holds back",
        "starts the sound that waits at a key",
    ]
    # The steps of the clipboard check on the error screen before its report reaches the clipboard.
    ERROR_REPORT_STEPS: ClassVar[tuple[str, ...]] = ("stopped", "kept the report off until the press ends")
    # The clipboard check: a browser that starts a write of the clipboard only inside the handler of an input of the person, as Safari does, refuses the write that the app asks for on its own and takes the one that a tap of a finger on a tablet or a click of the mouse of a desktop on a button of the UI asks for, and then the report of the error screen once the press of its copy button ends and not before, on the page and in the Worker mode.
    CLIPBOARD_STEPS: ClassVar[dict[str, list[str]]] = {
        "touch": [
            "ready",
            "refused without an input of the person",
            "found the button",
            "copied by a tap",
            "pressed keys while the browser refuses",
            *ERROR_REPORT_STEPS,
            "copied the report by a tap",
        ],
        "mouse": [
            "ready",
            "refused without an input of the person",
            "found the button",
            "took the dropped files",
            "copied by a click",
            "pressed keys while the browser refuses",
            *ERROR_REPORT_STEPS,
            "copied the report by a click",
        ],
    }
    CLIPBOARD_BROWSERS: ClassVar[dict[str, str]] = {"touch": "emulates a tablet with a touch screen", "mouse": "clicks with the mouse of a desktop"}
    # The gamepads check: two gamepads of the Gamepad API that press different buttons take a slot each, the second one keeps its slot while the first one is gone, and the first one takes its slot again once it connects again, with the runtime on the page and in the Worker mode.
    GAMEPADS_STEPS: ClassVar[list[str]] = ["ready", "connected two gamepads", "told two gamepads apart", "kept the other in its slot", "reconnected in its place", "pressed again in its place"]
    GAMEPADS_MODES: ClassVar[dict[str, str]] = {"page": "runs the app on the page", "worker": "runs the app in the Worker mode"}
    # The match check: one match between the headless player of this machine and a page over each link that the two share, WebRTC, WebTransport and a WebSocket, on the page and in the Worker mode. Each match names its link, the side that connects and what its page does. Over WebTransport and a WebSocket the page also loses its connection once and comes back as the same player.
    MATCH_STEPS: ClassVar[list[str]] = ["waited for the page", "reached the page", "reached the native app", "heard the page leave"]
    MATCH_RETURN_STEPS: ClassVar[list[str]] = [
        "waited for the page",
        "reached the page",
        "reached the native app",
        "finished the first match",
        "told the page of the loss",
        "told the native app of the loss",
        "brought the page back",
        "brought the native app back",
        "heard the page leave",
    ]
    MATCHES: ClassVar[tuple[tuple[str, str, str, str], ...]] = (
        ("web-rtc", "page", "page", "connects to a native app over WebRTC"),
        ("web-rtc", "native", "worker", "answers a native app over WebRTC in the Worker mode"),
        ("web-transport", "page", "page", "connects to a native server over WebTransport"),
        ("web-transport", "page", "worker", "connects to a native server over WebTransport in the Worker mode"),
        ("web-socket", "page", "page", "connects to a native server over a WebSocket"),
        ("web-socket", "page", "worker", "connects to a native server over a WebSocket in the Worker mode"),
    )
    HEADLESS_PLAYER = HostTools.Tool(name="haylen-headless", title="headless player", purpose="which plays the native side of the match check")
    # The XR check: a page with the WebXR of a headset that the driver moves, presses, hides and takes off draws both eyes of a session through WebGL2 once a key asks for it, while a page that draws through WebGPU in a browser without the binding of WebXR and WebGPU, or that runs the app in the Worker mode, tells the app why it runs no session.
    XR_STEPS: ClassVar[list[str]] = [
        "told the mode that the headset runs",
        "told the mode that the headset lacks",
        "refused a session without an input of the person",
        "opened a session after a key",
        "asked the browser for the space of the session",
        "took the views of both eyes",
        "drew both eyes",
        "followed the head",
        "heard the trigger of the controller",
        "ran the motor of the controller",
        "ran on while the headset hid the session",
        "showed the session again",
        "heard the end that the person gave the session",
        "opened another session",
    ]
    XR_REFUSED_STEPS: ClassVar[list[str]] = ["told that the page runs no session", "told the reason", "refused a session"]
    # The fullscreen check: each promise settles once the window reports its mode, and a change that a newer one replaces fails with the code `denied`.
    FULLSCREEN_STEPS: ClassVar[list[str]] = ["ready", "entered", "heard", "left", "replaced", "replacing", "ends windowed"]
    # The orientation check: a phone held in portrait shows the turn screen of the page over an app that takes landscape while the app runs on, the screen goes away once the phone turns, and the lock of the app replaces the orientation of `haylen.json`.
    ORIENTATION_STEPS: ClassVar[list[str]] = [
        "ready",
        "counts as mobile",
        "shown in portrait",
        "runs under it",
        "fits its design under it",
        "hidden in landscape",
        "shown for the lock",
        "hidden for any",
        "shown for landscape again",
        "hidden to play anyway",
        "shown for a new lock",
    ]
    # The plugin check: a page whose permissions policy governs one feature that its plugin requires, with an error of the page, a plugin whose web module imports the module of the plugin it depends on, the script of an SDK, a method that needs an input of the person and a push message that the service worker of the site hands over, on the page and in the Worker mode, and a page whose server answers the script of the SDK with other content than its hash.
    PLUGIN_STEPS: ClassVar[list[str]] = [
        "checked",
        "lacks only the governed feature",
        "fails an error of the page as an exception",
        "fails a result that JSON cannot carry as an exception",
        "reaches the module of its dependency",
        "kept the newest events before the app started",
        "ran the script of its SDK once",
        "refused a call without an input of the person",
        "heard a push message through the service worker of the site",
        "answered a call after a key of the person",
        "stops its plugins in the reverse order of their start",
    ]
    CHANGED_SCRIPT_STEPS: ClassVar[list[str]] = ["named the script and its hash", "kept the script from running", "kept the app from starting"]
    # The editor check: a page of the web player of the web SDK in development whose editor builds a project file by file, runs it, turns a failed call of the page into an engine error, reloads, rejects and restores a module, applies a failing batch atomically, keeps the budget of the project, stops code that never ends, and on the page a finalizer that never ends, through the execution budget, pauses and resumes the app, runs it again in place while its audio output opens, stops it early and disposes of the runtime, without an error of the page, while the mirror of screen readers keeps the focus of the page through a reorder and the items of a menu in the menu, a page that names a development server without asking for development runs its app outside development, and a page that draws through WebGL2 hands its context back to the browser.
    EDITOR_PAGE = "editor-check.html"
    EDITOR_STEPS: ClassVar[list[str]] = [
        "ready",
        "debugged an error",
        "answered a failed start once",
        "told once why it draws no 3D",
        "drew 3D from a zipped package",
        "drew 3D from the files of the editor",
        "kept the storage namespace to one tab",
        "hid and showed the canvas",
        "reported the counters of the rendering",
        "sent and read binary messages",
        "loaded plugins before a run",
        "listed the extensions of an editor module",
        "ran",
        "stopped a failed page call",
        "reloaded",
        "rejected a syntax error",
        "restored",
        "applied atomically",
        "kept the project budget",
        "stopped endless code",
        "stopped an endless finalizer",
        "paused and resumed",
        "refused native code",
        "stopped early",
        "restarted cleanly",
        "disposed",
        "left the document to the site",
        "kept the focus through a reorder",
        "kept the focus through a reorder without moveBefore",
        "kept the items of a menu in the menu",
        "stayed outside development",
        "handed the WebGL2 context back",
    ]
    # The same page in the Worker mode, whose runtime runs in a dedicated worker that the page reaches for audio, input, gamepads, the mirror of screen readers, plugins and videos, and whose editor terminates a worker that stopped answering or that has not started.
    WORKER_HOSTING = "hosting=worker"
    WORKER_STEPS: ClassVar[list[str]] = [
        "ready",
        "refused an audio output",
        "debugged an error",
        "answered a failed start once",
        "answered what no app takes",
        "hid a button held at the start",
        "mirrored the interface",
        "answered through a plugin",
        "played a video",
        "drew 3D from a zipped package",
        "drew 3D from the files of the editor",
        "kept the storage namespace to one tab",
        "hid and showed the canvas",
        "reported the counters of the rendering",
        "sent and read binary messages",
        "loaded plugins before a run",
        "listed the extensions of an editor module",
        "ran",
        "reloaded",
        "rejected a syntax error",
        "restored",
        "applied atomically",
        "kept the project budget",
        "stopped endless code",
        "paused and resumed",
        "refused native code",
        "stopped early",
        "restarted cleanly",
        "disposed",
        "left the document to the site",
        "kept the focus through a reorder",
        "kept the focus through a reorder without moveBefore",
        "kept the items of a menu in the menu",
        "ready again",
        "terminated a stuck worker",
        "terminated before the worker started",
        "stayed outside development",
    ]
    # The memory check: a protected release with a medium and a large file that download on demand, while the memory of WebAssembly and the array buffers of the page stay far below the size of the files. A page without the files of the browser, or whose worker of the content store does not load, keeps the medium file in memory and refuses the large one for want of room.
    MEMORY_FILE_SIZE = 384 * 1024**2
    MEMORY_MEDIUM_SIZE = 16 * 1024**2
    MEMORY_WASM_LIMIT = MEMORY_FILE_SIZE // 2
    MEMORY_BUFFER_LIMIT = 64 * 1024**2
    MEMORY_SECONDS = 600
    # The context loss check: the browser loses the WebGL2 context of the canvas of the app and restores it, with the module on the page, in the Worker mode and on a page that hides meanwhile, and the app waits for the restore, goes on with its state on the restored context and draws.
    CONTEXT_LOSS_STEPS: ClassVar[dict[str, list[str]]] = {
        "page": ["ready", "lost the context", "waited for the browser", "restored", "went on", "drew again"],
        "worker": ["ready", "lost the context", "waited for the browser", "restored", "went on", "drew again"],
        "background": ["ready", "hidden", "lost and restored in the background", "went on", "drew again"],
    }
    CONTEXT_LOSS_BROWSERS: ClassVar[dict[str, str]] = {
        "page": "runs the app on the page",
        "worker": "runs the app in the Worker mode",
        "background": "hides the page while it loses and restores the context",
    }
    # The modes in which the browser takes WebGPU away for good, which start on WebGPU.
    GRAPHICS_CHANGE_STEPS: ClassVar[dict[str, list[str]]] = {
        "gone": ["ready", "lost WebGPU for good", "told the app before it started again", "drew again"],
        "goneWorker": ["ready", "lost WebGPU for good", "told the app before it started again", "drew again"],
        "nothing": ["ready", "lost WebGPU for good", "told why and offered to try again"],
    }
    GRAPHICS_CHANGE_BROWSERS: ClassVar[dict[str, str]] = {
        "gone": "takes WebGPU away from an app on the page",
        "goneWorker": "takes WebGPU away from an app in the Worker mode",
        "nothing": "takes every graphics API away",
    }
    # The loading check: the page of the template, with its logo, a page of the app without "#splash-logo", which shows the bar alone, and the default shell of "haylen_add_app" of the web player, which plays the zipped package of its address.
    LOADING_APPS: ClassVar[dict[str, str]] = {"web-loading": "with the logo of the template", "web-loading-bar": "without a logo"}
    # The start steps check: the console of the page of the template names each step of the start, so the log of a page whose app never starts names the step it stopped at. A page that starts names them all, also after its server refused a download once, and a page whose browser fails its configuration logs the failure that its splash shows and offers to try again.
    START_STEPS_APP = "web-loading"
    START_STEPS: ClassVar[dict[str, list[str]]] = {
        "started": ["named the start of the engine", "named the steps of the loader in order", "ended every wait of the start before the engine started"],
        "busyServer": ["named the start of the engine", "named the steps of the loader in order", "ended every wait of the start before the engine started"],
        "droppedConnection": [
            "dropped the connection in the middle",
            "started over the connection that dropped",
            "only grew over the connection that dropped",
            "started from the cache of the browser",
            "only grew from the cache of the browser",
            "took the runtime from the cache",
        ],
        "failedConfiguration": ["logged the failure", "offered to try again"],
        "unreadableRuntime": ["logged the failure", "offered to try again"],
    }
    START_STEPS_BROWSERS: ClassVar[dict[str, str]] = {
        "started": "lets the app start",
        "busyServer": "refuses the first download of the package",
        "droppedConnection": "loses its slow connection in the middle of the downloads and opens the page again from its cache",
        "failedConfiguration": "fails the download of the configuration",
        "unreadableRuntime": "cannot read the runtime script",
    }
    SHELL_PAGE = "haylen.html"
    MISSING_PACKAGE_STEPS: ClassVar[list[str]] = [
        "told why the app did not load",
        "told why again after a restart",
        "ran another package",
        "kept the token of the address to itself",
        "told the failure once",
    ]
    # The update check: two builds of one app at one address, whose files name the build that they come from, on a server that lets the browser keep every file but the page itself for a year.
    UPDATE_BUILDS = ("first", "second")
    UPDATE_FILES = ("source/main.lua", "plugins/badge/web/badge.js", "plugins/badge/web/build.js")
    UPDATE_LINES = ("The app of the update check comes from the {0} build.", "The web modules of the update check come from the {0} and the {0} build.")

    def __init__(self, context: ToolingContext, pipeline: AppPipeline) -> None:
        self.context = context
        self.pipeline = pipeline

    @staticmethod
    def query(api: str | None, *parameters: str) -> str:
        """The query of the address of a page, with the graphics API that `api` names and the other parameters, such as `hosting=worker`."""
        joined = [*([f"graphicsApi={api}"] if api else []), *parameters]
        return f"?{'&'.join(joined)}" if joined else ""

    @staticmethod
    def require_api(api: str | None) -> None:
        """Fails on a graphics API that no page of the web draws through."""
        if api is not None and api not in GraphicsApi.WEB:
            raise UnsupportedTargetError(f'The checks of the web draw through "{GraphicsApi.WEB[0]}" or "{GraphicsApi.WEB[1]}", not "{api}".')

    def run(self, api: str | None, shard: SuiteShard | None) -> dict[str, object]:
        """Runs every check, or the checks of a shard, which take their places in the order of the checks."""
        WebChecks.require_api(api)
        reports = {}
        for place, (name, check) in enumerate(self.checks().items()):
            if shard is None or shard.takes(place):
                reports[name] = check(api)
        return {"graphicsApi": api, "memory": reports.get("memory"), "shard": shard.describe() if shard else None}

    def checks(self) -> dict[str, Callable[[str | None], object]]:
        """Every check by its name, in the order in which they run and in which the shards share them."""
        return {
            "errorScreen": self.error_screen,
            "wakeLock": self.wake_lock,
            "fullscreen": self.fullscreen,
            "orientation": self.orientation,
            "plugins": self.plugins,
            "editor": self.editor,
            "memory": self.memory,
            "screens": self.screens,
            "canvas": self.canvas,
            "textInput": self.text_input,
            "gestures": self.gestures,
            "clipboard": self.clipboard,
            "gamepads": self.gamepads,
            "match": self.match,
            "loading": self.loading,
            "update": self.update,
            "contextLoss": self.context_loss,
            "graphicsChange": self.graphics_change,
            "nativeViews": self.native_views,
            "audioRoute": self.audio_route,
            "calendar": self.calendar,
            "xr": self.xr,
            "sideModule": self.side_module,
        }

    def web_player(self) -> Path:
        """The web player of the installed web SDK of the current engine sources, which the checks of the web serve with the packages they play."""
        described = self.pipeline.registry.target(WebChecks.TARGET)
        target = described.target.of_architecture(described.default_architectures[0])
        selector = SdkSelector(tuple(SdkCatalog(self.context.environment).manifests()), self.context.engine_revision.read())
        return selector.select(target, Configuration.RELEASE, None, ()).file("player")

    def site(self, app: Path) -> Path:
        """Builds the site of a check app with the web backend in Debug, with the zipped package that the runtime of the web player of the SDK plays, and verifies it, so the checks that look at the page, the browser and the engine link no runtime."""
        return self.build(ProductRequest(app, WebChecks.TARGET, Configuration.DEBUG, Configuration.RELEASE, None, player_runtime=True))

    def release_site(self, app: Path) -> Path:
        """Builds the site of a check app with the web backend in Release, with a runtime of its own that holds the bootstrap of its protected release, and verifies it, for the checks whose subject is that release."""
        return self.build(ProductRequest(app, WebChecks.TARGET, Configuration.RELEASE, Configuration.RELEASE, None))

    def build(self, request: ProductRequest) -> Path:
        product = self.pipeline.build(self.pipeline.prepare(self.pipeline.resolve(request, build_sdk=True)))
        ReportPrinter.verification(self.pipeline.verify(product), self.context.terminal, f"`{Repository.shown(product.path)}`")
        return product.path

    def drive(self, driver: str, browser: tuple[str, ...], purpose: str, *arguments: str, seconds: float = 0) -> dict:
        """Opens a page in a headless browser of its own and returns what the driver reported, with the last lines of the output of the browser as `browser`. The driver ends within `HeadlessBrowser.DRIVER_SECONDS` after the `seconds` of its page."""
        return self.drive_in(HeadlessBrowser(self.context, browser, purpose), driver, *arguments, seconds=seconds)

    def drive_in(self, headless: HeadlessBrowser | HeadlessFirefox, driver: str, *arguments: str, seconds: float = 0) -> dict:
        """Runs a driver against a headless browser that it starts, a Chrome through its debugging port or a Firefox through the address of its WebDriver BiDi server, and returns what the driver reported, with the last lines of the output of the browser as `browser`."""
        with headless as address:
            report = self.follow(address, driver, *arguments, seconds=seconds)
        report["browser"] = headless.last_lines
        return report

    def follow(self, address: int | str, driver: str, *arguments: str, seconds: float = 0) -> dict:
        """Runs a driver against a browser that runs and returns what the driver reported."""
        output = self.context.process.capture([Emscripten.node(), WebChecks.DRIVERS / driver, str(address), *arguments], seconds=seconds + HeadlessBrowser.DRIVER_SECONDS)
        return json.loads(output)

    @staticmethod
    def check_steps(report: dict, steps: list[str], page: str) -> None:
        """Fails on a page whose browser stopped answering, that reported an error or that missed one of the steps of its mode, with the last lines of its log and of the output of the browser, and keeps its whole log in a file of `PAGE_LOGS`, which continuous integration keeps with the failed job."""
        reached = [entry["name"] for entry in report["steps"] if entry["reached"]]
        if not report["stalled"] and not report["failure"] and reached == steps:
            return
        kept = WebChecks.keep_log(report["log"], page)
        details = WebChecks.failure_details(report)
        follow = f"The last lines of its log and of the output of the browser follow, and `{kept}` holds all of its log."
        if report["stalled"]:
            shown = f' It reached the step "{reached[-1]}".' if reached else " It reached no step."
            raise BuildError(f"{page} stopped answering: {report['stalled']}{shown} {follow}", details=details)
        if report["failure"]:
            raise BuildError(f"{page} reported an error: {report['failure']} {follow}", details=details)
        missed = [step for step in steps if step not in reached]
        if missed:
            raise BuildError(f'{page} missed the step "{missed[0]}". {follow}', details=details)
        raise BuildError(f"{page} reached other steps than the ones that the check lists, or in another order: {SchemaValidator.choices(reached, 'and')}. {follow}", details=details)

    @staticmethod
    def failure_details(report: dict) -> str:
        """The last lines of the log of a page that failed, then the last lines of the output of its browser."""
        log = "\n".join(report["log"][-WebChecks.SHOWN_LOG_LINES :])
        return f"{log}\n\nThe output of the browser:\n{report['browser'] or 'None.'}"

    @staticmethod
    def keep_log(lines: list[str], page: str) -> Path:
        """Writes the whole log of a page into a file named after the page and returns its path."""
        name = re.sub(r"[^a-z0-9]+", "-", page.lower()).strip("-")
        path = WebChecks.PAGE_LOGS / f"{name}.log"
        path.parent.mkdir(parents=True, exist_ok=True)
        path.write_text("\n".join(lines) + "\n", encoding="utf-8")
        return path

    def error_screen(self, api: str | None) -> None:
        """The browsers of this check draw through SwiftShader like the GPU tests of the web, so WebGPU starts on a machine without a GPU for it."""
        site = self.site(WebChecks.DATA / "web-error-screen")
        purpose = "the error screen check of the web"
        with ServedSite(site) as served:
            for place, each in enumerate([api] if api else GraphicsApi.WEB):
                modes = WebChecks.ERROR_SCREEN_STEPS if place == 0 else (WebChecks.ERROR_SCREEN_EVERY_API,)
                for mode in modes:
                    browser = WebChecks.ERROR_SCREEN_BROWSERS[mode]
                    self.context.terminal.step(f'Running the error screen check of the web on "{each}" in a headless browser that {browser}')
                    report = self.drive("error-screen-check.mjs", HeadlessBrowser.software_gpu(), purpose, served.page(WebChecks.query(each)), mode)
                    WebChecks.check_steps(report, WebChecks.ERROR_SCREEN_STEPS[mode], f'The page of the error screen check on "{each}" in a browser that {browser}')
            # A page that names an unknown graphics API draws its error screen through the first API that starts, so it opens with the checks of that API.
            if api in (None, GraphicsApi.WEB[0]):
                self.context.terminal.step('Running the error screen check of the web with the unknown graphics API "bogus" in a headless browser')
                report = self.drive("error-screen-check.mjs", HeadlessBrowser.software_gpu(), purpose, served.page(WebChecks.query("bogus")), "unknownApi")
                WebChecks.check_steps(report, WebChecks.UNKNOWN_API_STEPS, 'The page of the error screen check with the unknown graphics API "bogus"')
        unknown = "" if api == GraphicsApi.WEB[1] else " A page that named an unknown graphics API showed the reason."
        self.context.terminal.success(
            f"The error screen put its report on the clipboard where the browser allowed it, warned where the browser refused it or keeps it from pages served over plain http, and restarted the app from the key R and from its button, which drew again.{unknown}"
        )

    def wake_lock(self, api: str | None) -> None:
        site = self.site(WebChecks.DATA / "web-wake-lock")
        with ServedSite(site) as served:
            for mode, steps in WebChecks.WAKE_LOCK_STEPS.items():
                browser = WebChecks.WAKE_LOCK_BROWSERS[mode]
                self.context.terminal.step(f"Running the wake lock check of the web in a headless browser that {browser}")
                report = self.drive("wake-lock-check.mjs", (), "the wake lock check of the web", served.page(WebChecks.query(api)), mode)
                WebChecks.check_steps(report, steps, f"The page of the wake lock check in a browser that {browser}")
        self.context.terminal.success(
            "The page took the wake lock while the app kept the screen on, took it again when it showed after it hid and released it when the app let the screen sleep, and a browser that refused it or lacked it only warned."
        )

    def loading(self, api: str | None) -> None:
        """Opens the page of the template, a page without a logo and the default shell of the web player in browsers that draw through SwiftShader, as the start check of an app does, on the API that `api` names or on WebGPU. Every page shows the splash of the engine with its variables, and the console of the page of the template names each step of its start."""
        each = api or GraphicsApi.WEB[0]
        for app, splash in WebChecks.LOADING_APPS.items():
            site = self.release_site(WebChecks.DATA / app) if app == WebChecks.START_STEPS_APP else self.site(WebChecks.DATA / app)
            config = json.loads((site / WebSiteFiles.CONFIG).read_text(encoding="utf-8"))
            page = f'The page of the loading check {splash} on "{each}"'
            with ServedSite(site, CachingHandler) as served:
                self.context.terminal.step(f'Running the loading check of the web {splash} on "{each}" in a headless browser')
                report = self.drive(
                    WebStartReport.DRIVER,
                    HeadlessBrowser.software_gpu(),
                    "the loading check of the web",
                    served.page(WebChecks.query(each)),
                    str(WebStartReport.START_SECONDS),
                    seconds=WebStartReport.START_SECONDS,
                )
                if app == WebChecks.START_STEPS_APP:
                    self.start_steps(served, each)
            WebStartReport.check(report, each, page)
            WebStartReport.check_loading(report, config, page)
            WebStartReport.check_splash(report, page)
        self.loading_shell(each)
        self.context.terminal.success(
            "The percentage of the splash grew to 100% before the splash ended, the logo started to download before the runtime and the package, a page without a logo showed the bar alone, the page of the template and the default shell of the web player showed the splash of the engine with its variables, the bar never went back over a slow connection that dropped or from the cache of the browser, and the console of the page named each step of its start, the failure of a configuration that did not download and the one of a runtime script that the browser could not read."
        )

    def start_steps(self, served: ServedSite, api: str) -> None:
        """Opens the page of the template in a browser that lets the app start, in one that refuses the first download of the package, in one that loses its slow connection in the middle of the downloads and then opens the page again from its cache, in one that fails the download of the configuration and in one that cannot read the runtime script, and follows the steps of the start that its console names."""
        for mode, steps in WebChecks.START_STEPS.items():
            browser = WebChecks.START_STEPS_BROWSERS[mode]
            self.context.terminal.step(f"Running the start steps check of the web in a headless browser that {browser}")
            report = self.drive("start-steps-check.mjs", HeadlessBrowser.software_gpu(), "the start steps check of the web", served.page(WebChecks.query(api)), mode)
            WebChecks.check_steps(report, steps, f"The page of the start steps check in a browser that {browser}")

    def loading_shell(self, api: str) -> None:
        """Serves the web player of the web SDK with the zipped package of the loading app next to it and opens its default shell with the address of the package, and then with the address of a package that the server lacks."""
        page = f'The default shell of the web player in the loading check on "{api}"'
        with tempfile.TemporaryDirectory() as folder:
            site = Path(folder)
            shutil.copytree(self.web_player(), site, dirs_exist_ok=True)
            PackageLayout.of(WebChecks.DATA / "web-loading", {}, True).zip(site / WebSiteFiles.ARCHIVE)
            with ServedSite(site) as served:
                self.context.terminal.step(f'Running the loading check of the web with the default shell of the web player on "{api}" in a headless browser')
                address = served.page(f"{WebChecks.query(api)}&package={WebSiteFiles.ARCHIVE}", WebChecks.SHELL_PAGE)
                report = self.drive(
                    WebStartReport.DRIVER, HeadlessBrowser.software_gpu(), "the loading check of the web", address, str(WebStartReport.START_SECONDS), seconds=WebStartReport.START_SECONDS
                )
                self.context.terminal.step(f'Opening the default shell of the web player with a package that the server lacks on "{api}" in a headless browser')
                address = served.page(f"{WebChecks.query(api)}&package=missing.zip%3Ftoken%3Dsecret", WebChecks.SHELL_PAGE)
                missing = self.drive("start-steps-check.mjs", HeadlessBrowser.software_gpu(), "the start steps check of the web", address, "missingPackage")
        WebChecks.check_steps(missing, WebChecks.MISSING_PACKAGE_STEPS, f"{page} with a package that the server lacks")
        WebStartReport.check(report, api, page)
        WebStartReport.check_loading(report, None, page)
        WebStartReport.check_splash(report, page)

    def update(self, api: str | None) -> None:
        """Opens two release builds of one app one after the other in one browser, from a server that lets it keep every file but the page itself for a year, so the second build starts while the cache of the browser holds the files of the first one."""
        each = api or GraphicsApi.WEB[0]
        folder = Repository.BUILD / "tests" / "web-update"
        with tempfile.TemporaryDirectory() as place:
            builds = [self.update_build(folder, build, Path(place) / build) for build in WebChecks.UPDATE_BUILDS]
            served_folder = Path(place) / "served"
            served_folder.mkdir()
            headless = HeadlessBrowser(self.context, HeadlessBrowser.software_gpu(), "the update check of the web")
            reports = {}
            with ServedSite(served_folder, CachingHandler) as served, headless as address:
                for build, site in zip(WebChecks.UPDATE_BUILDS, builds, strict=True):
                    Folders.remove(served_folder)
                    shutil.copytree(site, served_folder)
                    self.context.terminal.step(f'Opening the {build} build of the update check of the web on "{each}" in a headless browser')
                    page = served.page(WebChecks.query(each))
                    reports[build] = self.follow(address, WebStartReport.DRIVER, page, str(WebStartReport.START_SECONDS), seconds=WebStartReport.START_SECONDS)
        for build, report in reports.items():
            report["browser"] = headless.last_lines
            page = f'The page of the {build} build of the update check on "{each}"'
            WebStartReport.check(report, each, page)
            WebChecks.check_build(report, build, page)
        self.context.terminal.success("The second build of a site started with all of its own files while the browser still held the files of the first build under the same names.")

    def update_build(self, folder: Path, build: str, site: Path) -> Path:
        """Builds the app of the update check with the name of the build in its files and copies its site to `site`."""
        Folders.remove(folder)
        shutil.copytree(WebChecks.DATA / "web-update", folder)
        for name in WebChecks.UPDATE_FILES:
            path = folder / name
            path.write_text(re.sub(rf"\b{WebChecks.UPDATE_BUILDS[0]}\b", build, path.read_text(encoding="utf-8")), encoding="utf-8")
        shutil.copytree(self.release_site(folder), site)
        return site

    @staticmethod
    def check_build(report: dict, build: str, page: str) -> None:
        """Fails a page whose app or whose web modules come from another build than the one that the server holds."""
        texts = [entry["text"] for entry in report["log"]]
        for line in WebChecks.UPDATE_LINES:
            expected = line.format(build)
            if not any(expected in text for text in texts):
                raise BuildError(f'{page} did not log "{expected}", so it mixed its files with those of the build before it.', details="\n".join(texts[-WebChecks.SHOWN_LOG_LINES :]))

    def context_loss(self, api: str | None) -> None:
        """Only a WebGL2 context is lost and restored by the browser, while a lost WebGPU device gives way to a new device of its adapter, so the pages draw through WebGL2 and a run on WebGPU alone leaves the check to the runs of WebGL2. The site is a protected release, whose app loads a shader of its content at once, so the page must hold the shaders of its graphics API as the app starts. The browsers draw through SwiftShader like the GPU tests of the web."""
        each = GraphicsApi.WEB[1]
        if api not in (None, each):
            self.context.terminal.step(f'Leaving the context loss check of the web to the runs on "{each}", since it loses and restores a WebGL2 context')
            return
        site = self.release_site(WebChecks.DATA / "web-context-loss")
        with ServedSite(site) as served:
            for mode, steps in WebChecks.CONTEXT_LOSS_STEPS.items():
                browser = WebChecks.CONTEXT_LOSS_BROWSERS[mode]
                query = WebChecks.query(each, *([WebChecks.WORKER_HOSTING] if mode == "worker" else []))
                self.context.terminal.step(f"Running the context loss check of the web in a headless browser that {browser}")
                report = self.drive("context-loss-check.mjs", HeadlessBrowser.software_gpu(), "the context loss check of the web", served.page(query), mode)
                WebChecks.check_steps(report, steps, f"The page of the context loss check in a browser that {browser}")
        self.context.terminal.success(
            "The app waited while the browser held the WebGL2 context of its canvas lost and went on with its state on the context that the browser restored, which drew its texture, its render target with the shader of its content and its lit box of 3D, on the page, in the Worker mode and after a loss and a restore while the page was hidden."
        )

    def graphics_change(self, api: str | None) -> None:
        """Only an app that draws through WebGPU has another graphics API to go on with, so a run on WebGL2 alone leaves the check to the runs of WebGPU. The site is a protected release, so the app that starts again on WebGL2 needs its content shader in another language than before."""
        each = GraphicsApi.WEB[0]
        if api not in (None, each):
            self.context.terminal.step(f'Leaving the graphics change check of the web to the runs on "{each}", since it takes that API away')
            return
        site = self.release_site(WebChecks.DATA / "web-context-loss")
        with ServedSite(site) as served:
            for mode, steps in WebChecks.GRAPHICS_CHANGE_STEPS.items():
                browser = WebChecks.GRAPHICS_CHANGE_BROWSERS[mode]
                query = WebChecks.query(each, *([WebChecks.WORKER_HOSTING] if mode == "goneWorker" else []))
                self.context.terminal.step(f"Running the graphics change check of the web in a headless browser that {browser}")
                report = self.drive("context-loss-check.mjs", HeadlessBrowser.software_gpu(), "the graphics change check of the web", served.page(query), mode)
                WebChecks.check_steps(report, steps, f"The page of the graphics change check in a browser that {browser}")
        self.context.terminal.success(
            "The app heard that WebGPU was gone, saved its place, started again on WebGL2 in a new canvas and found its place there, on the page and in the Worker mode, and the splash came back with the reason and its button where the browser gave no graphics API at all."
        )

    def screens(self, api: str | None) -> None:
        site = self.site(WebChecks.DATA / "web-screens")
        with ServedSite(site) as served:
            for mode, steps in WebChecks.SCREENS_STEPS.items():
                browser = WebChecks.SCREENS_BROWSERS[mode]
                self.context.terminal.step(f"Running the screens check of the web in a headless browser that {browser}")
                report = self.drive("screens-check.mjs", (WebChecks.TWO_SCREENS,), "the screens check of the web", served.page(WebChecks.query(api)), mode)
                WebChecks.check_steps(report, steps, f"The page of the screens check in a browser that {browser}")
        self.context.terminal.success(
            'The app saw both screens after a key where the browser granted "window-management", and its request failed with the code "denied" where the browser denied it and with "unsupported" where the browser lacked the Window Management API.'
        )

    def canvas(self, api: str | None) -> None:
        """Opens the page on the API that `api` names, or on the first API that starts, opens it again without an API in a browser that offers no WebGPU adapter, so the page falls back to WebGL2, opens it in the Worker mode, and opens it in a browser that offers no graphics API to the canvas of the app, whose splash must show the failure. Browsers on screens of a density that is no whole number must draw every pixel of windows of several sizes. The browsers draw through SwiftShader, so WebGPU starts on a machine without a GPU for it."""
        site = self.site(WebChecks.DATA / "web-canvas")
        with ServedSite(site) as served:
            for mode, steps in WebChecks.CANVAS_STEPS.items():
                browser = WebChecks.CANVAS_BROWSERS[mode]
                query = WebChecks.query(None) if mode in ("fallback", "noGraphics") else WebChecks.query(api, *([WebChecks.WORKER_HOSTING] if mode == "worker" else []))
                self.context.terminal.step(f"Running the canvas check of the web in a headless browser that {browser}")
                report = self.drive("canvas-check.mjs", HeadlessBrowser.software_gpu(), "the canvas check of the web", served.page(query), mode)
                WebChecks.check_steps(report, steps, f"The page of the canvas check in a browser that {browser}")
            for density in WebChecks.CANVAS_DENSITIES:
                for graphics_api in (api,) if api else ("webGpu", "webGl2"):
                    screen = f'on a screen of density {density} through "{graphics_api}"'
                    self.context.terminal.step(f"Running the canvas check of the web {screen}")
                    flags = (*HeadlessBrowser.software_gpu(), f"--force-device-scale-factor={density}")
                    report = self.drive("canvas-check.mjs", flags, "the canvas check of the web", served.page(WebChecks.query(graphics_api)), "fractional")
                    WebChecks.check_steps(report, WebChecks.CANVAS_WINDOWS, f"The page of the canvas check {screen}")
        self.context.terminal.success(
            "The canvas filled a page of density 2 and followed a resize and a move to a screen of density 1, also after the browser offered no WebGPU adapter and the page fell back to WebGL2, and in the Worker mode, it drew every pixel of the screen at densities that are no whole number, and the splash showed the failure of a browser that offered no graphics API to the canvas of the app."
        )

    def text_input(self, api: str | None) -> None:
        site = self.site(WebChecks.DATA / "web-text-input")
        with ServedSite(site) as served:
            for mode, browser in WebChecks.TEXT_INPUT_BROWSERS.items():
                for hosting in ("page", "worker"):
                    query = WebChecks.query(api, *(["hosting=worker"] if hosting == "worker" else []))
                    place = " in the Worker mode" if hosting == "worker" else ""
                    self.context.terminal.step(f"Running the text input check of the web{place} in a headless browser that {browser}")
                    report = self.drive("text-input-check.mjs", (), "the text input check of the web", served.page(query), mode)
                    WebChecks.check_steps(report, WebChecks.TEXT_INPUT_STEPS[mode], f"The page of the text input check{place} in a browser that {browser}")
        self.context.terminal.success(
            "A field that the app focused on its own gave its text field of the page no focus on a phone, under the turn screen, before a tap or right after a tap on a button, and gave it the focus at once on a desktop, and a tap of a finger and a click of the mouse whose press and release arrived at once started the editing of the field they pressed, also while another field edited through the same text field of the page or another one, and the keys typed right after them reached that field, whose text field of the page held the text and selected it and told the engine of a moved caret before the engine wrote over it, and a text area kept editing and taking the keys after a finger or the wheel scrolled it, on the page and in the Worker mode."
        )

    def gestures(self, api: str | None) -> None:
        """Runs on the first API that starts, or on the one that `api` names, on the page and in the Worker mode, whose worker takes the fingers from its page, in browsers that draw through SwiftShader like the GPU tests of the web."""
        site = self.site(WebChecks.DATA / "web-gestures")
        with ServedSite(site) as served:
            for hosting in ("page", "worker"):
                query = WebChecks.query(api, *([WebChecks.WORKER_HOSTING] if hosting == "worker" else []))
                place = " in the Worker mode" if hosting == "worker" else ""
                self.context.terminal.step(f"Running the gestures check of the web{place} in a headless browser that emulates a tablet with a touch screen")
                report = self.drive("gestures-check.mjs", HeadlessBrowser.software_gpu(), "the gestures check of the web", served.page(query))
                WebChecks.check_steps(report, WebChecks.GESTURES_STEPS, f"The page of the gestures check{place}")
        self.context.terminal.success(
            "The fingers of a touch screen reached the gesture arena: a tap pressed a button, a drag that started on a tile scrolled its shelf and pressed nothing, and the finger of the touch stick stayed with the stick past its circle while a second finger turned the camera of the app, and the browser kept the keys that reload and zoom the page, on the page and in the Worker mode."
        )

    def native_views(self, api: str | None) -> None:
        """Runs on WebGPU, whose views stack with an overlay of their own, and on WebGL2, whose views stack under cutouts of the canvas, or on the API that `api` names, each on the page and in the Worker mode."""
        site = self.site(WebChecks.DATA / "web-native-views")
        with ServedSite(site) as served:
            for each in [api] if api else GraphicsApi.WEB:
                for hosting in ("page", "worker"):
                    query = WebChecks.query(each, *([WebChecks.WORKER_HOSTING] if hosting == "worker" else []))
                    place = " in the Worker mode" if hosting == "worker" else ""
                    self.context.terminal.step(f'Running the native views check of the web on "{each}"{place} in a headless browser')
                    report = self.drive("native-views-check.mjs", HeadlessBrowser.software_gpu(), "the native views check of the web", served.page(query))
                    WebChecks.check_steps(report, WebChecks.NATIVE_VIEWS_STEPS, f'The page of the native views check on "{each}"{place}')
        self.context.terminal.success(
            "The element of a native view lay in the mirror for screen readers in the place of its node and on its node, a click reached the view, the menu over the view took its clicks, Tab and Shift and Tab passed through the controls of the view in the order of the GUI, the view followed its node through a scroll, and the node reported the failure of a view that takes no parameters when they changed, on the page and in the Worker mode."
        )

    def audio_route(self, api: str | None) -> None:
        site = self.site(WebChecks.DATA / "web-audio-route")
        with ServedSite(site) as served:
            for hosting in ("page", "worker"):
                query = WebChecks.query(api, *([WebChecks.WORKER_HOSTING] if hosting == "worker" else []))
                place = " in the Worker mode" if hosting == "worker" else ""
                self.context.terminal.step(f"Running the audio route check of the web{place} in a headless browser")
                report = self.drive("audio-route-check.mjs", (), "the audio route check of the web", served.page(query))
                WebChecks.check_steps(report, WebChecks.AUDIO_ROUTE_STEPS, f"The page of the audio route check{place}")
        self.context.terminal.success(
            "The mix of the app took the layout of the speakers of the page, rounded down to a layout of the mixer, and followed the speakers that the person plugged in, the app heard a route change at every change of the devices and none for the first speakers, the page handed the destination of its context the channels of the output, a frame of 100 milliseconds left a queue of sound that outlasts the next one, and its audio session took the request of the app and told it an interruption, and the app that asked for the sound was refused while a call kept it and got it back otherwise, on the page and in the Worker mode."
        )

    def calendar(self, api: str | None) -> None:
        site = self.site(WebChecks.DATA / "web-calendar")
        with ServedSite(site) as served:
            for mode, browser in WebChecks.CALENDAR_BROWSERS.items():
                self.context.terminal.step(f"Running the calendar check of the web in a headless browser that {browser}")
                report = self.drive("calendar-check.mjs", (), "the calendar check of the web", served.page(WebChecks.query(api)), mode)
                WebChecks.check_steps(report, WebChecks.CALENDAR_STEPS[mode], f"The page of the calendar check in a browser that {browser}")
        self.context.terminal.success(
            "Each language started its weeks on its own day and kept its clock, from the browser where it tells the week of a language and from the data of the CLDR where it does not."
        )

    def clipboard(self, api: str | None) -> None:
        """Opens the page in browsers that start a write of the clipboard only inside the handler of an input of the person, with a finger and with a mouse, on the page and in the Worker mode, whose page writes the clipboard once the worker asks, through the write that the page reserves at each input."""
        site = self.site(WebChecks.DATA / "web-clipboard")
        with ServedSite(site) as served:
            for mode, browser in WebChecks.CLIPBOARD_BROWSERS.items():
                for hosting in ("page", "worker"):
                    query = WebChecks.query(api, *([WebChecks.WORKER_HOSTING] if hosting == "worker" else []))
                    place = " in the Worker mode" if hosting == "worker" else ""
                    self.context.terminal.step(
                        f"Running the clipboard check of the web{place} in a headless browser that {browser} and starts a write of the clipboard only inside the handler of an input of the person"
                    )
                    report = self.drive("clipboard-check.mjs", (), "the clipboard check of the web", served.page(query), mode)
                    WebChecks.check_steps(report, WebChecks.CLIPBOARD_STEPS[mode], f"The page of the clipboard check{place} in a browser that {browser}")
        self.context.terminal.success(
            "A browser that starts a write of the clipboard only inside the handler of an input of the person refused the write that the app asked for on its own and took the one that a tap of a finger and a click of the mouse on a button of the app asked for, and the report of the error screen once the press of its copy button ended, and the app read the files that fell on the canvas, on the page and in the Worker mode."
        )

    def gamepads(self, api: str | None) -> None:
        site = self.site(WebChecks.DATA / "web-gamepads")
        with ServedSite(site) as served:
            for mode, browser in WebChecks.GAMEPADS_MODES.items():
                query = WebChecks.query(api, *([WebChecks.WORKER_HOSTING] if mode == "worker" else []))
                self.context.terminal.step(f"Running the gamepads check of the web in a headless browser that {browser}")
                report = self.drive("gamepads-check.mjs", (), "the gamepads check of the web", served.page(query))
                WebChecks.check_steps(report, WebChecks.GAMEPADS_STEPS, f"The page of the gamepads check in a browser that {browser}")
        self.context.terminal.success(
            "Two gamepads of the Gamepad API took a slot each, the second one kept its slot while the first one was gone, and the first one took its slot again once it connected again, with the runtime on the page and in the Worker mode."
        )

    def match(self, api: str | None) -> None:
        app = WebChecks.DATA / "web-match"
        site = self.site(app)
        player = HostTools.locate(self.context, self.pipeline.registry, WebChecks.HEADLESS_PLAYER)
        with ServedSite(site) as served:
            for link, connecting, hosting, page in WebChecks.MATCHES:
                query = WebChecks.query(api, *([WebChecks.WORKER_HOSTING] if hosting == "worker" else []))
                self.context.terminal.step(f"Running the match check of the web with a page that {page}")
                report = self.drive("match-check.mjs", (), "the match check of the web", served.page(query), str(player), str(app), link, connecting)
                steps = WebChecks.MATCH_STEPS if link == "web-rtc" else WebChecks.MATCH_RETURN_STEPS
                WebChecks.check_steps(report, steps, f"The match with a page that {page}")
        self.context.terminal.success(
            "A page and a native app played one match over WebRTC, whichever side connected, one over WebTransport and one over a WebSocket: each took the ordered messages of the other in order, the messages of the other channels and the largest message, a page that lost its connection over WebTransport or a WebSocket came back as the same player, and the native app heard the page leave, with the runtime on the page and in the Worker mode."
        )

    def xr(self, api: str | None) -> None:
        """Opens the page with a headset on WebGL2, on the page and in the Worker mode, and on WebGPU, whose sessions need a binding that the browser lacks, or on the API that `api` names alone."""
        site = self.site(WebChecks.DATA / "web-xr")
        web_gpu, web_gl = GraphicsApi.WEB
        purpose = "the XR check of the web"
        with ServedSite(site) as served:
            if api in (None, web_gl):
                self.context.terminal.step("Running the XR check of the web in a headless browser with a headset")
                report = self.drive("xr-check.mjs", (), purpose, served.page(WebChecks.query(web_gl)), "headset")
                WebChecks.check_steps(report, WebChecks.XR_STEPS, "The page of the XR check with a headset")
                self.context.terminal.step("Running the XR check of the web in the Worker mode in a headless browser with a headset")
                report = self.drive("xr-check.mjs", (), purpose, served.page(WebChecks.query(web_gl, WebChecks.WORKER_HOSTING)), "unsupported", "runs in a worker of the page")
                WebChecks.check_steps(report, WebChecks.XR_REFUSED_STEPS, "The page of the XR check in the Worker mode")
            if api in (None, web_gpu):
                self.context.terminal.step("Running the XR check of the web on WebGPU in a headless browser without the binding of WebXR and WebGPU")
                report = self.drive("xr-check.mjs", HeadlessBrowser.software_gpu(), purpose, served.page(WebChecks.query(web_gpu)), "unsupported", '"XRGPUBinding"')
                WebChecks.check_steps(report, WebChecks.XR_REFUSED_STEPS, "The page of the XR check on WebGPU")
        self.context.terminal.success(
            "Every page told the app which immersive sessions it runs and why it runs none, and on WebGL2 a session that a key asked for drew both eyes, followed the head and the controller, ran its motor, ran on while the headset hid it and ended with the headset."
            if api != web_gpu
            else "The page told the app why it runs no immersive session."
        )

    def side_module(self, api: str | None) -> None:
        """Loads a side module into a main module, which no page and no graphics API takes part in."""
        SideModuleCheck(self.context).run()

    def fullscreen(self, api: str | None) -> None:
        site = self.site(WebChecks.DATA / "web-fullscreen")
        with ServedSite(site) as served:
            self.context.terminal.step("Running the fullscreen check of the web in a headless browser")
            report = self.drive("fullscreen-check.mjs", (), "the fullscreen check of the web", served.page(WebChecks.query(api)))
            WebChecks.check_steps(report, WebChecks.FULLSCREEN_STEPS, "The page of the fullscreen check")
        self.context.terminal.success(
            'Each change of fullscreen settled once the window reported its mode, and a change that a newer one replaced failed with the code "denied" while the page ended in the mode of the newer one.'
        )

    def orientation(self, api: str | None) -> None:
        site = self.site(WebChecks.DATA / "web-orientation")
        with ServedSite(site) as served:
            self.context.terminal.step("Running the orientation check of the web in a headless browser that emulates a phone")
            report = self.drive("orientation-check.mjs", (), "the orientation check of the web", served.page(WebChecks.query(api)))
            WebChecks.check_steps(report, WebChecks.ORIENTATION_STEPS, "The page of the orientation check")
        self.context.terminal.success(
            "A phone held in portrait showed the turn screen of the page over an app that takes landscape while the app ran on under it, the screen went away once the phone turned, the lock of the app asked for portrait until the app let the screen turn, and the button of the screen let the person play without turning until the app asked for an orientation again."
        )

    def plugins(self, api: str | None) -> None:
        site = self.site(WebChecks.DATA / "web-plugins")
        with ServedSite(site) as served:
            for hosting in ("page", "worker"):
                query = WebChecks.query(api, *([WebChecks.WORKER_HOSTING] if hosting == "worker" else []))
                place = " in the Worker mode" if hosting == "worker" else ""
                self.context.terminal.step(f"Running the plugin check of the web{place} in a headless browser whose permissions policy governs one feature")
                report = self.drive("plugin-check.mjs", (), "the plugin check of the web", served.page(query), "plugins")
                WebChecks.check_steps(report, WebChecks.PLUGIN_STEPS, f"The page of the plugin check{place}")
            self.context.terminal.step("Running the plugin check of the web in a headless browser that gets other content than the hash of a script")
            report = self.drive("plugin-check.mjs", (), "the plugin check of the web", served.page(WebChecks.query(api)), "changedScript")
            WebChecks.check_steps(report, WebChecks.CHANGED_SCRIPT_STEPS, "The page of the plugin check whose script does not match its hash")
        self.context.terminal.success(
            'The page lacked the feature that its permissions policy refused, left the feature that the policy does not govern to the error of its API, failed the error of the page and a result that JSON cannot carry with the code "exception", answered a call through the web module of the plugin that its plugin depends on, ran the script of the SDK of its plugin once and only with the content of its hash, answered a method that needs an input of the person only after a key, handed the app a push message of the service worker of the site, and stopped the plugin before its dependency when the runtime ended, on the page and in the Worker mode.'
        )

    def editor(self, api: str | None) -> None:
        """Serves the page of the editor check as the page of a site next to the web player of the web SDK, and opens it on its own and in the Worker mode in browsers that draw through SwiftShader like the GPU tests of the web."""
        purpose = "the editor check of the web"
        with tempfile.TemporaryDirectory() as folder:
            site = Path(folder)
            shutil.copytree(self.web_player(), site, dirs_exist_ok=True)
            shutil.copyfile(WebChecks.DRIVERS / WebChecks.EDITOR_PAGE, site / "index.html")
            shutil.copytree(WebChecks.DATA / "web-shaders", site / "shaders")
            PackageLayout.of(WebChecks.DATA / "web-shaders", {}, True).zip(site / "shaders.zip")
            with ServedSite(site) as served:
                self.context.terminal.step("Running the editor check of the web in a headless browser")
                report = self.drive("editor-check.mjs", HeadlessBrowser.software_gpu(), purpose, served.page(WebChecks.query(api)))
                WebChecks.check_steps(report, WebChecks.EDITOR_STEPS, "The page of the editor check")

                self.context.terminal.step("Running the editor check of the web in the Worker mode in a headless browser")
                report = self.drive("editor-check.mjs", HeadlessBrowser.software_gpu(), purpose, served.page(WebChecks.query(api, WebChecks.WORKER_HOSTING)), "worker")
                WebChecks.check_steps(report, WebChecks.WORKER_STEPS, "The page of the editor check in the Worker mode")
        self.context.terminal.success(
            "The editor of the page built, ran, read the counters of the rendering of the statistics, reloaded, rejected, restored, stopped and disposed of a project through the editor contract of the web player, and the execution budget stopped code that never ends while the page answered, both with the runtime on the page and in the Worker mode, where the app also played without a refused audio output, hid a gamepad button held at its start, mirrored its interface, answered through a plugin and played a video, and the editor terminated a worker that stopped answering."
        )

    def memory(self, api: str | None) -> dict:
        """Builds the release site of a copy of the memory check app with a medium and a large file in its content, and opens it with the files of the browser and without them."""
        folder = Repository.BUILD / "tests" / "web-memory"
        Folders.remove(folder)
        shutil.copytree(WebChecks.DATA / "web-memory", folder)
        large = folder / "content" / "large"
        large.mkdir(parents=True)
        for name, size in (("medium.bin", WebChecks.MEMORY_MEDIUM_SIZE), ("blob.bin", WebChecks.MEMORY_FILE_SIZE)):
            with (large / name).open("wb") as file:
                for _ in range(size // 1024**2):
                    file.write(os.urandom(1024**2))
        site = self.release_site(folder)

        reports = {}
        with ServedSite(site) as served:
            for store, browser in (("files", ""), ("memory", " that keeps no files for the page"), ("missing", " whose worker of the content store does not load")):
                self.context.terminal.step(f"Running the memory check of the web in a headless browser{browser}")
                reports[store] = self.drive(
                    "memory-check.mjs", (), "the memory check of the web", served.page(WebChecks.query(api)), str(WebChecks.MEMORY_SECONDS), store, seconds=WebChecks.MEMORY_SECONDS
                )
        WebChecks.check_memory(reports["files"])
        WebChecks.check_memory_without_files(reports["memory"], "A page whose browser keeps no files")
        WebChecks.check_memory_without_files(reports["missing"], "A page whose worker of the content store does not load")
        report = reports["files"]
        self.context.terminal.success(
            f"The page downloaded {report['receivedBytes']} bytes with a peak of {report['peakWasmBytes']} bytes of WebAssembly memory and kept {report['buffersAfterCollection']} bytes of array buffers, and a page without files or without the worker of its content store kept the medium file in memory and refused the large one for want of room."
        )
        return report

    @staticmethod
    def check_memory(report: dict) -> None:
        """Fails on a memory check whose browser stopped answering, whose page failed, never finished, missed the download or held memory that grows with the file."""
        if report["stalled"]:
            raise BuildError(
                f"The page of the memory check of the web stopped answering: {report['stalled']} The last lines of its log and of the output of the browser follow.",
                details=WebChecks.failure_details(report),
            )
        if report["failure"] or not report["finished"]:
            ended = f"failed: {report['failure']}" if report["failure"] else "did not finish"
            raise BuildError(f"The page of the memory check of the web {ended}. Its last log lines follow.", details="\n".join(report["log"]))
        problems = []
        if report["receivedBytes"] < WebChecks.MEMORY_FILE_SIZE:
            problems.append(f"The page received {report['receivedBytes']} bytes, fewer than the {WebChecks.MEMORY_FILE_SIZE} bytes of the large file.")
        if report["peakWasmBytes"] > WebChecks.MEMORY_WASM_LIMIT:
            problems.append(
                f"The memory of WebAssembly grew to {report['peakWasmBytes']} bytes, more than {WebChecks.MEMORY_WASM_LIMIT} bytes, so the page holds memory that grows with what it downloads."
            )
        if report["buffersAfterCollection"] > WebChecks.MEMORY_BUFFER_LIMIT:
            problems.append(f"The page and its workers keep {report['buffersAfterCollection']} bytes of array buffers after a collection, more than {WebChecks.MEMORY_BUFFER_LIMIT} bytes.")
        if problems:
            raise BuildError(" ".join(problems))

    @staticmethod
    def check_memory_without_files(report: dict, page: str) -> None:
        """Fails on a page without the files of the browser, which `page` describes, whose browser stopped answering, that did not keep the medium file in memory, or that took the large one past its room instead of refusing it."""
        if report["stalled"]:
            raise BuildError(f"{page} stopped answering: {report['stalled']} The last lines of its log and of the output of the browser follow.", details=WebChecks.failure_details(report))
        if not report["downloadedMedium"]:
            reason = f": {report['failure']}" if report["failure"] else ""
            raise BuildError(f"{page} did not download the medium file{reason}.")
        if report["finished"] or not report["failure"] or "of room" not in report["failure"]:
            outcome = "downloaded it" if report["finished"] else f"reported: {report['failure']}"
            raise BuildError(f"{page} should refuse the large file for want of room, and it {outcome}.")
