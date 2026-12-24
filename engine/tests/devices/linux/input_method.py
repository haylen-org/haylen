import os
import shutil
import signal
import subprocess
import tempfile
import time


class InputMethod:
    """An input method of IBus that the UI tests of Linux type through, such as the Japanese one of Mozc. Its daemon takes the keys of the apps of the X11 display through XIM, as it does on the desktop of a person, and keeps its settings and what it learns in a folder of its own, so nothing of it reaches those of the person."""

    DAEMON = "ibus-daemon"
    # The program that shows the composition and its candidates in a window of its own, by the name that it has on the accessibility bus.
    PANEL = "ibus-ui-gtk3"
    # The value of the variable `XMODIFIERS` of an app of X11 that types through IBus.
    MODIFIERS = "@im=ibus"
    TIMEOUT_SECONDS = 30
    POLL_SECONDS = 0.25

    def __init__(self, engine: str) -> None:
        assert shutil.which(InputMethod.DAEMON), 'The test types through an input method of IBus. Install IBus with it, such as with "sudo apt install ibus-mozc".'
        self.folder = tempfile.TemporaryDirectory(prefix="haylen-input-method-")
        home = self.folder.name
        self.environment = {**os.environ, "HOME": home, "XDG_CONFIG_HOME": f"{home}/config", "XDG_CACHE_HOME": f"{home}/cache", "GSETTINGS_BACKEND": "memory"}
        self.daemon = subprocess.Popen([InputMethod.DAEMON, "--xim"], env=self.environment, stdin=subprocess.DEVNULL, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL, start_new_session=True)
        try:
            self.use(engine)
        except BaseException:
            self.close()
            raise

    def use(self, engine: str) -> None:
        """Picks the engine by its name. IBus refuses it while the daemon starts and tells no failure that its command reports otherwise, so the name of the engine in use answers."""
        deadline = time.monotonic() + InputMethod.TIMEOUT_SECONDS
        while self.ask("engine") != engine:
            assert self.daemon.poll() is None, f"The daemon of IBus ended with the status {self.daemon.returncode}."
            assert time.monotonic() < deadline, f'IBus does not take the engine "{engine}". Its command "ibus list-engine" lists the ones of the machine.'
            self.ask("engine", engine)
            time.sleep(InputMethod.POLL_SECONDS)

    def ask(self, *arguments: str) -> str:
        """What the command of IBus prints."""
        return subprocess.run(["ibus", *arguments], env=self.environment, stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=InputMethod.TIMEOUT_SECONDS).stdout.strip()

    def close(self) -> None:
        """Ends the daemon with the programs that it started, such as the server of Mozc, which outlives it otherwise."""
        os.killpg(self.daemon.pid, signal.SIGTERM)
        self.daemon.wait(InputMethod.TIMEOUT_SECONDS)
        self.folder.cleanup()
