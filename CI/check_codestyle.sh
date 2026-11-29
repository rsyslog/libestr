#!/bin/bash
set -euo pipefail

srcdir=$(CDPATH= cd -- "$(dirname -- "$0")/.." && pwd)
style_tmp=$(mktemp -d)
trap 'rm -rf -- "$style_tmp"' EXIT

git clone https://github.com/rsyslog/codestyle "$style_tmp/codestyle"
"${CC:-gcc}" --std=c99 "$style_tmp/codestyle/stylecheck.c" -o "$style_tmp/stylecheck"
find "$srcdir" -name '*.[ch]' -exec "$style_tmp/stylecheck" '{}' +
