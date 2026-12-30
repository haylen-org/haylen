from collections.abc import Iterator
from dataclasses import dataclass

from jeepney import DBusAddress, HeaderFields, MessageType, Properties, new_method_call
from jeepney.io.blocking import DBusConnection, open_dbus_connection


class AccessibleTree:
    """The tree of accessible elements that the apps of a Linux session give their screen readers through AT-SPI, read from the accessibility bus of the session. An element is an object of the connection of its app, whose interfaces `Accessible` and `Component` tell its name, its children, its states and its place."""

    TIMEOUT_SECONDS = 30
    REGISTRY = "org.a11y.atspi.Registry"
    # The object of the registry whose children are the apps of the session.
    DESKTOP = "/org/a11y/atspi/accessible/root"
    ACCESSIBLE = "org.a11y.atspi.Accessible"
    COMPONENT = "org.a11y.atspi.Component"
    TEXT = "org.a11y.atspi.Text"
    # The character that stands for each child inside the text of an element.
    CHILD = "\N{OBJECT REPLACEMENT CHARACTER}"
    # The coordinates of the screen, as AT-SPI numbers them.
    SCREEN = 0
    # The bits of the focus and of an element that shows in the states of an element, as AT-SPI numbers them.
    FOCUSED = 12
    SHOWING = 25
    # The answers of a bus or an app about an element that left the tree since the tree named it.
    GONE = frozenset(
        {
            "org.freedesktop.DBus.Error.UnknownObject",
            "org.freedesktop.DBus.Error.UnknownMethod",
            "org.freedesktop.DBus.Error.UnknownInterface",
            "org.freedesktop.DBus.Error.ServiceUnknown",
            "org.freedesktop.DBus.Error.NameHasNoOwner",
        }
    )

    class GoneError(Exception):
        """The element left the tree, as elements do while the frames of the app go on."""

    @dataclass(frozen=True)
    class Element:
        connection: str
        path: str

    def __init__(self) -> None:
        with open_dbus_connection("SESSION", auth_timeout=AccessibleTree.TIMEOUT_SECONDS) as session:
            (address,) = AccessibleTree.ask(session, "org.a11y.Bus", "/org/a11y/bus", "org.a11y.Bus", "GetAddress")
        self.bus = open_dbus_connection(address, auth_timeout=AccessibleTree.TIMEOUT_SECONDS)

    def close(self) -> None:
        self.bus.close()

    @staticmethod
    def answer(bus: DBusConnection, message) -> tuple:
        """The values that a call answers with, or `GoneError` when its element left the tree."""
        reply = bus.send_and_get_reply(message, timeout=AccessibleTree.TIMEOUT_SECONDS)
        if reply.header.message_type is not MessageType.error:
            return reply.body
        name = reply.header.fields.get(HeaderFields.error_name, "")
        assert name in AccessibleTree.GONE, f'The accessibility bus answers with the error "{name}": {" ".join(str(part) for part in reply.body)}'
        raise AccessibleTree.GoneError(name)

    @staticmethod
    def ask(bus: DBusConnection, connection: str, path: str, interface: str, method: str, signature: str | None = None, body: tuple = ()) -> tuple:
        return AccessibleTree.answer(bus, new_method_call(DBusAddress(path, connection, interface), method, signature, body))

    def call(self, element: Element, interface: str, method: str, signature: str | None = None, body: tuple = ()) -> tuple:
        return AccessibleTree.ask(self.bus, element.connection, element.path, interface, method, signature, body)

    def children(self, element: Element) -> list[Element]:
        (children,) = self.call(element, AccessibleTree.ACCESSIBLE, "GetChildren")
        return [AccessibleTree.Element(connection, path) for connection, path in children]

    def name(self, element: Element) -> str:
        """The name of the element, or the text of one that has no name, such as a paragraph of a page."""
        address = DBusAddress(element.path, element.connection, AccessibleTree.ACCESSIBLE)
        ((_, name),) = AccessibleTree.answer(self.bus, Properties(address).get("Name"))
        if name:
            return name
        (interfaces,) = self.call(element, AccessibleTree.ACCESSIBLE, "GetInterfaces")
        if AccessibleTree.TEXT not in interfaces:
            return ""
        (text,) = self.call(element, AccessibleTree.TEXT, "GetText", "ii", (0, -1))
        return text.replace(AccessibleTree.CHILD, "")

    def bounds(self, element: Element) -> tuple[int, int, int, int]:
        """The left edge, the top edge, the width and the height of the element in the pixels of the screen."""
        ((left, top, width, height),) = self.call(element, AccessibleTree.COMPONENT, "GetExtents", "u", (AccessibleTree.SCREEN,))
        return left, top, width, height

    def is_focused(self, element: Element) -> bool:
        return self.has_state(element, AccessibleTree.FOCUSED)

    def has_state(self, element: Element, state: int) -> bool:
        (states,) = self.call(element, AccessibleTree.ACCESSIBLE, "GetState")
        return bool(states[0] & (1 << state))

    def apps(self) -> list[Element]:
        """The apps of the session, whose children are their windows."""
        return self.children(AccessibleTree.Element(AccessibleTree.REGISTRY, AccessibleTree.DESKTOP))

    def window(self, process: int) -> Element | None:
        """The first window of the app that runs as the process, or None while the registry does not list it. A process that starts GTK for a view or a dialog is in the registry twice, and the entry of GTK holds no window of the app."""
        for app in self.apps():
            try:
                (owner,) = AccessibleTree.ask(self.bus, "org.freedesktop.DBus", "/org/freedesktop/DBus", "org.freedesktop.DBus", "GetConnectionUnixProcessID", "s", (app.connection,))
                windows = self.children(app) if owner == process else []
                if windows:
                    return windows[0]
            except AccessibleTree.GoneError:
                continue
        return None

    def shown(self, name: str) -> list[str]:
        """The texts that the windows of the app with the name show, such as those of an input method, or none while it shows no window."""
        texts = []
        for app in self.apps():
            try:
                walk = self.walk(app) if self.name(app) == name else ()
                texts += [text for element, text in walk if text and self.is_shown(element)]
            except AccessibleTree.GoneError:
                continue
        return texts

    def is_shown(self, element: Element) -> bool:
        """Whether the element shows on the screen, which one that left the tree does not."""
        try:
            return self.has_state(element, AccessibleTree.SHOWING)
        except AccessibleTree.GoneError:
            return False

    def walk(self, element: Element) -> Iterator[tuple[Element, str]]:
        """Every element under the element with its name, each before its children and in the order that a screen reader reads them. An element that leaves the tree meanwhile leaves the walk with its children."""
        pending = self.children(element)[::-1]
        while pending:
            current = pending.pop()
            try:
                name = self.name(current)
                children = self.children(current)
            except AccessibleTree.GoneError:
                continue
            yield current, name
            pending += children[::-1]
