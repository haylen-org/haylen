import io
import subprocess
import sys
import time
from pathlib import Path

import pytest

from haylen.core.clock import Clock
from haylen.core.errors.build_error import BuildError
from haylen.core.process import Process
from haylen.core.terminal import Terminal
from tests.support.manual_clock import ManualClock


class ProcessTest:
    def test_a_tool_that_streams_with_structured_output_keeps_the_standard_output_for_the_json_document(self, tmp_path):
        with (tmp_path / "stdout").open("w+", encoding="utf-8") as stdout, (tmp_path / "stderr").open("w+", encoding="utf-8") as stderr:
            terminal = Terminal(stdout, stderr, {}, tmp_path / "command.log", structured=True)
            terminal.verbose = True
            Process(terminal, Clock()).run([sys.executable, "-c", "print('The tool streams this line.')"], cwd=tmp_path)

        assert (tmp_path / "stdout").read_text(encoding="utf-8") == ""
        assert "The tool streams this line." in (tmp_path / "stderr").read_text(encoding="utf-8")

    def test_a_tool_that_streams_prints_its_command_line_only_when_the_terminal_is_verbose(self, tmp_path):
        command = [sys.executable, "-c", "pass"]
        printed = []
        for verbose in (False, True):
            output = io.StringIO()
            terminal = Terminal(output, output, {}, tmp_path / "command.log")
            terminal.verbose = verbose
            Process(terminal, Clock()).run(command, cwd=tmp_path, stream=True)
            printed.append(output.getvalue())

        assert printed == ["", f"$ {Terminal.command_line(command)}\n"]

    def test_a_quiet_tool_writes_its_command_line_into_the_log_and_never_into_the_terminal(self, tmp_path):
        command = [sys.executable, "-c", "print('The tool writes this line.')"]
        output = io.StringIO()
        Process(Terminal(output, output, {}, tmp_path / "command.log"), Clock()).run(command, cwd=tmp_path)

        assert output.getvalue() == ""
        assert (tmp_path / "command.log").read_text(encoding="utf-8") == f"$ {Terminal.command_line(command)}\nThe tool writes this line.\n"

    def test_a_tool_that_ends_before_it_reads_its_input_answers_with_its_exit_status(self, tmp_path):
        output = io.StringIO()
        process = Process(Terminal(output, output, {}, tmp_path / "command.log"), Clock())
        command = [sys.executable, "-c", "import sys; sys.exit('The tool cannot start.')"]
        # The text is larger than the pipe between the two, so its write waits for a tool that never reads it.
        code = process.exchange(command, "x" * 1_000_000, lambda line: False, title="The tool", cwd=tmp_path, env=None, seconds=60, last="cancel", scrub=str)
        assert code == 1
        assert "The tool cannot start." in (tmp_path / "command.log").read_text(encoding="utf-8")

    def test_a_tool_that_passes_the_bound_of_a_check_is_stopped_and_fails_with_its_output(self, tmp_path):
        # A driver of the web checks once waited six hours for a browser, so a tool that a check bounds ends with its bound in every way it runs.
        command = [sys.executable, "-c", "import time; print('The tool starts.', flush=True); time.sleep(60)"]
        output = io.StringIO()
        process = Process(Terminal(output, output, {}, tmp_path / "command.log"), Clock())
        expired = f'The command "{Path(sys.executable).name}" did not end within 2 seconds, so it was stopped.'

        started = time.monotonic()
        with pytest.raises(BuildError) as captured:
            process.capture(command, seconds=2)
        assert captured.value.message == f"{expired} Its output follows."
        assert captured.value.details == "The tool starts."

        with pytest.raises(BuildError) as quiet:
            process.run(command, seconds=2)
        assert quiet.value.message.startswith(f"{expired} Its last lines follow")
        assert quiet.value.details == "The tool starts."

        with pytest.raises(BuildError) as streamed:
            process.run(command, stream=True, seconds=2)
        assert streamed.value.message == expired
        assert time.monotonic() - started < 30

    def test_a_quiet_tool_ends_with_the_bound_that_passes_on_the_clock_of_the_context(self, tmp_path):
        command = [sys.executable, "-c", "import time; time.sleep(600)"]
        output = io.StringIO()
        process = Process(Terminal(output, output, {}, tmp_path / "command.log"), ManualClock())

        started = time.monotonic()
        with pytest.raises(BuildError) as captured:
            process.run(command, cwd=tmp_path, seconds=300)
        assert captured.value.message.startswith(f'The command "{Path(sys.executable).name}" did not end within 300 seconds, so it was stopped.')
        assert time.monotonic() - started < 30

    def test_a_cleanup_that_fails_warns_with_the_reason_and_what_stays_and_never_raises(self, tmp_path):
        output = io.StringIO()
        process = Process(Terminal(output, output, {}, tmp_path / "command.log"), Clock())
        left = 'The app "com.haylen.app.tests" stays installed. Uninstall it by hand.'

        process.settle([sys.executable, "-c", "import sys; sys.exit('Failure [DELETE_FAILED_INTERNAL_ERROR]')"], seconds=60, left=left, cwd=tmp_path)
        process.settle([sys.executable, "-c", "import time; time.sleep(30)"], seconds=1, left=left, cwd=tmp_path)
        process.settle([sys.executable, "-c", "pass"], seconds=60, left=left, cwd=tmp_path)

        name = Path(sys.executable).name
        lines = output.getvalue().splitlines()
        assert lines == [
            f'Warning: The command "{name}" failed with exit code 1.',
            '  It says "Failure [DELETE_FAILED_INTERNAL_ERROR]".',
            f"  {left}",
            f'Warning: The command "{name}" did not end within 1 seconds, so it was stopped.',
            f"  {left}",
        ]

    def test_a_talk_that_breaks_off_after_the_tool_ended_closes_its_input_without_a_broken_pipe(self):
        with subprocess.Popen([sys.executable, "-c", "pass"], stdin=subprocess.PIPE, stdout=subprocess.PIPE, stderr=subprocess.PIPE, text=True, bufsize=1) as tool:
            tool.wait()
            Process.break_off(tool, '{"message": "cancel"}')

        assert tool.stdin.closed
