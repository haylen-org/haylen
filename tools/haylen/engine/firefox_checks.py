from typing import ClassVar

from haylen.core.tooling_context import ToolingContext
from haylen.engine.headless_firefox import HeadlessFirefox
from haylen.engine.served_site import ServedSite
from haylen.engine.web_checks import WebChecks
from haylen.pipeline.app_pipeline import AppPipeline


class FirefoxChecks:
    """The checks of the web in a headless Firefox, whose own rules decide what a page may do, such as when it writes the clipboard: the clipboard check of `engine/tests/data/web-clipboard`, whose driver `engine/tests/web/firefox-clipboard-check.mjs` talks to Firefox through WebDriver BiDi, with a finger and with the mouse, on the page and in the Worker mode. Firefox offers WebGPU on few systems, so the pages draw through the first graphics API that starts, or through the one that `api` names."""

    # The clipboard check: the write that the app asks for on its own fails, and the writes that a tap or a click on the copy button of the app and on the copy button of its error screen ask for reach the clipboard.
    CLIPBOARD_STEPS: ClassVar[dict[str, list[str]]] = {
        "touch": ["ready", "refused without an input of the person", "copied by a tap", "stopped", "copied the report by a tap"],
        "mouse": ["ready", "refused without an input of the person", "copied by a click", "stopped", "copied the report by a click"],
    }
    POINTERS: ClassVar[dict[str, str]] = {"touch": "a finger", "mouse": "the mouse"}

    def __init__(self, context: ToolingContext, pipeline: AppPipeline) -> None:
        self.context = context
        self.checks = WebChecks(context, pipeline)

    def run(self, api: str | None) -> dict[str, object]:
        WebChecks.require_api(api)
        site = self.checks.site(WebChecks.DATA / "web-clipboard")
        with ServedSite(site) as served:
            for mode, pointer in FirefoxChecks.POINTERS.items():
                for hosting in ("page", "worker"):
                    query = WebChecks.query(api, *([WebChecks.WORKER_HOSTING] if hosting == "worker" else []))
                    place = " in the Worker mode" if hosting == "worker" else ""
                    self.context.terminal.step(f"Running the clipboard check of the web{place} in a headless Firefox with {pointer}")
                    report = self.checks.drive_in(HeadlessFirefox(self.context, (), "the clipboard check of the web in Firefox"), "firefox-clipboard-check.mjs", served.page(query), mode)
                    WebChecks.check_steps(report, FirefoxChecks.CLIPBOARD_STEPS[mode], f"The page of the clipboard check{place} in Firefox with {pointer}")
        self.context.terminal.success(
            "Firefox refused the write of the clipboard that the app asked for on its own and took the ones that a tap and a click on the copy button of the app and of its error screen asked for, on the page and in the Worker mode."
        )
        return {"browser": "firefox", "graphicsApi": api}
