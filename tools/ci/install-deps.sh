#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."

case "${1:-}" in
    clang-format) packages=(clang-format-18) ;;
    ruff) packages=(python3-venv ca-certificates) ;;
    scons-test)
        packages=(build-essential scons libglib2.0-dev pkg-config swig
                  default-jdk libgtest-dev python3-dev python3-setuptools golang-go)
        ;;
    build-deb)
        packages=(build-essential debhelper devscripts scons libglib2.0-dev pkg-config)
        ;;
    *) echo "Usage: $0 {clang-format|ruff|scons-test|build-deb}" >&2; exit 2 ;;
esac

privilege=()
if (( EUID != 0 )); then
    privilege=(sudo -n)
fi
"${privilege[@]}" apt-get update
"${privilege[@]}" env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${packages[@]}"

if [[ "$1" == ruff ]]; then
    python3 -m venv .ci-venv
    .ci-venv/bin/python -m pip install ruff==0.14.6
fi
