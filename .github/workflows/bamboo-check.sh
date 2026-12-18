#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."

export CFLAGS="-std=c99 -pedantic -Wall -Wstrict-prototypes -Wwrite-strings -Wpointer-arith -Wcast-align -Werror"

case "${1:-}" in
    clang-format)
        find . -type d \( -name build -o -name .git -o -name .ci-venv \) -prune -o \
            -type f \( -name '*.c' -o -name '*.h' -o -name '*.cc' -o -name '*.cpp' -o -name '*.hpp' \) \
            -exec .ci-venv/bin/clang-format --dry-run --Werror {} +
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
    portable-core)
        # The audit uses rg inside an if statement, which can mask a missing tool.
        command -v rg >/dev/null
        .ci-venv/bin/scons platform=portable --no-tests testportable
        sh tools/portability-audit.sh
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
    *) echo "Usage: $0 {clang-format|ruff|scons-test|build-deb|portable-core}" >&2; exit 2 ;;
esac
