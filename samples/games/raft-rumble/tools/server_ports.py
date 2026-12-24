import os
import socket
import struct

from haylen.core.errors.build_error import BuildError


class ServerPorts:
    """Asks each port of the server of the game for an answer, from this machine."""

    TCP = ((7400, "the pages of the lobbies"), (7402, "the pages of the arena"))
    UDP = ((7401, "the native apps of the lobbies"), (7403, "the native apps of the arena"))
    SECONDS = 2
    TRIES = 5

    @staticmethod
    def check(address: str) -> None:
        """Fails with the ports that do not answer, since then no device outside the network of the server can play."""
        closed = [f"{port} (TCP), which takes {who}" for port, who in ServerPorts.TCP if not ServerPorts.connects(address, port)]
        closed += [f"{port} (UDP), which takes {who}" for port, who in ServerPorts.UDP if not ServerPorts.answers(address, port)]
        if closed:
            raise BuildError(
                f"The server runs, and this machine gets no answer from these of its ports: {', '.join(closed)}. A firewall or a router between both machines holds them back. Open them there, or run the devices in the network of the server."
            )

    @staticmethod
    def connects(address: str, port: int) -> bool:
        try:
            with socket.create_connection((address, port), ServerPorts.SECONDS):
                return True
        except OSError:
            return False

    @staticmethod
    def answers(address: str, port: int) -> bool:
        """Sends the question of STUN, which every UDP session of a server answers with the address that it sees. The server drops a question shorter than its answer, so an attribute fills this one."""
        transaction = os.urandom(12)
        software = b"Haylen".ljust(40)
        question = struct.pack(">HHI", 1, 4 + len(software), 0x2112A442) + transaction + struct.pack(">HH", 0x8022, len(software)) + software
        try:
            family, kind, protocol, _, target = socket.getaddrinfo(address, port, type=socket.SOCK_DGRAM)[0]
            with socket.socket(family, kind, protocol) as asking:
                asking.settimeout(ServerPorts.SECONDS)
                return any(ServerPorts.asks(asking, target, question, transaction) for _ in range(ServerPorts.TRIES))
        except OSError:
            return False

    @staticmethod
    def asks(asking: socket.socket, target: tuple, question: bytes, transaction: bytes) -> bool:
        # A packet of UDP may get lost, so a question without an answer goes out again.
        asking.sendto(question, target)
        try:
            return asking.recv(2048)[8:20] == transaction
        except TimeoutError:
            return False
