import argparse
import json
import os
import sys
import traceback

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_parser import CommandParser
from haylen.cli.command_session import CommandSession
from haylen.cli.command_tree import CommandTree
from haylen.cli.terminated import Terminated
from haylen.core.clock import Clock
from haylen.core.errors.file_access_error import FileAccessError
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.host import Host
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext


class Application:
    """The command line `haylen`: it parses the command, prints its steps in the terminal or its result as JSON with `--json`, and ends with the sentence of a failure instead of a traceback. The launchers `haylen` and `haylen.cmd` only run it through uv."""

    @staticmethod
    def main() -> None:
        # A console of Windows takes any text, while a pipe or a file there takes the code page of the system, so a character outside it prints as a replacement instead of stopping the command.
        for stream in (sys.stdout, sys.stderr):
            stream.reconfigure(errors="replace")
        Terminated.install()
        words = sys.argv[1:]
        try:
            arguments, command = Application.parse(*Application.parser(), words)
        except InvalidOptionError as error:
            structured = "--json" in (words[: words.index("--")] if "--" in words else words)
            Application.fail(error, Terminal(sys.stdout, sys.stderr, os.environ, Repository.LOGS / "haylen.log", structured=structured), structured)
            raise SystemExit(2) from None

        terminal = Terminal(sys.stdout, sys.stderr, os.environ, Repository.LOGS / f"{'-'.join(command.PATH)}.log", structured=arguments.json)
        terminal.verbose = arguments.verbose
        terminal.log.unlink(missing_ok=True)
        # OpenSSL builds with its own `make` as one step of the build, which takes the jobs of `--jobs` from `MAKEFLAGS` when it runs. The variable `CMAKE_BUILD_PARALLEL_LEVEL` would write a number of jobs into the tree instead, and another number would build OpenSSL again. The `nmake` of Windows knows no jobs.
        os.environ.pop("CMAKE_BUILD_PARALLEL_LEVEL", None)
        if Host.system() != "windows":
            os.environ["MAKEFLAGS"] = f"-j{arguments.jobs}"
        clock = Clock()
        session = CommandSession(ToolingContext(terminal, Process(terminal, clock), clock, arguments.jobs, os.environ, arguments.keep_going), arguments.json, Application.parsers)

        try:
            result = command.run(arguments, session)
        except HaylenError as error:
            Application.fail(error, terminal, arguments.json)
            raise SystemExit(1) from None
        except OSError as error:
            # The log keeps where the command failed, which only the people who develop the tooling read.
            terminal.log.parent.mkdir(parents=True, exist_ok=True)
            with terminal.log.open("a", encoding="utf-8") as log:
                log.write(traceback.format_exc())
            Application.fail(FileAccessError.of(error), terminal, arguments.json)
            raise SystemExit(1) from None
        except KeyboardInterrupt:
            raise SystemExit(130) from None
        except Terminated as ended:
            raise SystemExit(128 + ended.number) from None
        if arguments.json:
            print(json.dumps({"ok": True, "result": result or {}}, indent=4, default=str))

    @staticmethod
    def parse(parser: CommandParser, commands: dict[tuple[str, ...], Command], words: list[str]) -> tuple[argparse.Namespace, Command]:
        """Parses the words of a command line up to its first `--` and hands the command the words after it as `launch_arguments`, the launch arguments of the app, the options of a benchmark or the arguments of the command of a plugin, which only a command that hands them on takes."""
        launch = words[words.index("--") + 1 :] if "--" in words else None
        arguments, unknown = parser.parse_known_args(words if launch is None else words[: words.index("--")])
        command = commands[arguments.command_path]
        if unknown:
            command_line = f"haylen {' '.join(command.PATH)}"
            raise InvalidOptionError(f'The command "{command_line}" does not take "{" ".join(unknown)}". Run "{command_line} --help" to see what it takes.')
        if launch is not None and not command.LAUNCH_ARGUMENTS:
            raise InvalidOptionError(
                f'The command "haylen {" ".join(command.PATH)}" takes no arguments after "--". Only "haylen app run" and "haylen app check" hand them to the app, "haylen engine bench" to a benchmark, and "haylen plugin run" to the command of a plugin.'
            )
        arguments.launch_arguments = tuple(launch or ())
        return arguments, command

    @staticmethod
    def fail(error: HaylenError, terminal: Terminal, structured: bool) -> None:
        if structured:
            print(json.dumps({"ok": False, "error": error.describe()}, indent=4))
            return
        terminal.error(error.message, error.details)

    @staticmethod
    def parser() -> tuple[CommandParser, dict[tuple[str, ...], Command]]:
        """Builds the parser of every command of the tree, with the global options that every command also takes after its words."""
        parser = CommandParser(
            prog="haylen",
            description="Creates, prepares, builds, verifies and runs Haylen apps through the backends of their targets, builds the engine SDKs and develops the engine.",
        )
        parser.add_argument("--version", action="version", version=f"Haylen {Repository.engine_version()}", help="Show the version of the engine and exit.")
        Application.global_options(parser, argparse.SUPPRESS)
        parser.set_defaults(verbose=False, json=False, jobs=Host.default_jobs(), keep_going=False)
        common = argparse.ArgumentParser(add_help=False)
        Application.global_options(common, argparse.SUPPRESS)

        commands: dict[tuple[str, ...], Command] = {}
        groups = {(): parser.add_subparsers(dest="command", required=True, metavar="command")}
        for command_class in CommandTree.COMMANDS:
            command = command_class()
            for depth in range(1, len(command.PATH)):
                prefix = command.PATH[:depth]
                if prefix not in groups:
                    group = groups[prefix[:-1]].add_parser(prefix[-1], parents=[common], help=CommandTree.GROUPS[prefix])
                    groups[prefix] = group.add_subparsers(dest=f"action_{depth}", required=True, metavar="action")
            sub = groups[command.PATH[:-1]].add_parser(command.PATH[-1], parents=[common], help=command.HELP, description=command.HELP)
            command.configure(sub)
            sub.set_defaults(command_path=command.PATH)
            commands[command.PATH] = command
        return parser, commands

    @staticmethod
    def parsers() -> dict[tuple[str, ...], argparse.ArgumentParser]:
        """A parser of each command of the tree with its own arguments alone, by the words of the command."""
        parsers = {}
        for command_class in CommandTree.COMMANDS:
            parsers[command_class.PATH] = argparse.ArgumentParser(add_help=False)
            command_class().configure(parsers[command_class.PATH])
        return parsers

    @staticmethod
    def global_options(parser: argparse.ArgumentParser, default: object) -> None:
        parser.add_argument(
            "--verbose",
            action="store_true",
            default=default,
            help='Show the whole output of every tool in the terminal, which a command otherwise keeps in its log in "build/logs".',
        )
        parser.add_argument(
            "--json",
            action="store_true",
            default=default,
            help="Print the result of the command as one JSON document, and its steps and the output of its tools on the error output, for continuous integration and editors.",
        )
        parser.add_argument("--jobs", type=Arguments.count, default=default, help="Parallel jobs of the builds, one less than the processors of this machine by default.")
