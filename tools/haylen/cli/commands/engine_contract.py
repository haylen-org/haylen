import argparse
from collections.abc import Mapping

from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.contract.contract_generator import ContractGenerator
from haylen.core.repository import Repository
from haylen.toolchains.build_tools import BuildTools


class EngineContractCommand(Command):
    PATH = ("engine", "contract")
    HELP = 'Generate the C headers and the C++ layer of the plugin contract and its reference page from the description in "engine/contract", and the layers of the description of the tests in "engine/tests/data/contract", growing the version when the description changed, or check them with "--check".'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        parser.add_argument(
            "--check",
            action="store_true",
            help="Fail on a broken rule of the description, a description that changed without a new version and a generated file that differs, instead of writing files.",
        )

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        clang_format = BuildTools.CLANG_FORMAT.require()
        generator = ContractGenerator.repository(Repository.ROOT, clang_format)
        tests = ContractGenerator.tests(Repository.ROOT, clang_format)
        terminal = session.context.terminal
        if arguments.check:
            terminal.step("Checking the plugin contract against its description")
            result = generator.check(session.context.process)
            terminal.success(f"The {result['files']} generated files follow version {result['version']} of the plugin contract.")
            checked = tests.check(session.context.process)
            terminal.success(f"The {checked['files']} generated files of the tests follow version {checked['version']} of their description.")
            return {**result, "tests": checked}
        terminal.step("Generating the plugin contract from its description")
        result = generator.generate(session.context.process)
        terminal.success(f"The plugin contract has version {result['version']}, with {len(result['written'])} files written and {len(result['removed'])} removed.")
        generated = tests.generate(session.context.process)
        terminal.success(f"The description of the tests has version {generated['version']}, with {len(generated['written'])} files written and {len(generated['removed'])} removed.")
        return {**result, "tests": generated}
