# Internal CI with Bamboo

GitHub Actions and Bamboo run the same scripts in `tools/ci`:

| Check | Work |
| --- | --- |
| `clang-format` | Check C source and header formatting with clang-format 18. |
| `ruff` | Lint Python and SCons files with Ruff 0.14.6. |
| `scons-test` | Run C tests and all binding tests with undefined-behavior sanitizer flags. |
| `build-deb` | Build an unsigned Debian package and save it as an artifact. |

Both runners use Ubuntu 24.04. Bamboo uses a separate Docker container for each job.
The scripts install dependencies explicitly, including Go and Python development headers.
The plan does not deploy or publish a release.

## Bamboo configuration

1. Open the [HAM-BUILD plan](https://bamboo.riversideresearch.org/browse/HAM-BUILD) in the HAMMER project (`HAM`).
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
All four jobs must pass. The package artifact appears under `libhammer-deb`.

An active Docker agent can still be unavailable to HAM because of its project assignments.
If Bamboo reports zero eligible agents, ask an administrator to assign a Docker agent to HAM.

If the plan uses a CI feature branch for its first run, merge that branch before the switch to `main`.
Then set the default plan branch to `main` and scan the repository for Specs again.

If the internal network requires mirrors, configure the Docker registry, APT sources, and pip index for the agents.
The container must allow package installation as root. The GitHub runner uses passwordless `sudo` for the same installation script.

A Bamboo access token is only needed for API administration. The build scripts do not need that token.
Keep API tokens outside the repository and build logs.

See the [Atlassian Bamboo Specs reference](https://docs.atlassian.com/bamboo-specs-docs/11.0.7/specs.html) for repository permissions, Docker configuration, and triggers.

## Local checks

Run each check from an Ubuntu 24.04 checkout:

```bash
bash tools/ci/install-deps.sh clang-format
bash tools/ci/check.sh clang-format
```

Replace `clang-format` with `ruff`, `scons-test`, or `build-deb` for another check.
The installation script requires root or passwordless `sudo`.
Use separate, clean checkouts for test and package jobs to keep generated files isolated.
