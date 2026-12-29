import math
from typing import ClassVar

from match_device import MatchDevice


class MatchReport:
    """Compares what the devices of a match wrote about it, and holds what is wrong and one sentence of what agreed."""

    STEP_RATE = 60
    # The precision of the state that the server sends, from `source/matches/replica.lua`: of a place, of a speed, of an angle and of a turn.
    PLACE = 0.05
    SPEED = 0.005
    ANGLE = 0.0005
    TURN = 0.00002
    # How far a field that travels rounded may lie from the one of the host. Every other field travels whole.
    ROUNDED: ClassVar[dict[str, float]] = {"x": PLACE, "y": PLACE, "speed": SPEED, "angle": ANGLE, "health": 0.5}
    # The share of a wrong speed that a plane makes good in each step and its highest speed, from `source/rules/plane.lua`.
    EASE = 0.055
    FAST = 11.8
    # The places of the log have three decimals.
    PRINTED = 0.001
    # The steps that a player of the arena sends a command early, from `source/matches/prediction.lua`, the part of a step that its clock rounds up, and the frame that a message waits for on each side.
    MARGIN = 2
    ROUNDING = 1
    FRAMES = 2
    # The least share of the steps whose outcome the player could know, and of the steps that the server ran with the command of the player.
    TOLD = 0.1
    COMMANDED = 0.9
    # The seconds that the friends of a host who left fly on together at least.
    HANDOVER_SECONDS = 10

    def __init__(self, seconds: int) -> None:
        self.seconds = seconds
        self.problems: list[str] = []
        self.summary = ""

    def expect(self, right: bool, problem: str) -> None:
        if not right:
            self.problems.append(problem)

    def expect_healthy(self, device: MatchDevice, ends: bool) -> None:
        """Every device plays without an error, and the one whose match ends by itself says that it played its time."""
        self.expect(not device.errors, f"{device.name} logged an error: {device.errors[0] if device.errors else ''}")
        self.expect(device.damaged == 0, f"{device.name} cut {device.damaged} lines of its log.")
        done = device.of("done")
        self.expect(bool(done) or not ends, f"{device.name} did not say how its match ended.")
        self.expect(all(fact["passed"] for fact in done), f"{device.name} left its match early, for the reason {done[-1].get('reason') if done else None}.")

    def compare_duel(self, host: MatchDevice, player: MatchDevice) -> None:
        """Both sides of a rollback hold the same state in every step that no command changes any more, and one of them guessed wrong and played steps again, or the match proves nothing about it."""
        own, other = ({fact["step"]: fact["hash"] for fact in device.of("hash")} for device in (host, player))
        shared = sorted(own.keys() & other.keys())
        different = [step for step in shared if own[step] != other[step]]
        self.expect(len(shared) * 2 >= self.seconds, f"Both sides wrote only {len(shared)} states of the same step in {self.seconds} seconds.")
        self.expect(not different, f"Both sides differ in {len(different)} of {len(shared)} states, first in the step {different[0] if different else None}.")

        corrections = sum(fact["corrections"] for fact in player.of("done"))
        self.expect(corrections > 0, "The player never had to play steps again, so the match does not show a rollback.")
        self.summary = f"{len(shared)} equal states, {corrections} corrections"

    def compare_states(self, host: MatchDevice, player: MatchDevice) -> None:
        """A state that reached the player holds what the host had in the same step, each place within its precision."""
        self.compare_planes(host.of("state"), player.of("state"), self.seconds)

    def compare_handover(self, players: list[MatchDevice], player: MatchDevice) -> None:
        """Once the host left, one of its friends hosts the next sky and the others fly there with it, without a failure and without one of them alone."""
        heirs = [device for device in players if len(device.of("match")) > 1 and device.of("match")[1]["hosts"]]
        self.expect(len(heirs) == 1, f"{len(heirs)} friends host the sky after the host left, and one is right.")
        self.expect(len(player.of("match")) > 1, f"{player.name} never flew on after the host left.")
        if self.problems:
            return

        own, other = (device.between("state", device.of("match")[1], device.of("match")[2:3]) for device in (heirs[0], player))
        if player is heirs[0]:
            self.expect(bool(own), "The friend who hosts now ran no sky.")
            self.summary = f"hosts {len(own)} states after the host left"
            return
        self.compare_planes(own, other, MatchReport.HANDOVER_SECONDS)

    def compare_planes(self, host: list[dict], player: list[dict], seconds: int) -> None:
        own, other = ({(fact["step"], plane): fields for fact in facts for plane, fields in fact["planes"].items()} for facts in (host, player))
        shared = sorted(own.keys() & other.keys())
        steps = {step for step, _ in shared}
        different = [(step, plane, field) for step, plane in shared for field in self.different_fields(own[step, plane], other[step, plane])]
        self.expect(len(steps) * 2 >= seconds, f"The player heard only {len(steps)} of the states that the host wrote in {seconds} seconds.")
        if different:
            step, plane, field = different[0]
            self.problems.append(
                f'The player differs from the host in {len(different)} fields, first in "{field}" of the plane {plane} in the step {step}: {other[step, plane].get(field)} instead of {own[step, plane].get(field)}.'
            )
        self.summary = f"{len(shared)} equal planes in {len(steps)} states"

    @staticmethod
    def different_fields(own: dict, other: dict) -> list[str]:
        different = []
        for field in sorted(own.keys() | other.keys()):
            here, there = own.get(field), other.get(field)
            near = field in MatchReport.ROUNDED and None not in (here, there) and abs(here - there) <= MatchReport.ROUNDED[field]
            if not near and here != there:
                different.append(field)
        return different

    def compare_prediction(self, server: MatchDevice, player: MatchDevice) -> None:
        """A player who predicts knows the newest state of the server and its own commands. So where nothing else happened to its plane since that state, the plane stands where the server puts it, up to what the precision of the state leaves open."""
        truth, guess = MatchReport.steps(server, "pushed"), MatchReport.steps(player, "known")
        shared = [key for key in sorted(guess) if key in truth]
        if not shared:
            self.problems.append("The server and the player wrote no step of the same plane.")
            return

        commanded = {key for key in shared if truth[key][2] == guess[key][2]}
        calm = {key for key in commanded if not truth[key][3]}
        told = [key for key in shared if all((key[0], step) in calm for step in range(guess[key][3] + 1, key[1] + 1))]
        errors = [max(abs(truth[key][0] - guess[key][0]), abs(truth[key][1] - guess[key][1])) for key in told]
        wrong = [key for key, error in zip(told, errors, strict=True) if error > MatchReport.place_limit(key[1] - guess[key][3])]
        limit = max((MatchReport.place_limit(key[1] - guess[key][3]) for key in told), default=0)
        self.expect(
            len(commanded) >= len(shared) * MatchReport.COMMANDED, f"The server ran {len(shared) - len(commanded)} of {len(shared)} steps without the command of the player, which came too late."
        )
        self.expect(len(told) >= len(shared) * MatchReport.TOLD, f"The player could know only {len(told)} of {len(shared)} steps, so the match does not show a prediction.")
        if wrong:
            self.problems.append(
                f"The player predicted {len(wrong)} of {len(told)} steps wrong that it could know, first the step {wrong[0][1]}, by up to {max(errors):.3f} units and with a limit of {limit:.3f}."
            )

        leads = sorted(key[1] - guess[key][3] for key in shared)
        lead, most = leads[len(leads) // 2], self.lead_limit(player)
        self.expect(lead <= most, f"The player runs {lead} steps ahead of the newest state of the server, and its network and its machine explain {most}.")
        pace = f"{MatchReport.server_pace(server, {step for _, step in shared})}, and {MatchReport.player_pace(player)}"
        if self.problems:
            self.problems.append(f"In this match {pace}. A machine that is too busy for its part makes a prediction look wrong.")
        self.summary += f", {len(told)} of {len(shared)} predicted steps known and right within {max(errors, default=0):.3f} units of {limit:.3f}, {lead} steps ahead of {most}, {pace}"

    @staticmethod
    def server_pace(server: MatchDevice, steps: set[int]) -> str:
        """How much of the time of the match the server kept up with. A machine that is too busy for its server leaves it behind the clocks of the players, which looks like a wrong prediction."""
        states = [fact for fact in server.of("state") if fact["step"] in steps]
        ran = states[-1]["step"] - states[0]["step"] if states else 0
        due = round((states[-1]["heard"] - states[0]["heard"]) * MatchReport.STEP_RATE) if states else 0
        return f"the server ran {ran} steps in the time of {due}"

    @staticmethod
    def player_pace(player: MatchDevice) -> str:
        """How long the player needed for the seconds that it played. Its app drops the time of frames that take too long, so a busy machine needs longer and sends its commands late."""
        tracks, done = player.of("track"), player.of("done")
        needed = done[0]["heard"] - tracks[0]["heard"] + len(tracks[0]["x"]) / MatchReport.STEP_RATE if tracks and done else 0
        return f"the player played {done[0]['seconds'] if done else 0} seconds in {needed:.0f}"

    @staticmethod
    def steps(device: MatchDevice, last: str) -> dict[tuple[int, int], tuple]:
        """The place, the command and one more value of each step of each plane that a device followed."""
        return {(fact["object"], fact["first"] + index): values for fact in device.of("track") for index, values in enumerate(zip(fact["x"], fact["y"], fact["commands"], fact[last], strict=True))}

    @staticmethod
    def place_limit(steps: int) -> float:
        """The state rounds each number to half its precision. A wrong speed fades with every step, a wrong angle carries the plane aside in each step, and a wrong turn makes the angle worse in each step."""
        angle = MatchReport.ANGLE / 2 + MatchReport.TURN / 2 * steps
        return MatchReport.PLACE / 2 + MatchReport.SPEED / 2 / MatchReport.EASE + angle * steps * MatchReport.FAST + MatchReport.PRINTED

    def lead_limit(self, player: MatchDevice) -> int:
        """The newest state is as old as its way to the player, and a command leaves as early as its way back takes with twice the jitter, so both make a round trip. A machine whose commands came late sends them earlier by the steps that its clock added."""
        trips = sorted(fact["roundTrip"] for fact in player.of("track") if "roundTrip" in fact)
        rises = sorted(fact["inputRise"] for fact in player.of("track") if "inputRise" in fact)
        jitter = player.of("done")[0]["network"]["jitter"] if player.of("done") else 0
        trip = trips[len(trips) // 2] if trips else 0
        rise = rises[len(rises) // 2] if rises else 0
        return math.ceil((trip + 2 * jitter) * MatchReport.STEP_RATE) + MatchReport.MARGIN + MatchReport.ROUNDING + MatchReport.FRAMES + rise
