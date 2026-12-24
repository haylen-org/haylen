import collections
import contextlib
import ctypes
import json
import os
import socket
import threading
from collections.abc import Mapping, Sequence
from ctypes import wintypes
from typing import BinaryIO

from haylen.core.clock import Clock
from haylen.development.websocket import WebSocket


class DevelopmentClient:
    """One app connected to the development server. The watcher, the keys of the run and its own connection hand it frames, which a thread of its own writes in their order, so an app that stopped reading, such as one on a phone that sleeps, holds up neither the terminal nor the other apps. The server lets go of the connection of such an app once it has more for it, and the app gets every change as it connects again."""

    # How long an app takes nothing of what waits for it, and how many bytes wait, before the next frame lets go of its connection.
    STALLED_SECONDS = 30
    MAX_WAITING = 64 * 1024 * 1024
    # The bytes of a frame that go out in one write, so a large file on a slow network counts as moving.
    CHUNK = 64 * 1024
    # How long the end of a connection waits for the frames before it, such as the one that closes the WebSocket.
    CLOSE_SECONDS = 1

    def __init__(self, stream: BinaryIO, connection: socket.socket, clock: Clock) -> None:
        self.stream = stream
        self.connection = connection
        self.clock = clock
        self.changed = threading.Condition()
        self.waiting: collections.deque[bytes] = collections.deque()
        self.waiting_bytes = 0
        # When the app last took a part of what waits for it.
        self.moved = clock.monotonic()
        self.ended = False
        # Whether the server let go of the connection since the app stopped reading.
        self.stalled = False
        self.writer = threading.Thread(target=self.write, daemon=True)
        self.writer.start()

    def send(self, opcode: int, payload: bytes) -> bool:
        """Hands the app one frame and tells whether its connection still takes frames."""
        return self.queue([WebSocket.frame(opcode, payload)])

    def send_batch(self, message: Mapping[str, object], contents: Sequence[bytes]) -> bool:
        """Hands the app the JSON message of a batch and then the bytes of each of its files, with no other frame between them."""
        return self.queue([WebSocket.frame(WebSocket.TEXT, json.dumps(message).encode()), *(WebSocket.frame(WebSocket.BINARY, content) for content in contents)])

    def queue(self, frames: Sequence[bytes]) -> bool:
        with self.changed:
            if self.waiting and not self.ended and (self.clock.monotonic() - self.moved > DevelopmentClient.STALLED_SECONDS or self.waiting_bytes > DevelopmentClient.MAX_WAITING):
                self.stalled = True
                self.ended = True
                self.let_go()
            if self.ended:
                return False

            if not self.waiting:
                self.moved = self.clock.monotonic()
            self.waiting.extend(frames)
            self.waiting_bytes += sum(map(len, frames))
            self.changed.notify()
        return True

    def let_go(self) -> None:
        """Ends the connection, which wakes the thread that writes to it and the one that reads from it."""
        # An app that left at the same moment ended the connection already.
        with contextlib.suppress(OSError):
            self.connection.shutdown(socket.SHUT_RDWR)
            if os.name == "nt":
                self.cancel()

    def cancel(self) -> None:
        """Ends the reads and writes that threads wait in, which the shutdown of a connection leaves waiting on Windows. A connection that no thread waits in answers with an error, which means nothing here, so the answer goes unread."""
        cancel = ctypes.WinDLL("kernel32").CancelIoEx
        cancel.argtypes = [wintypes.HANDLE, ctypes.c_void_p]
        cancel(self.connection.fileno(), None)

    def close(self) -> None:
        """Takes no more frames and waits a moment for the ones before it."""
        with self.changed:
            self.ended = True
            self.changed.notify()
        self.writer.join(DevelopmentClient.CLOSE_SECONDS)

    def write(self) -> None:
        """Writes the frames that wait until the connection ends. The thread that reads from the connection learns of its end by itself."""
        while (frame := self.next_frame()) is not None:
            try:
                for start in range(0, len(frame), DevelopmentClient.CHUNK):
                    self.stream.write(frame[start : start + DevelopmentClient.CHUNK])
                    self.moved = self.clock.monotonic()
                self.stream.flush()
            except OSError:
                with self.changed:
                    self.ended = True
                return
            with self.changed:
                self.waiting.popleft()
                self.waiting_bytes -= len(frame)

    def next_frame(self) -> bytes | None:
        """Waits for a frame and leaves it in its place until it is written, or returns nothing once the connection takes no more and none waits."""
        with self.changed:
            self.changed.wait_for(lambda: self.waiting or self.ended)
            return self.waiting[0] if self.waiting else None
