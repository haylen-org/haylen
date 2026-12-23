import os
import subprocess
from pathlib import Path

from haylen_ui_test_case import HaylenUiTestCase


class OpenedFileTests(HaylenUiTestCase):
    """A note of the type that the plugin "native-demo" declares starts a second process of the app, as the desktop entry of the app does for every file of the type, which hands the file to the app that runs through the session bus and ends, and the app that runs hears it as "fileOpened" in the test PLG-036 and reads its text. The space in the name of the note reaches the app as it is."""

    launch_arguments = ("--test", "PLG-036")

    def test_a_file_reaches_the_app_that_runs(self, tmp_path: Path) -> None:
        self.wait_for("Waiting: A file opens the app. No file has opened the app yet.")
        note = tmp_path / "island note.demonote"
        note.write_text("The tide turns at noon.\n", encoding="utf-8")
        second = subprocess.run([os.environ["HAYLEN_UI_APP"], "--link", note.as_uri()], stdin=subprocess.DEVNULL, capture_output=True, text=True, timeout=HaylenUiTestCase.TIMEOUT)
        assert second.returncode == 0, f"The second process of the file ended with the status {second.returncode} and the output {second.stdout}{second.stderr}."
        self.wait_for('Pass: A file opens the app. Files: 1. The file "island note.demonote" says "The tide turns at noon.".')
        self.save_screenshot("linux-file-opened")
