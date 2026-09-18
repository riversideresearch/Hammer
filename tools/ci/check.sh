#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."

export CFLAGS="-std=c99 -pedantic -Wall -Wstrict-prototypes -Wwrite-strings -Wpointer-arith -Wcast-align -Werror"

case "${1:-}" in
    clang-format)
        find src examples -type f \( -name '*.c' -o -name '*.h' \) -print0 |
            xargs -0 -r clang-format-18 --dry-run --Werror
        ;;
    ruff)
        find . -type d \( -name build -o -name .git -o -name .ci-venv \) -prune -o \
            -type f \( -name '*.py' -o -name SConstruct -o -name SConscript \) -print0 |
            xargs -0 -r .ci-venv/bin/ruff check
        ;;
    scons-test)
        export CFLAGS="$CFLAGS -fsanitize=undefined"
        export LDFLAGS="-fsanitize=undefined"
        scons test
        scons bindings=all test
        ;;
    build-deb)
        dpkg-buildpackage -us -uc -b
        version=$(cat VERSION)
        architecture=$(dpkg --print-architecture)
        package_version=$(dpkg-parsechangelog -S Version)
        # Debian omits the epoch from package filenames.
        package_version=${package_version#*:}
        mkdir -p dist
        cp "../libhammer_${package_version}_${architecture}.deb" \
            "dist/libhammer_${version}_${architecture}.deb"
        ;;
    *) echo "Usage: $0 {clang-format|ruff|scons-test|build-deb}" >&2; exit 2 ;;
esac
