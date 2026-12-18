from haylen.core.errors.haylen_error import HaylenError


class InvalidCommitMessageError(HaylenError):
    """A commit message that breaks the rule of the repository, such as one without a type prefix or with a body."""

    code = "invalidCommitMessage"
