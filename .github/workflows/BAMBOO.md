# Internal CI with Bamboo

Bamboo runs `bamboo-install-deps.sh` and `bamboo-check.sh` from `.github/workflows`.
The GitHub workflow, `pipeline.yml`, is in the same directory.
These scripts match the Linux checks in `.github/workflows/pipeline.yml`:

| Check | Work |
| --- | --- |
| `clang-format` | Check C and C++ source and header formatting with clang-format 23.1.5. |
| `ruff` | Lint Python and SCons files with Ruff 0.14.6. |
| `scons-test` | Run C tests and all binding tests with undefined-behavior sanitizer flags. |
| `build-deb` | Build an unsigned Debian package and save it as an artifact. |
| `portable-core` | Build and test the portable core, then run the portability audit. |

Bamboo uses a separate Ubuntu 24.04 Docker container for each job. GitHub uses `ubuntu-latest`.
The scripts install dependencies explicitly, including Go and Python development headers.
The plan does not deploy or publish a release.

Bamboo installs Python tools in `.ci-venv` because the Ubuntu container restricts system-wide pip installation.
The formatting and lint checks exclude this directory, the Git directory, and build directories.
Bamboo saves Debian packages in `dist/` for artifact collection.
The GitHub workflow remains unchanged.

The GitHub workflow also has native macOS and Windows jobs.
The Bamboo plan does not include those jobs because its current agent uses Linux containers.
Each branch that Bamboo builds must contain both Bamboo scripts in `.github/workflows`.
The Specs entry point remains at `bamboo-specs/bamboo.yaml`, where Bamboo discovers it.

## Bamboo configuration

1. Open the [HAM-BUILD plan](https://bamboo.riversideresearch.org/browse/HAM-BUILD).
2. Use the existing project repository named `hammer`.
3. Enable repository-stored Bamboo Specs for that repository.
4. Grant that repository permission to manage the target project or plan.
5. Assign a Linux agent with Docker to the HAM project.
6. Give the agent access to `ubuntu:24.04`, Ubuntu package repositories, and PyPI.
7. Push these files to the internal repository branch that Bamboo scans for Specs.
8. Scan the repository for Specs and run the plan.

The plan key is `HAM-BUILD`. The project repository supplies the checkout credentials.
Bamboo uses `hammer` as the default checkout repository.
The plan creates branches for pull requests. This requires a repository type that supports Bamboo pull request detection.
Bamboo uses Bitbucket Server repository events to trigger builds.
All five jobs must pass. The package artifact appears under `libhammer-deb`.

An active Docker agent can still be unavailable to HAM because of its project assignments.
If Bamboo reports zero eligible agents, ask an administrator to assign a Docker agent to HAM.

If the plan uses a CI feature branch for its first run, merge that branch before the switch to `main`.
Then set the default plan branch to `main` and scan the repository for Specs again.

If the internal network requires mirrors, configure the Docker registry, APT sources, and pip index for the agents.
The container must allow package installation as root. The GitHub runner uses passwordless `sudo` for package installation.

A Bamboo access token is only needed for API administration. The build scripts do not need that token.
Keep API tokens outside the repository and build logs.

See the [Atlassian Bamboo Specs reference](https://docs.atlassian.com/bamboo-specs-docs/11.0.7/specs.html) for repository permissions, Docker configuration, and triggers.

## Local checks

Run each check from an Ubuntu 24.04 checkout:

```bash
bash .github/workflows/bamboo-install-deps.sh clang-format
bash .github/workflows/bamboo-check.sh clang-format
```

Replace `clang-format` with `ruff`, `scons-test`, `build-deb`, or `portable-core` for another check.
The installation script requires root or passwordless `sudo`.
Use separate, clean checkouts for test and package jobs to keep generated files isolated.
