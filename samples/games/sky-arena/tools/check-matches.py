"""Plays the three online modes of the game between machines and compares what each device saw: the states of a duel, the planes of a squad and of the arena, and the steps that a player of the arena predicted. It also plays a duel whose lobby server dies in the middle and a squad whose host leaves its friends.

Run it from the repository with `uv run samples/games/sky-arena/tools/check-matches.py`, the address of the server and one command for each device, as `docs/tools/testing.md` describes. The commands start the devices, on this machine or on others through `ssh`, and hold `{arguments}` where the launch arguments of the game go. The script ends everything that it started, also when a match fails, and exits with a failure when any device disagrees.
"""

import argparse
import itertools
import os
import sys
from pathlib import Path
from typing import ClassVar

from match_device import MatchDevice
from match_report import MatchReport
from server_ports import ServerPorts

from haylen.core.clock import Clock
from haylen.core.errors.haylen_error import HaylenError
from haylen.core.errors.invalid_option_error import InvalidOptionError
from haylen.core.process import Process
from haylen.core.repository import Repository
from haylen.core.terminal import Terminal
from haylen.core.tooling_context import ToolingContext


class MatchChecker:
    """Plays the matches one after another, each model under each network."""

    MODES = ("duel", "squad", "arena")
    # The matches that lose a part on the way, each with the mode of the game that it plays: the lobby server under a duel, and the host of a squad.
    LOSSES: ClassVar[dict[str, str]] = {"serverless": "duel", "handover": "squad"}
    NETWORKS = ("wifi", "mobile", "poor")
    OUTPUT = Repository.ROOT / "build" / "matches"
    # How long the server or a host takes to start, and a player to build, start and play its seconds.
    START_SECONDS = 600
    # The part of a match that passes before it loses something.
    LOSS_SHARE = 1 / 3
    # How long the last messages of a match take to arrive.
    SETTLE_SECONDS = 3
    CLEANUP_SECONDS = 120

    def __init__(self, context: ToolingContext, options: argparse.Namespace) -> None:
        self.context = context
        self.options = options
        self.terminal = context.terminal
        self.players = [MatchChecker.read_player(text) for text in options.player]
        self.running: list[MatchDevice] = []
        self.server: MatchDevice | None = None
        self.failed = 0

    @staticmethod
    def read_player(text: str) -> tuple[str, str, str]:
        """Reads `<machine>/<name>=<command>`."""
        name, separator, command = text.partition("=")
        machine, slash, device = name.partition("/")
        if not (separator and slash and machine and device):
            raise InvalidOptionError(
                f'The player "{name}" does not have the form "<machine>/<name>=<command>", such as "mac/headless=haylen-headless samples/games/sky-arena -- {MatchDevice.ARGUMENTS}".'
            )
        return machine, name, command

    def turns(self) -> list[list[tuple[str, str, str]]]:
        """The players that play together: one of each machine, so no machine carries two of them at once."""
        machines: dict[str, list[tuple[str, str, str]]] = {}
        for player in self.players:
            machines.setdefault(player[0], []).append(player)
        return [[player for player in turn if player] for turn in itertools.zip_longest(*machines.values())]

    def run(self) -> int:
        try:
            self.options.output.mkdir(parents=True, exist_ok=True)
            self.server = self.start_server()
            for network, mode in itertools.product(self.options.network or ("mobile", "poor"), self.options.mode or (*MatchChecker.MODES, *MatchChecker.LOSSES)):
                self.play(mode, network)
        finally:
            self.stop(self.running)
            self.clean()
        return self.failed

    def start_server(self) -> MatchDevice:
        self.terminal.step("Starting the server")
        server = self.start("server", self.options.server, "server", ["--check", str(self.options.seconds)])
        server.wait_for("state", "did not run its arena", MatchChecker.START_SECONDS)
        ServerPorts.check(self.options.address)
        self.terminal.success("The four ports of the server answer.")
        return server

    def play(self, mode: str, network: str) -> None:
        self.terminal.step(f'Playing "{mode}" on the network "{network}"')
        game = MatchChecker.LOSSES.get(mode, mode)
        turns = self.turns() if game != "duel" else [[player] for player in self.players]
        if mode == "handover":
            turns = [turn for turn in turns if len(turn) > 1]
            if not turns:
                self.report(f"{mode} {network}", ["The host needs two friends who stay, so name players of two machines."], "")
        for turn in turns:
            started = []
            try:
                self.play_turn(mode, network, turn, started)
            except HaylenError as error:
                self.report(f"{mode} {network}", [error.message, *error.details.splitlines()], "")
            finally:
                self.stop(started)
            if self.server not in self.running:
                self.server = self.start_server()

    def play_turn(self, mode: str, network: str, turn: list[tuple[str, str, str]], started: list[MatchDevice]) -> None:
        """Plays one match and compares each player with the device that ran it, which is the server in the arena and a host in the other modes."""
        label, game = f"{mode}-{network}", MatchChecker.LOSSES.get(mode, mode)
        play, host = ["--play", "enter"], self.server
        if mode != "arena":
            leave = ["--leave", str(round(self.options.seconds * MatchChecker.LOSS_SHARE))] if mode == "handover" else []
            host = self.start("host", self.options.host, f"{label}-host-{turn[0][1]}", ["--mode", game, "--play", "host", *leave, *self.shared()])
            started.append(host)
            play = ["--play", "join", "--code", host.wait_for("code", "shows no invite code", MatchChecker.START_SECONDS)["code"]]

        players = [self.start(name, command, f"{label}-{name}", ["--mode", game, *play, "--network", network, *self.shared()]) for _, name, command in turn]
        started += players
        if mode == "serverless":
            self.end_server(players)
        for player in players:
            player.wait_for("done", "did not end its match", MatchChecker.START_SECONDS + self.options.seconds)
        self.context.clock.sleep(MatchChecker.SETTLE_SECONDS)
        self.stop([device for device in started if device is not self.server])

        for player in players:
            report = MatchReport(self.options.seconds)
            report.expect_healthy(host, ends=False)
            report.expect_healthy(player, ends=True)
            if mode == "handover":
                report.compare_handover(players, player)
            elif game == "duel":
                report.compare_duel(host, player)
            else:
                report.compare_states(host, player)
            if mode == "arena":
                report.compare_prediction(self.server, player)
            self.report(player.name, report.problems, report.summary)

    def end_server(self, players: list[MatchDevice]) -> None:
        """Kills the server once the match ran its share, so the rest of it goes on between the players alone, who only notice that nobody answers."""
        for player in players:
            player.wait_for("hash", "did not start its duel", MatchChecker.START_SECONDS)
        self.context.clock.sleep(self.options.seconds * MatchChecker.LOSS_SHARE)
        self.terminal.step("Killing the server under the match")
        self.running.remove(self.server)
        self.server.crash()

    def shared(self) -> list[str]:
        return ["--server", self.options.address, "--check", str(self.options.seconds)]

    def start(self, name: str, command: str, log: str, arguments: list[str]) -> MatchDevice:
        device = MatchDevice(self.context, name, command, arguments, self.options.address, self.options.output / f"{log.replace('/', '-')}.log")
        self.running.append(device)
        return device

    def stop(self, devices: list[MatchDevice]) -> None:
        for device in reversed(list(devices)):
            if device in self.running:
                self.running.remove(device)
                device.stop()

    def report(self, name: str, problems: list[str], summary: str) -> None:
        self.failed += 1 if problems else 0
        self.terminal.item(Terminal.Sign.FAILED if problems else Terminal.Sign.PASSED, name if problems else f"{name}: {summary}")
        for problem in problems:
            self.terminal.item(Terminal.Sign.FAILED, problem, Terminal.INDENT * 2)

    def clean(self) -> None:
        """Runs every command that takes the app off a device, also after one of them failed."""
        for command in self.options.cleanup:
            child = self.context.process.spawn(["sh", "-c", command], session=True)
            if child.wait(MatchChecker.CLEANUP_SECONDS) != 0:
                self.report("cleanup", [f"The cleanup command {self.options.cleanup.index(command) + 1} failed or did not end within {MatchChecker.CLEANUP_SECONDS} seconds."], "")
            child.kill()

    @staticmethod
    def main() -> None:
        parser = argparse.ArgumentParser(description="Plays the online modes of the game between machines and compares what each device saw.")
        parser.add_argument("--address", required=True, help="The address of the server, as the players reach it, with its first port when it is not 7400.")
        parser.add_argument("--server", required=True, metavar="COMMAND", help='The command that runs the server, with "{arguments}" where the launch arguments go.')
        parser.add_argument("--host", required=True, metavar="COMMAND", help="The command that runs the player who hosts the duels and the squads.")
        parser.add_argument("--player", required=True, action="append", metavar="MACHINE/NAME=COMMAND", help="A device that plays. The devices of one machine play in turns. The option repeats.")
        parser.add_argument("--cleanup", action="append", default=[], metavar="COMMAND", help="A command that runs at the end, such as the one that uninstalls the app. The option repeats.")
        parser.add_argument("--mode", action="append", choices=(*MatchChecker.MODES, *MatchChecker.LOSSES), help="A match to play instead of all of them. The option repeats.")
        parser.add_argument("--network", action="append", choices=MatchChecker.NETWORKS, help='A network to simulate instead of "mobile" and "poor". The option repeats.')
        parser.add_argument("--seconds", type=int, default=45, help="The seconds of each match, 45 by default.")
        parser.add_argument("--output", type=Path, default=MatchChecker.OUTPUT, help="The folder of the logs.")
        options = parser.parse_args()

        clock = Clock()
        terminal = Terminal(sys.stdout, sys.stderr, os.environ, Repository.LOGS / "check-matches.log")
        context = ToolingContext(terminal, Process(terminal, clock), clock, 1, os.environ)
        try:
            failed = MatchChecker(context, options).run()
        except HaylenError as error:
            terminal.error(error.message, error.details)
            sys.exit(1)
        sys.exit(1 if failed else 0)


if __name__ == "__main__":
    MatchChecker.main()
