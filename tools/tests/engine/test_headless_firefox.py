import os
import sys
import tempfile
import textwrap

import pytest

from haylen.core.errors.build_error import BuildError
from haylen.engine.headless_firefox import HeadlessFirefox
from tests.support.recorded_commands import RecordedCommands


class HeadlessFirefoxTest:
    @staticmethod
    def firefox(tmp_path, script: str) -> RecordedCommands:
        """The context of a run whose Firefox is the shell script."""
        firefox = tmp_path / "firefox"
        firefox.write_text(textwrap.dedent(script), encoding="utf-8")
        firefox.chmod(0o755)
        return RecordedCommands(tmp_path, {**os.environ, "HAYLEN_FIREFOX": str(firefox)}).context

    @pytest.mark.skipif(sys.platform == "win32", reason="The Firefox of the test is a shell script.")
    def test_answers_the_address_that_firefox_prints_and_turns_on_webgl_on_a_software_renderer(self, tmp_path, monkeypatch):
        # Firefox keeps WebGL off on a renderer that it does not trust, such as the software renderer of a runner without a GPU, so the profile forces it on, and the script prints the preference it found where Firefox prints its address.
        script = """\
            #!/bin/sh
            while [ "$1" != "--profile" ]; do shift; done
            cat "$2/user.js"
            echo 'WebDriver BiDi listening on ws://127.0.0.1:41234'
            exec sleep 60
            """
        profile = tmp_path / "profile"
        profile.mkdir()
        monkeypatch.setattr(tempfile, "mkdtemp", lambda: str(profile))
        firefox = HeadlessFirefox(HeadlessFirefoxTest.firefox(tmp_path, script), [], "the test")
        with firefox as address:
            assert address == "ws://127.0.0.1:41234"
        assert not profile.exists()
        assert 'user_pref("webgl.force-enabled", true);' in firefox.last_lines

    @pytest.mark.skipif(sys.platform == "win32", reason="The Firefox of the test is a shell script.")
    def test_fails_at_once_with_the_output_of_a_firefox_that_ends_before_it_listens(self, tmp_path):
        script = """\
            #!/bin/sh
            echo 'The profile is locked.'
            exit 3
            """
        with pytest.raises(BuildError) as raised, HeadlessFirefox(HeadlessFirefoxTest.firefox(tmp_path, script), [], "the test"):
            pytest.fail("Firefox listened.")
        assert raised.value.message == "The headless Firefox of the test ended with the code 3 before it listened for its driver. The last lines of its output follow."
        assert raised.value.details == "The profile is locked."
