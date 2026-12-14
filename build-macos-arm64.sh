#!/bin/bash
set -euo pipefail

repo_dir=$(cd "$(dirname "$0")" && pwd)
exec "$repo_dir/contrib/build-macos-daemon.sh" arm64
