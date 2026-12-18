#!/usr/bin/env bash
set -euo pipefail

cd "$(dirname "${BASH_SOURCE[0]}")/../.."

case "${1:-}" in
    clang-format|ruff) packages=(python3-venv ca-certificates) ;;
    scons-test)
        packages=(build-essential scons libglib2.0-dev pkg-config swig
                  default-jdk libgtest-dev python3-dev python3-setuptools golang-go)
        ;;
    build-deb)
        packages=(build-essential debhelper devscripts scons libglib2.0-dev pkg-config)
        ;;
    portable-core) packages=(build-essential python3-venv ca-certificates ripgrep) ;;
    *) echo "Usage: $0 {clang-format|ruff|scons-test|build-deb|portable-core}" >&2; exit 2 ;;
esac

privilege=()
if (( EUID != 0 )); then
    privilege=(sudo -n)
fi
"${privilege[@]}" apt-get update
"${privilege[@]}" env DEBIAN_FRONTEND=noninteractive apt-get install -y --no-install-recommends "${packages[@]}"

case "$1" in
    clang-format|ruff|portable-core)
        python3 -m venv .ci-venv
        case "$1" in
            clang-format)
                .ci-venv/bin/python -m pip install clang-format==23.1.5
                .ci-venv/bin/clang-format --version
                ;;
            ruff) .ci-venv/bin/python -m pip install ruff==0.14.6 ;;
            portable-core) .ci-venv/bin/python -m pip install scons ;;
        esac
        ;;
esac
