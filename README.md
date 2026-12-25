<p align="left">
  <picture>
    <source media="(prefers-color-scheme: dark)" srcset="docs/brand/flitzfs-cover-dark.svg">
    <img src="docs/brand/flitzfs-cover-light.svg" alt="FlitzFS logo" width="760">
  </picture>
</p>

<!-- BEGIN FLITZ BADGES -->
[![License: AGPL-3.0 root license; see licensing scope](https://img.shields.io/static/v1?label=License&message=AGPL-3.0&color=orange&style=flat)](LICENSING.md)
[![Windows checks](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzFS/ci.yml?branch=main&event=push&label=Windows%20checks&style=flat)](https://github.com/strmt7/FlitzFS/actions/workflows/ci.yml)
[![Code scanning](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzFS/flitz-codeql-source.yml?branch=main&event=workflow_dispatch&label=Code%20scanning&style=flat)](https://github.com/strmt7/FlitzFS/actions/workflows/flitz-codeql-source.yml)
[![Lint](https://img.shields.io/github/actions/workflow/status/strmt7/FlitzFS/flitz-workflow-lint.yml?branch=main&event=push&label=Lint&style=flat)](https://github.com/strmt7/FlitzFS/actions/workflows/flitz-workflow-lint.yml)
[![Commits](https://img.shields.io/github/commit-activity/m/strmt7/FlitzFS?label=Commits&style=flat)](https://github.com/strmt7/FlitzFS/commits/main)
<!-- END FLITZ BADGES -->

[README](README.md) · [License](LICENSING.md) · [Contributing](CONTRIBUTING.md) · [Security](SECURITY.md) · [Documentation](docs/README.md)

Workflow badges show the latest matching run on `main`, not coverage of every commit. Workflow lint runs on pushes to `main`, weekly, and on demand. Code scanning is on demand and remains subject to its existing license eligibility gate.

# FlitzFS

An experimental compressed filesystem for **Windows 11 x64**, designed for AMD
HIP acceleration, CPU fallback and automatic background optimization.

FlitzFS aims to combine fast everyday file access with strong lossless
compression, while keeping a familiar file-and-folder view in Windows. The
project includes an experimental Windows helper and taskbar tray.

**Under development.** FlitzFS is not ready for everyday use or valuable data.
Automatic GPU operation, collective background compression and self-learning
remain unfinished. See [project readiness](docs/RELEASE_READINESS.md) for the
current scope and limitations.

## What it does

Experimental builds provide:

- A Windows application for creating a temporary test volume and working with text files.
- Lossless compressed storage, snapshots and independent CPU recovery tools.
- Explicit recompression and experimental AMD GPU compression paths.

The complete Explorer integration and physical-disk management workflows are
still being developed. See [features and limitations](docs/users/features.md).

## Compression and background optimization

The intended workflow uses fast compression when files are written, then
analyzes related files together to find smaller representations in the
background. The priority is minimum total stored size with practical file access.

This collective, self-adjusting behavior is still under development. See the
[feature overview](docs/users/features.md#compression-and-optimization).

## Get FlitzFS

There is currently no public release or supported installer. The intended
end-user distribution is a free Microsoft Store application with optional
premium features purchased through the Store. Filesystem integration, Store
package and premium entitlement are not yet qualified.

The [source repository](https://github.com/strmt7/FlitzFS) is available for
development. Build instructions are in the [developer guide](docs/development/README.md).

## Requirements

FlitzFS targets **Windows 11 x64**. AMD HIP acceleration requires compatible
hardware and runtime support; CPU access must remain available independently
of the GPU.

See [getting started](docs/users/getting-started.md) for the current experimental
application and its limitations.

## Quick start

Start with the [experimental application guide](docs/users/getting-started.md)
for the available create, save, read, optimize and discard workflow.

A supported installation and Explorer workflow will be documented when ready.

## Documentation

Start with the [documentation index](docs/README.md).

| Task | Guide |
| --- | --- |
| Try the experimental application | [Getting started](docs/users/getting-started.md) |
| Understand available and planned features | [Features and limitations](docs/users/features.md) |
| Recover a file from a saved volume | [CPU volume recovery](docs/users/troubleshooting.md#recover-a-file-from-a-saved-volume) |
| Resolve a problem | [Troubleshooting](docs/users/troubleshooting.md) |
| Check readiness and performance claims | [Readiness and validation](docs/validation/README.md) |

## Development and contributing

Report problems with the exact action, expected result, observed result and a
small reproducible example through [GitHub Issues](https://github.com/strmt7/FlitzFS/issues).

See [CONTRIBUTING.md](CONTRIBUTING.md), the
[developer guide](docs/development/README.md) and [AGENTS.md](AGENTS.md) for
contributor and AI-agent instructions.

## License

See [Licensing](LICENSING.md) for the noncommercial source grant and its
exact scope. The [AGPL-3.0 license text](LICENSE) is retained for material
and builds to which it applies. Dependencies retain their own licenses and
notices; see the [dependency guide](docs/DEPENDENCY_AUDIT.md).

The experimental Explorer attachment uses [WinFsp - Windows File System Proxy, Copyright (C) Bill Zissimopoulos](https://github.com/winfsp/winfsp).
[WinFsp 2.2 license](third_party/winfsp-license.txt).
