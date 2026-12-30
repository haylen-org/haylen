import os
import shutil
import signal
import subprocess
import tempfile
import time
from collections.abc import Callable, Iterator
from contextlib import contextmanager
from pathlib import Path

from x_display import XDisplay


class InputMethod:
    """An input method of IBus that the UI tests of Linux type through, such as the Japanese one of Mozc. Its daemon takes the keys of the apps of the X11 display over D-Bus, and through XIM for the apps that know no other way, as it does on the desktop of a person, and keeps its settings and what it learns in a folder of its own, so nothing of it reaches those of the person."""

    DAEMON = "ibus-daemon"
    # The program that shows the composition and its candidates in a window of its own, by the name that it has on the accessibility bus.
    PANEL = "ibus-ui-gtk3"
    # The name of IBus among the input methods of X11 and the value of the variable `XMODIFIERS` of an app that types through it.
    SERVER = "ibus"
    MODIFIERS = f"@im={SERVER}"
    TIMEOUT_SECONDS = 30
    POLL_SECONDS = 0.25

    def __init__(self, engine: str, display: XDisplay) -> None:
        assert shutil.which(InputMethod.DAEMON), 'The test types through an input method of IBus. Install IBus with it, such as with "sudo apt install ibus-mozc".'
        self.engine = engine
        self.display = display
        self.folder = tempfile.TemporaryDirectory(prefix="haylen-input-method-")
        home = self.folder.name
        self.environment = {**os.environ, "HOME": home, "XDG_CONFIG_HOME": f"{home}/config", "XDG_CACHE_HOME": f"{home}/cache", "GSETTINGS_BACKEND": "keyfile"}
        self.write_settings(Path(home) / "config" / "glib-2.0" / "settings" / "keyfile")
        self.start()
        try:
            self.wait_for_keys()
        except BaseException:
            self.close()
            raise

    def app_environment(self) -> dict[str, str]:
        """What the environment of an app names for it to type through the input method, as a desktop does for every app: IBus among the input methods of X11, and the folder of the settings, where IBus tells the apps the address of its bus."""
        return {"XMODIFIERS": InputMethod.MODIFIERS, "XDG_CONFIG_HOME": self.environment["XDG_CONFIG_HOME"]}

    def write_settings(self, file: Path) -> None:
        """Names the engine as the one input method of the settings of IBus, as a person does on a desktop. The panel then picks it as it starts and knows its language, without which it ends at the first text that an engine composes."""
        file.parent.mkdir(parents=True)
        file.write_text(f"[desktop/ibus/general]\npreload-engines=['{self.engine}']\n", encoding="utf-8")

    def start(self) -> None:
        self.daemon = subprocess.Popen([InputMethod.DAEMON, "--xim"], env=self.environment, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)

    def stop(self, end: signal.Signals = signal.SIGTERM) -> None:
        """Ends the daemon with the programs that it started, such as the server of Mozc, which outlives it otherwise."""
        os.killpg(self.daemon.pid, end)
        self.daemon.wait(InputMethod.TIMEOUT_SECONDS)

    def wait_for_keys(self) -> None:
        """Waits until IBus is ready for the keys of an app. The daemon starts its panel, which picks the engine, and its server of XIM side by side, and a key that comes before the server reaches the app as a plain letter."""
        self.wait_until(f'IBus does not take the engine "{self.engine}". Its command "ibus list-engine" lists the ones of the machine.', self.uses_engine)
        self.wait_until("IBus takes no keys of the apps of the display.", self.takes_keys)

    @contextmanager
    def halted(self) -> Iterator[None]:
        """Keeps IBus and its programs from running meanwhile, as a busy machine does, so its answers come late."""
        os.killpg(self.daemon.pid, signal.SIGSTOP)
        try:
            yield
        finally:
            os.killpg(self.daemon.pid, signal.SIGCONT)

    def restart(self, end: signal.Signals = signal.SIGTERM) -> None:
        """Ends IBus and starts it again once its old server of XIM left the display, so the wait for the keys never takes the old one for the new one."""
        self.stop(end)
        self.wait_until("The input method does not end.", lambda: not self.takes_keys())
        self.start()
        self.wait_for_keys()

    def uses_engine(self) -> bool:
        assert self.daemon.poll() is None, f"The daemon of IBus ended with the status {self.daemon.returncode}."
        return self.ask("engine") == self.engine

    def takes_keys(self) -> bool:
        return self.display.has_input_method(InputMethod.SERVER)

    def wait_until(self, message: str, condition: Callable[[], bool]) -> None:
        deadline = time.monotonic() + InputMethod.TIMEOUT_SECONDS
        while not condition():
            assert time.monotonic() < deadline, message
            time.sleep(InputMethod.POLL_SECONDS)

    def ask(self, *arguments: str) -> str:
        """What the command of IBus prints."""
        return subprocess.run(["ibus", *arguments], env=self.environment, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=InputMethod.TIMEOUT_SECONDS).stdout.strip()

    def close(self) -> None:
        self.stop()
        self.folder.cleanup()
