import re
import tempfile
from collections.abc import Sequence
from pathlib import Path

from haylen.core.child import Child
from haylen.core.tooling_context import ToolingContext
from haylen.engine.headless_browser import HeadlessBrowser
from haylen.toolchains.firefox import Firefox


class HeadlessFirefox:
    """A headless Firefox of its own with a profile that goes away with it, whose WebDriver BiDi server the drivers of the checks of the web in Firefox talk to. Firefox picks the port of the server itself and prints its address once it listens, so no other program takes the port between its choice and the start. The browser of `HeadlessBrowser` that it holds keeps its process, profile and output, and ends them as it ends the headless Chrome of the tooling, in a process group of its own. The remote agent of Firefox sets the preferences that automation recommends, and the profile adds one: Firefox keeps WebGL off on a renderer that it does not trust, such as the software renderer of a machine without a GPU, and the pages of the checks need WebGL2 there."""

    LISTENING = re.compile(r"WebDriver BiDi listening on (?P<address>ws://\S+)")
    PREFERENCES = 'user_pref("webgl.force-enabled", true);\n'

    def __init__(self, context: ToolingContext, arguments: Sequence[str], purpose: str) -> None:
        self.context = context
        self.browser = HeadlessBrowser(context, arguments, purpose)

    @property
    def last_lines(self) -> str:
        return self.browser.last_lines

    def __enter__(self) -> str:
        """Starts the browser and returns the address of its WebDriver BiDi server once it listens on it."""
        firefox = Firefox.require(self.context.environment)
        browser = self.browser
        browser.profile = Path(tempfile.mkdtemp())
        (browser.profile / "user.js").write_text(HeadlessFirefox.PREFERENCES, encoding="utf-8")
        browser.output = tempfile.TemporaryFile()
        command = [firefox, "--headless", "--no-remote", "--profile", browser.profile, "--remote-debugging-port=0", *browser.arguments, "about:blank"]
        browser.process = self.context.process.spawn(command, env=dict(self.context.environment), output=browser.output, session=True)
        try:
            return self.wait_until_it_listens(browser.process)
        except BaseException:
            browser.__exit__()
            raise

    def __exit__(self, *_: object) -> None:
        self.browser.__exit__()

    def wait_until_it_listens(self, process: Child) -> str:
        """Returns the address that the browser printed once its server listens, and fails at once when the browser ends before it listens."""
        browser = self.browser
        deadline = self.context.clock.monotonic() + HeadlessBrowser.START_SECONDS
        while True:
            browser.output.seek(0)
            found = HeadlessFirefox.LISTENING.search(browser.output.read().decode("utf-8", errors="replace"))
            if found is not None:
                return found["address"]

            code = process.poll()
            if code is not None:
                raise browser.failure(f"The headless Firefox of {browser.purpose} ended with the code {code} before it listened for its driver.")
            if self.context.clock.monotonic() > deadline:
                raise browser.failure(f"The headless Firefox of {browser.purpose} did not start within {HeadlessBrowser.START_SECONDS} seconds.")
            self.context.clock.sleep(0.05)
