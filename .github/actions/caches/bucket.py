import json
import os
import subprocess
import time
from dataclasses import dataclass
from pathlib import Path


class Bucket:
    """The bucket of the compiler cache, which the AWS CLI of the runner reaches through its S3 API with the token of the job and the configuration "aws-cli.config" next to the script."""

    class Error(Exception):
        """A command of the AWS CLI that the bucket did not complete, whose message names the object, its size, how long the command ran and the answer of the bucket."""

    @dataclass(frozen=True)
    class Object:
        """An object of the bucket: the time it was stored and its size in bytes."""

        stored: str
        size: int

    def __init__(self, name: str, endpoint: str, region: str) -> None:
        self.name = name
        self.endpoint = endpoint
        # The S3 API of R2 checks the checksums that a request asks for, and the AWS CLI asks for them only where the API requires them.
        self.environment = {
            **os.environ,
            "AWS_CONFIG_FILE": str(Path(__file__).with_name("aws-cli.config")),
            "AWS_DEFAULT_REGION": region,
            "AWS_REQUEST_CHECKSUM_CALCULATION": "when_required",
            "AWS_RESPONSE_CHECKSUM_VALIDATION": "when_required",
        }

    @staticmethod
    def of_job() -> Bucket:
        """The bucket that the environment of the job hands sccache."""
        return Bucket(os.environ["SCCACHE_BUCKET"], os.environ["SCCACHE_ENDPOINT"], os.environ["SCCACHE_REGION"])

    def list(self, prefix: str) -> dict[str, Bucket.Object]:
        """Maps the key of every object under the prefix to the object."""
        result = self.run(["s3api", "list-objects-v2", "--bucket", self.name, "--prefix", prefix, "--output", "json"], f'the objects under "{prefix}"')
        listing = json.loads(result.stdout) if result.stdout.strip() else {}
        return {item["Key"]: Bucket.Object(item["LastModified"], item["Size"]) for item in listing.get("Contents", [])}

    def download(self, key: str, size: int, path: Path) -> None:
        # The CRT transfer client, which the configuration names, reads a part of the object again when its connection is reset or stops receiving.
        self.run(["s3", "cp", f"s3://{self.name}/{key}", str(path), "--only-show-errors"], f'the object "{key}" of {size} bytes')

    def create(self, path: Path, key: str) -> bool:
        """Stores the file under a key that the bucket does not hold, and tells whether it did, since the bucket refuses the write once another job stored the key first."""
        arguments = ["s3api", "put-object", "--bucket", self.name, "--key", key, "--body", str(path), "--if-none-match", "*"]
        result = self.run(arguments, f'the object "{key}" of {path.stat().st_size} bytes', "PreconditionFailed")
        return result.returncode == 0

    def run(self, arguments: list[str], subject: str, refusal: str | None = None) -> subprocess.CompletedProcess[str]:
        """Runs a command of the AWS CLI and fails with what it was about, how long it ran and the answer of the bucket, unless the bucket answered with the refusal that the caller expects."""
        command = ["aws", *arguments, "--endpoint-url", self.endpoint]
        start = time.monotonic()
        result = subprocess.run(command, env=self.environment, capture_output=True, text=True, check=False)
        seconds = time.monotonic() - start
        if result.returncode == 0 or (refusal is not None and refusal in result.stderr):
            return result
        raise Bucket.Error(f'The bucket "{self.name}" did not complete the command "aws {arguments[0]} {arguments[1]}" for {subject} after {seconds:.0f} seconds: {result.stderr.strip()}')
