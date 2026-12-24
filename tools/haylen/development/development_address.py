import socket
from dataclasses import dataclass

from haylen.core.errors.development_error import DevelopmentError
from haylen.development.development_reach import DevelopmentReach
from haylen.development.development_server import DevelopmentServer


@dataclass(frozen=True)
class DevelopmentAddress:
    """Where the development server of a run listens and the address at which the app reaches this machine. Unless the command names the address, the server listens on the loopback address for an app on this machine, on the address of this machine on the tunnel for a device behind one, and on every address of this machine for a device on the local network."""

    LOOPBACK = "127.0.0.1"
    EVERY_ADDRESS = "0.0.0.0"
    # An address of the documentation range that no network routes, which a UDP socket connects to without sending anything.
    PROBE = ("192.0.2.1", 9)

    listen: str
    reached: str

    @staticmethod
    def of(reach: DevelopmentReach, host: str | None, peer: str | None = None) -> DevelopmentAddress:
        """The address for an app that reaches this machine as `reach` says, where `host` is the address that the command names, or `None` without one, and `peer` is the address of the device on its tunnel for `DevelopmentReach.TUNNEL`. The server listens on a named address alone, the loopback address included."""
        if host is not None and host != DevelopmentAddress.EVERY_ADDRESS:
            return DevelopmentAddress(host, host)

        if reach is DevelopmentReach.TUNNEL:
            local = DevelopmentAddress.toward(str(peer))
            return DevelopmentAddress(host or local, local)
        if reach is DevelopmentReach.NETWORK:
            return DevelopmentAddress(DevelopmentAddress.EVERY_ADDRESS, DevelopmentAddress.local_network())
        return DevelopmentAddress(host or DevelopmentAddress.LOOPBACK, DevelopmentAddress.LOOPBACK)

    @staticmethod
    def local_network() -> str:
        """Returns the address of this machine on the network that reaches other networks, which devices on the same network connect to, and fails when this machine is on no such network."""
        with socket.socket(socket.AF_INET, socket.SOCK_DGRAM) as probe:
            try:
                probe.connect(DevelopmentAddress.PROBE)
            except OSError as error:
                raise DevelopmentError(f'This machine has no address on a network that devices reach: {error.strerror}. Join a network, or name the address with "--host".') from error
            return probe.getsockname()[0]

    @staticmethod
    def toward(peer: str) -> str:
        """Returns the address of this machine on the route to a device, such as its address on the tunnel of the device, which a UDP socket finds without sending anything."""
        family = socket.AF_INET6 if ":" in peer else socket.AF_INET
        with socket.socket(family, socket.SOCK_DGRAM) as probe:
            try:
                probe.connect((peer, DevelopmentAddress.PROBE[1]))
            except OSError as error:
                raise DevelopmentError(f'This machine has no route to the device at "{peer}": {error.strerror}. Connect the device again, by cable or on the network, as Xcode needs it.') from error
            return probe.getsockname()[0]

    def websocket(self, port: int, token: str) -> str:
        """The address of the development path that the app connects to, with the token of the run, and an IPv6 address in brackets."""
        host = f"[{self.reached}]" if ":" in self.reached else self.reached
        return f"ws://{host}:{port}{DevelopmentServer.PATH}?token={token}"
