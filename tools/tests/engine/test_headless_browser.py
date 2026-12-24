import os
import sys
import tempfile
import textwrap
import time
from unittest import mock

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.core.errors.missing_toolchain_error import MissingToolchainError
from haylen.core.host import Host
from haylen.engine.headless_browser import HeadlessBrowser
from tests.support.recorded_commands import RecordedCommands


class HeadlessBrowserTest:
    @pytest.mark.skipif(sys.platform == "win32", reason="The browser of the test is a shell script.")
    def test_asks_the_browser_alone_to_end_and_removes_the_profile_once_its_helpers_ended(self, tmp_path, monkeypatch):
        # Chrome ends its helpers itself, and a request to end that reaches every helper makes it take seconds to end and dump itself, which can leave it stopped for good.
        # The helper writes the profile as it ends, as the helpers of Chrome do, and then records the request that reached it, so the record tells that it came to its end before the profile went away.
        # Both block their requests to end before the browser names its port and take them with a wait, so no request arrives before the process listens for it.
        chrome = tmp_path / "chrome"
        browser = tmp_path / "browser.py"
        helper = tmp_path / "helper.py"
        request = tmp_path / "request"
        chrome.write_text(f'#!/bin/sh\nexec "{sys.executable}" "{browser}" "$@"\n', encoding="utf-8")
        chrome.chmod(0o755)
        script = f"""\
            import signal
            import subprocess
            import sys
            from pathlib import Path

            signal.pthread_sigmask(signal.SIG_BLOCK, {{signal.SIGTERM, signal.SIGUSR1}})
            profile = next(argument.partition("=")[2] for argument in sys.argv if argument.startswith("--user-data-dir="))
            helper = subprocess.Popen([sys.executable, {str(helper)!r}, profile])
            Path(profile, "DevToolsActivePort").write_text("9222\\n/devtools/browser/test")
            signal.sigwait({{signal.SIGTERM}})
            helper.send_signal(signal.SIGUSR1)
            """
        browser.write_text(textwrap.dedent(script), encoding="utf-8")
        script = f"""\
            import signal
            import sys
            import time
            from pathlib import Path

            signal.alarm(60)
            request = signal.sigwait({{signal.SIGTERM, signal.SIGUSR1}})
            time.sleep(0.3)
            Path(sys.argv[1], "late").touch()
            Path({str(request)!r}).write_text(request.name)
            """
        helper.write_text(textwrap.dedent(script), encoding="utf-8")
        profile = tmp_path / "profile"
        profile.mkdir()
        monkeypatch.setattr(tempfile, "mkdtemp", lambda: str(profile))

        context = RecordedCommands(tmp_path, {**os.environ, "HAYLEN_CHROME": str(chrome)}).context
        with HeadlessBrowser(context, [], "the test") as port:
            assert port == 9222
        assert request.read_text(encoding="utf-8") == "SIGUSR1"
        assert not profile.exists()

    @pytest.mark.skipif(sys.platform == "win32", reason="The browser of the test is a shell script.")
    def test_kills_a_browser_that_does_not_end_and_fails_with_its_output(self, tmp_path, monkeypatch):
        # A browser that hangs would keep a job of continuous integration waiting until the job runs out of time, so a browser that does not end is killed and the check fails.
        chrome = tmp_path / "chrome"
        script = """\
            #!/bin/sh
            for argument in "$@"; do
                case "$argument" in --user-data-dir=*) profile="${argument#--user-data-dir=}" ;; esac
            done
            trap '' TERM
            echo 'The GPU process stopped answering.'
            printf '9222\\n/devtools/browser/test' > "$profile/DevToolsActivePort"
            exec sleep 60
            """
        chrome.write_text(textwrap.dedent(script), encoding="utf-8")
        chrome.chmod(0o755)
        monkeypatch.setattr(HeadlessBrowser, "EXIT_SECONDS", 2)
        context = RecordedCommands(tmp_path, {**os.environ, "HAYLEN_CHROME": str(chrome)}).context

        browser = HeadlessBrowser(context, [], "the test")
        started = time.monotonic()
        with pytest.raises(BuildError) as failure, browser:
            pass
        assert time.monotonic() - started < 10
        assert (
            failure.value.message
            == "The processes of the headless browser of the test were still running 2 seconds after the request to end, so they were killed. The last lines of its output follow."
        )
        assert failure.value.details == "The GPU process stopped answering."
        assert browser.profile is None

    @staticmethod
    def killpg(_: int, number: int) -> None:
        """Answers like the kernel of macOS, which refuses a group that holds only processes that ended and wait for their parent with EPERM."""
        if number == 0:
            raise PermissionError(1, "Operation not permitted")

    @pytest.mark.skipif(sys.platform == "win32", reason="Windows ends the tree of the browser with taskkill.")
    def test_takes_a_group_of_processes_that_wait_for_their_parent_as_ended_on_macos(self, tmp_path, monkeypatch):
        # The refusal of macOS means the group ended, while a refusal on other systems stays an error.
        monkeypatch.setattr(os, "killpg", HeadlessBrowserTest.killpg)
        browser = HeadlessBrowser(RecordedCommands(tmp_path, {}).context, [], "the test")
        process = mock.Mock(pid=4242)
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "macos"))
        browser.end_process_tree(process)

        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        with pytest.raises(PermissionError):
            browser.end_process_tree(process)

    @pytest.mark.skipif(sys.platform == "win32", reason="The browser of the test is a shell script.")
    def test_fails_at_once_with_the_output_of_a_browser_that_ends_before_it_listens(self, tmp_path):
        chrome = tmp_path / "chrome"
        chrome.write_text("#!/bin/sh\necho 'Missing X server or $DISPLAY' >&2\nexit 1\n", encoding="utf-8")
        chrome.chmod(0o755)
        context = RecordedCommands(tmp_path, {**os.environ, "HAYLEN_CHROME": str(chrome)}).context

        started = time.monotonic()
        with pytest.raises(BuildError) as failure, HeadlessBrowser(context, [], "the test"):
            pass
        assert time.monotonic() - started < HeadlessBrowser.START_SECONDS / 2
        assert failure.value.message == "The headless browser of the test ended with the code 1 before it listened for its driver. The last lines of its output follow."
        assert failure.value.details == "Missing X server or $DISPLAY"

    @pytest.mark.skipif(sys.platform == "win32", reason="The browser of the test is a shell script.")
    def test_starts_chrome_without_background_downloads_and_with_the_webgl_of_swiftshader(self, tmp_path):
        # A fresh profile downloads the models of the optimization guide within minutes and runs them on the processor, which slowed the GPU tests of the web on SwiftShader. Chrome draws WebGL2 through SwiftShader only with a flag, so a page of a check whose browser takes no flags of its own finds no graphics API on a runner of continuous integration without it.
        chrome = tmp_path / "chrome"
        seen = tmp_path / "arguments"
        chrome.write_text(f'#!/bin/sh\nprintf \'%s\\n\' "$@" > "{seen}"\nexit 1\n', encoding="utf-8")
        chrome.chmod(0o755)
        context = RecordedCommands(tmp_path, {**os.environ, "HAYLEN_CHROME": str(chrome)}).context

        with pytest.raises(BuildError), HeadlessBrowser(context, [], "the test"):
            pass
        arguments = seen.read_text(encoding="utf-8").splitlines()
        flags = {"--disable-background-networking", "--disable-component-update", "--disable-features=OptimizationHints,OptimizationGuideModelDownloading", "--enable-unsafe-swiftshader"}
        assert flags <= set(arguments)

    def test_composites_through_the_vulkan_of_swiftshader_only_on_linux(self, monkeypatch):
        # Chrome on Linux has no shared image for the swapchain of a WebGPU canvas while ANGLE runs on SwiftShader, so it takes the device of a page that presents WebGPU away.
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))
        linux = HeadlessBrowser.software_gpu()
        assert {"--use-angle=vulkan", "--use-vulkan=swiftshader", "--enable-features=Vulkan"} <= set(linux)
        # Without a Vulkan surface, headless Chrome shows a WebGPU canvas only in the first frame of the page.
        assert "--use-angle=swiftshader" not in linux
        assert "--disable-vulkan-surface" not in linux

        for system in ("macos", "windows"):
            monkeypatch.setattr(Host, "system", staticmethod(lambda system=system: system))
            assert HeadlessBrowser.software_gpu() == ("--enable-unsafe-webgpu", "--use-angle=swiftshader")

    @pytest.mark.skipif(sys.platform == "win32", reason="The browser of the test is a shell script.")
    def test_points_the_vulkan_loader_only_at_the_swiftshader_of_chrome_on_linux(self, tmp_path, monkeypatch):
        # The Vulkan of ANGLE loads the drivers of the system, and a machine without one, such as a runner of continuous integration, then starts no GPU process that presents a WebGPU canvas.
        folder = tmp_path / "chrome-linux64"
        folder.mkdir()
        chrome = folder / "chrome"
        seen = tmp_path / "drivers"
        chrome.write_text(f'#!/bin/sh\nprintf \'%s\' "$VK_DRIVER_FILES" > "{seen}"\nexit 1\n', encoding="utf-8")
        chrome.chmod(0o755)
        driver = folder / HeadlessBrowser.SWIFTSHADER_DRIVER
        driver.write_text("{}", encoding="utf-8")
        linked = tmp_path / "google-chrome"
        linked.symlink_to(chrome)
        context = RecordedCommands(tmp_path, {**os.environ, "HAYLEN_CHROME": str(linked)}).context
        monkeypatch.setattr(Host, "system", staticmethod(lambda: "linux"))

        with pytest.raises(BuildError), HeadlessBrowser(context, HeadlessBrowser.software_gpu(), "the test"):
            pass
        assert seen.read_text(encoding="utf-8") == str(driver.resolve())

        seen.unlink()
        with pytest.raises(BuildError), HeadlessBrowser(context, [], "the test"):
            pass
        assert seen.read_text(encoding="utf-8") == ""

        driver.unlink()
        with pytest.raises(MissingToolchainError) as failure, HeadlessBrowser(context, HeadlessBrowser.software_gpu(), "the test"):
            pass
        assert "vk_swiftshader_icd.json" in failure.value.message
