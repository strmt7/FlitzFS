# FlitzFS documentation

FlitzFS is an experimental Windows filesystem focused on lossless compression,
AMD GPU acceleration and independent CPU operation. Choose the guide for your task.

## Get started

- [Experimental application](users/getting-started.md): current requirements and the temporary-volume workflow.
- [Features and limitations](users/features.md): what exists and what is still being developed.
- [Troubleshooting](users/troubleshooting.md): application, compression and GPU questions.

## Readiness and evidence

- [Readiness and validation](validation/README.md): release status, performance claims and qualification boundaries.
- [Release readiness](RELEASE_READINESS.md): current product gaps.
- [Whole architecture and release distance](architecture/WHOLE_ARCHITECTURE_REVIEW_2026-12-03.md)
- [Dependency guide](DEPENDENCY_AUDIT.md): dependencies, provenance and licensing.

## Development

Start with the [developer guide](development/README.md).
The [current overview](REPOSITORY_OVERVIEW.md) and
[detailed implementation plan](IMPLEMENTATION_PLAN.md) describe the development
state and remaining work.
The [sealed memory integration](WINFSP_READONLY_MEMORY.md) covers the first
read-only WinFsp path and how it is qualified.
The [reference index](reference/README.md) links all existing component contracts.
The [research index](research/README.md) distinguishes design investigations from
implemented behavior.

[Documentation conventions](development/documentation.md) define where guidance,
specifications, plans and evidence belong. Existing technical document paths
remain valid.

## Third-party attribution

The experimental Explorer attachment uses [WinFsp - Windows File System Proxy, Copyright (C) Bill Zissimopoulos](https://github.com/winfsp/winfsp).

## Shared Microsoft Store engineering gates

- [Store entitlement readiness](STORE_ENTITLEMENT_READINESS.md): shared acceptance
  plan for future Store licensing and proposed premium-work controls.
- [Store privacy and data handling](STORE_PRIVACY_READINESS.md): shared
  engineering requirements for product data and release review.

These are engineering requirements, not a Store listing, customer licence,
privacy-compliance claim or release authorization.
