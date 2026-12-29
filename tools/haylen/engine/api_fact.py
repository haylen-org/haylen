from dataclasses import dataclass


@dataclass(frozen=True)
class ApiFact:
    """One fact of the public API in one line, such as "haylen.timers.Timers function after parameter 1 seconds f64", with the fact it belongs to. A fact that callers have to meet, such as a key that a document must hold or a function that a plugin must implement, ends with the word `REQUIRED`."""

    REQUIRED = "required"

    text: str
    parent: str | None = None

    @property
    def is_required(self) -> bool:
        return self.text.endswith(f" {ApiFact.REQUIRED}")

    def needed(self) -> ApiFact:
        """The fact that callers have to meet this one, which may go later and never comes to something that existed without it."""
        return ApiFact(f"{self.text} {ApiFact.REQUIRED}", self.parent)
