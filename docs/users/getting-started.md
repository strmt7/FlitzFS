# Getting started with FlitzFS

[Documentation](../README.md) · [Features](features.md) · [Troubleshooting](troubleshooting.md)

The experimental Windows 11 x64 application edits text in temporary volumes
and manages their attachment. Build it from source and use disposable files
for these exercises. The Explorer variant attaches a temporary folder.
[Build guide](../development/building.md) · [Release readiness](../RELEASE_READINESS.md)

## Experimental application workflow

1. Select **Create memory volume**.
2. Enter a new root-level filename and short text, then select **Save new file**.
3. Choose that file in the list and select **Read selected** to check its contents.
4. Select **Optimize** to run recompression on demand.
5. Select **Discard temporary volume**, then **Exit**.

Temporary content lives in application memory until you discard the volume or
the process ends. Keep original files elsewhere. The window close button can
hide a live volume in the tray. Use the discard and exit controls to finish
the exercise. [Current feature limits](features.md)

## Volume files in a qualified build

In an Explorer build with qualified persistent backing, use **New volume file...**
with an unused path or **Open volume file...** with an existing FlitzFS volume.
Select **Open in Explorer** once the volume is attached. To close, select
**Detach and retain** and then **Close volume file**. The backing is available
for a later open after the close completes.

For a shortcut or command-line launch, give the qualified helper
`--create-volume-file` or `--open-volume-file` followed by one absolute
path. Quote the path if it contains spaces.
[Qualified backing and attachment behavior](../WINDOWS_VOLUME_APP.md#persistent-volume-files)

For implementation and qualification details, see the
[application contract](../WINDOWS_VOLUME_APP.md).

## Third-party attribution

The experimental Explorer attachment uses [WinFsp - Windows File System Proxy, Copyright (C) Bill Zissimopoulos](https://github.com/winfsp/winfsp).
