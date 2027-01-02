# Contributing to FlitzFS

FlitzFS is an experimental Windows 11 x64 compressed filesystem. Preserve
format compatibility, access boundaries, recovery and original data. The
owner controls release and publication.

## Report a bug or security issue

For an ordinary bug report, include the build or commit, Windows version,
exact action, expected result, observed result and a small reproducible input.
Preserve original data and remove private information from reports. Send
suspected vulnerabilities privately as described in [SECURITY.md](SECURITY.md).

## Set up development

Start with the [developer guide](docs/development/README.md) and the affected
canonical contract in the [reference index](docs/reference/README.md).
AI agents must follow [AGENTS.md](AGENTS.md) and the required skills.

Follow the [canonical checkout lifecycle](AGENTS.md#canonical-checkout-lifecycle)
for one primary checkout per Flitz repository and persistent host. Keep durable
Windows project work on E:, reuse an existing checkout, and prefer read-only
source access or isolated build/output directories. Do not automatically create
another clone or retire unique, dirty, ignored or active data. Disposable
hosted CI checkout is separate from persistent-host development.

## Prepare a contribution

Keep each change focused. Use the existing source and verification checks
appropriate to the actual behavior. Use disposable Windows guests for
driver, mount and recovery tests as required by the repository rules; do not
use valuable data or live physical drives. Treat ordinary file-backed checks,
native Windows tests and mounted durability as separate evidence.

For documentation, follow the [authoring conventions](docs/development/documentation.md).
Keep user-facing instructions separate from implementation details and
source-specific qualification records.

### Workflow changes

Record the workflow and check names, the trigger and its branch or path scope,
the runner and timeout, and what the check proves. Keep hosted placement
separate from check and artifact names that other jobs or branch rules may use.
Keep permissions read-only except for a documented job that needs write access,
and preserve the existing concurrency and checkout boundaries.

Use the [tracked workflow structure lint](.github/workflows/flitz-workflow-lint.yml)
for workflow YAML. It does not check shell or Python behavior.
The [tracked input inventory](.github/workflows/flitz-dependency-inventory.yml)
records dependency declarations; it is not a vulnerability scan or a product test.
An exact run and its scope matter more than a badge from a different revision.

For FlitzFS, report ordinary CPU, native Windows, and mounted or recovery
results as separate roles. Follow the repository's existing required checks.

## Review and publication

State what changed, the exact source and platform tested, and any unrun checks.
Keep local logs, generated binaries, credentials and private paths out of Git.
Follow the maintainer's [Git and publication rules](AGENTS.md); do not create
a public branch, pull request, package or release without applicable approval.
