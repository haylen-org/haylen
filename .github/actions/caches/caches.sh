#!/usr/bin/env bash
# Restores and saves the caches of a job in the bucket of the compiler cache, as Zstandard archives of tar named after their keys, which begin with the prefix of their layer.
# The command `restore <key> <save> <path>...` extracts the archive of the key when the bucket holds it, through a file of the temporary folder of the runner. The value <save> is `downloaded` for what the job saves only where it downloaded it itself, and `missing` when the job saves the cache that the bucket lacks, which goes into the list that `save` uploads once the job succeeded, and `never` otherwise.
set -euo pipefail

# The configuration next to the script makes `aws s3 cp` read a part of an object again when its connection is reset or stops receiving.
AWS_CONFIG_FILE="$(dirname "${BASH_SOURCE[0]}")/aws-cli.config"
export AWS_CONFIG_FILE
export AWS_DEFAULT_REGION="$SCCACHE_REGION"
# The S3 API of R2 checks the checksums that a request asks for, and the AWS CLI asks for them only where the API requires them.
export AWS_REQUEST_CHECKSUM_CALCULATION=when_required
export AWS_RESPONSE_CHECKSUM_VALIDATION=when_required

list="$RUNNER_TEMP/haylen-caches-to-save"

object() {
  echo "$1.tar.zst"
}

restore() {
  local key=$1 save=$2
  shift 2
  local start=$SECONDS answer
  if answer=$(aws s3api head-object --bucket "$SCCACHE_BUCKET" --key "$(object "$key")" --query ContentLength --output text --endpoint-url "$SCCACHE_ENDPOINT" 2>&1); then
    local size=$answer download="$RUNNER_TEMP/haylen-cache.tar.zst" archive="$RUNNER_TEMP/haylen-cache.tar"
    if ! answer=$(aws s3 cp "s3://$SCCACHE_BUCKET/$(object "$key")" "$download" --endpoint-url "$SCCACHE_ENDPOINT" --only-show-errors 2>&1); then
      echo "::error::The bucket \"$SCCACHE_BUCKET\" did not complete the command \"aws s3 cp\" for the cache \"$key\" of $size bytes after $((SECONDS - start)) seconds: $answer"
      exit 1
    fi
    # The tar of macOS stops reading at the end marker of an archive, before the padding that follows it, so a pipe from zstd into tar could close while zstd still writes. So zstd decompresses into a file, which tar reads.
    zstd -d -q -f --rm "$download" -o "$archive"
    tar -xf - < "$archive"
    rm "$archive"
    echo "Restored the cache \"$key\" of $size bytes in $((SECONDS - start)) seconds."
    return
  fi

  # Only a missing object is a miss, and any other answer of the bucket, such as a refused token, stops the job.
  if [[ "$answer" != *"(404)"* ]]; then
    echo "::error::The bucket \"$SCCACHE_BUCKET\" did not complete the command \"aws s3api head-object\" for the cache \"$key\" after $((SECONDS - start)) seconds: $answer"
    exit 1
  fi
  echo "The bucket holds no cache \"$key\" yet."
  if [ "$save" = "missing" ] || [ "$save" = "downloaded" ]; then
    echo "$save $key $*" >> "$list"
  fi
}

save() {
  if [ ! -f "$list" ]; then
    echo "The job has no cache to save."
    return
  fi

  # Windows extracts no symbolic link whose target comes later in the archive, so its archives hold the files that the links name.
  local links=""
  if [ "$RUNNER_OS" = "Windows" ]; then
    links="--dereference"
  fi

  local archive="$RUNNER_TEMP/haylen-cache.tar.zst"
  while read -r save key paths; do
    local start=$SECONDS answer pattern file patterns files=()
    # The paths may be patterns, such as `.tools/haylen-shaderc-*`, and a pattern that matches nothing stops the job, as a path that does not exist does.
    read -r -a patterns <<< "$paths"
    for pattern in "${patterns[@]}"; do
      local count=${#files[@]}
      while IFS= read -r file; do
        files+=("$file")
      done < <(compgen -G "$pattern")
      if [ "${#files[@]}" -eq "$count" ]; then
        if [ "$save" = "downloaded" ]; then
          echo "The job did not download what the cache \"$key\" holds, so another job saves it."
          continue 2
        fi

        echo "::error::The cache \"$key\" names the path \"$pattern\", which matches no file of the job."
        exit 1
      fi
    done
    tar ${links:+"$links"} -cf - "${files[@]}" | zstd -q -T0 -3 -f -o "$archive"
    # The bucket only creates a key that it does not hold, so a save never replaces the copy that another job stored first.
    if answer=$(aws s3api put-object --bucket "$SCCACHE_BUCKET" --key "$(object "$key")" --body "$archive" --if-none-match "*" --endpoint-url "$SCCACHE_ENDPOINT" 2>&1); then
      echo "Saved the cache \"$key\" in $((SECONDS - start)) seconds."
    elif [[ "$answer" == *"PreconditionFailed"* ]]; then
      echo "Another job saved the cache \"$key\" first, so the bucket keeps that copy."
    else
      echo "::error::The bucket \"$SCCACHE_BUCKET\" did not complete the command \"aws s3api put-object\" for the cache \"$key\" of $(wc -c < "$archive" | tr -d ' ') bytes after $((SECONDS - start)) seconds: $answer"
      exit 1
    fi
    rm "$archive"
  done < "$list"
}

"$@"
