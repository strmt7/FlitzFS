# Security Policy

## Supported revisions

FlitzFS is experimental. Security fixes target the current `main` branch.
See [release readiness](docs/RELEASE_READINESS.md) for what has actually been
qualified; development checks do not imply release support.

## Report privately

Report potentially exploitable flaws privately through [GitHub private vulnerability reporting](https://github.com/strmt7/FlitzFS/security/advisories/new). Do not put vulnerability details, credentials, private paths or user data in public issues, discussions or pull requests.

Include the affected commit or build, relevant platform and configuration, observed impact, and a small non-sensitive reproducible example when safe. Keep original data intact. Coordinate public disclosure with the maintainer after review.

## Security scope

- Untrusted filesystem image and container metadata, offsets, extents and
  decoder bounds; snapshots, recovery and data integrity.
- File inspection, writes, replacement and ownership: read-only paths must
  not modify source data, and conflicting writers must not be admitted.
- Driver, mount and Windows path boundaries, including privilege and
  reparse handling. Ordinary file-backed tests do not establish mount,
  crash-recovery or power-loss durability.
- Build and package inputs, third-party codecs, CI and credentials.

See the [component reference](docs/reference/README.md) for the applicable
contracts. Test only with authorized, disposable data and environments.

## Verification and release policy

Fix the affected boundary and retain independent positive and rejection
controls. Record exact source, toolchain and platform, and distinguish
portable or file-backed evidence from actual Windows and mounted evidence.
Use the applicable [repository verification rules](AGENTS.md) for any
development or release change; a missing or unrun check is not a pass.
A [dependency input inventory](docs/OSV-RELEASE-COVERAGE.md) is not a
vulnerability scan, and no development check authorizes a release.
