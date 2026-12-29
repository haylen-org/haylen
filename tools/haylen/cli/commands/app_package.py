import argparse
from collections.abc import Mapping
from pathlib import Path

from haylen.cli.arguments import Arguments
from haylen.cli.command import Command
from haylen.cli.command_session import CommandSession
from haylen.cli.option_values import OptionValues
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.repository import Repository
from haylen.core.schema_validator import SchemaValidator
from haylen.model.build_profile import BuildProfile
from haylen.model.configuration import Configuration
from haylen.model.package_request import PackageRequest
from haylen.model.product_folders import ProductFolders
from haylen.pipeline.report_printer import ReportPrinter


class AppPackageCommand(Command):
    PATH = ("app", "package")
    HELP = 'Build an app for a target, in the Release configuration by default, verify it and package it for distribution in a format of the backend of the target, such as "installer" or "steam" on Windows and Linux, "dmg" and "pkg" on the Mac, "ipa" on the devices of Apple, and "bundle", "wear", "automotive" or "apks" on Android, or in a format that a tool extension of a plugin adds. A build profile packages the app in every format that it names unless "--format" names one of them.'

    def configure(self, parser: argparse.ArgumentParser) -> None:
        Arguments.add_product(parser, target_required=True, configuration=Configuration.RELEASE)
        Arguments.add_previous_release(parser)
        parser.add_argument("--format", help='The format of the package, which the backend of the target names. Without it the command makes every format of the "formats" of the build profile.')
        parser.add_argument("-o", "--output", help='The folder of the package, "dist" in the app folder by default.')
        OptionValues.add(parser, 'An option of the format, which repeats, such as "appId=480" and "depots=windows=481" for Steam, with one "depots=<name>=<id>" for every depot.')

    def run(self, arguments: argparse.Namespace, session: CommandSession) -> Mapping[str, object]:
        pipeline = session.pipeline
        request = pipeline.package_request(Arguments.request(arguments, session, arguments.previous_release))
        resolved = pipeline.resolve(request, build_sdk=True)
        output = Path(arguments.output).expanduser().resolve() if arguments.output else request.app_folder / "dist"
        options = OptionValues.parse(arguments.option)
        packages = [PackageRequest(format_name, output, options) for format_name in AppPackageCommand.formats(arguments.format, resolved.app.profile)]
        for package in packages:
            pipeline.require_format(resolved, package)
        product = pipeline.build(pipeline.prepare(resolved))
        report = pipeline.verify(product)
        ReportPrinter.verification(report, session.terminal, f"`{Repository.shown(product.path)}`")

        files = []
        for package in packages:
            session.terminal.step(f'Packaging "{product.prepared.product.app.name}" for "{request.target}" as "{package.format}"')
            packaged = pipeline.package(product, package)
            for file in packaged:
                session.terminal.success(f"Packaged `{Repository.shown(Path(file))}`{AppPackageCommand.size(Path(file))}.")
            files.extend(packaged)
        build = str(ProductFolders.of(request.app_folder, product.prepared.product.identity).root)
        return {"formats": [package.format for package in packages], "files": files, "build": build, "warnings": list(session.terminal.warnings)}

    @staticmethod
    def size(file: Path) -> str:
        """The size of a package that is one file, as the end of a sentence."""
        return f", {file.stat().st_size / 1_000_000:.1f} MB" if file.is_file() else ""

    @staticmethod
    def formats(named: str | None, profile: BuildProfile | None) -> tuple[str, ...]:
        """The formats that a command makes: the one that `--format` names, which must be a format of the build profile that names formats, or else every format of the profile."""
        shipped = profile.formats if profile is not None else ()
        if named is not None:
            if shipped and named not in shipped:
                raise InvalidOptionError(
                    f'The build profile "{profile.name}" ships the formats {SchemaValidator.choices(shipped, "and")}, not "{named}". Name one of them with "--format", or leave it out to make all of them.'
                )
            return (named,)
        if not shipped:
            reason = f'the build profile "{profile.name}" names no "formats"' if profile is not None else "no build profile names them"
            raise InvalidOptionError(f'The command needs the format of the package with "--format", since {reason}.')
        return shipped
