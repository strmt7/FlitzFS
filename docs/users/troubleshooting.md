# Troubleshooting

[Documentation](../README.md) · [Getting started](getting-started.md)

## There is no installer or Explorer drive

There is no public release or supported installation yet. The experimental
application works with its own temporary test volume. Full Explorer integration
and physical-volume setup are still in development.

## The GPU is available, but ordinary operations use CPU

Automatic GPU routing is unfinished. Experimental GPU compression results do
not mean the current application sends ordinary file operations to the GPU.
Changing drivers is not a remedy for an unimplemented application feature.

## Optimize does not run automatically

Optimize is currently an explicit experimental operation. Automatic grouping,
learning and background maintenance are planned features.

## Closing the window did not exit

The application can hide to its tray icon while retaining its temporary volume.
Use the application's discard and exit controls. Forced termination loses
temporary volume contents.

## A save, allocation or compression operation is refused

Keep the error text and the exact action that led to it. Do not treat a refusal
as successful storage or delete an original file. Experimental capacity and
resource limits may prevent an operation.

## Recover a file from a saved volume

Detach the volume or exit the app before reading the saved file with the
`flitzfs` CPU diagnostics. Verify the volume, find the file's path and
choose a new destination.

```sh
flitzfs volume-verify "saved volume.flitzfs"
flitzfs volume-list "saved volume.flitzfs" "docs"
flitzfs volume-extract "saved volume.flitzfs" "docs/report.pdf" "recovered-report.pdf"
```

The destination must be a new file. Verification can report degraded
protection when the volume is readable through a surviving copy.
When the full-image check reports damage elsewhere and you know the
file's path, select file-scoped recovery explicitly.

```sh
flitzfs volume-salvage "saved volume.flitzfs" "docs/report.pdf" "salvaged-report.pdf"
```

The command checks the requested path and all data needed for that file.
If it reports failure and retained output, keep the original volume and
treat the output as incomplete. To recover a known range beyond the
damaged extent, add `--range OFFSET LENGTH` and use a new name. Both
values are in bytes and the offset starts at zero.
[Volume recovery commands](../PERSISTENT_VOLUME_FILE.md#recover-files-with-the-cpu-diagnostics)

## Report a problem

Use [GitHub Issues](https://github.com/strmt7/FlitzFS/issues) with:

- The build identifier and Windows version.
- The action, expected result and observed result.
- The complete error message and a small reproducible example.

Remove personal data and credentials from reports. Developers should follow
the [developer guide](../development/README.md) for controlled reproduction;
do not improvise driver or volume changes to investigate a failure.

## Third-party attribution

The experimental Explorer attachment uses [WinFsp - Windows File System Proxy, Copyright (C) Bill Zissimopoulos](https://github.com/winfsp/winfsp).
