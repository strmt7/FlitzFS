# Native primary input witness (development only)

This offline reader is bound to the reviewed FlitzFS commit
`59c97b8589ed51b8d9bcdf46574daa75e23c0988` and expected tree
`2cf05e51abcb71900419ba1b8e3f99332b89b87d`. It can check recorded compiler
input evidence from an independently verified checkout of that baseline.
The copy of this tool itself belongs outside the observed checkout.
A newer checkout, even one containing the same 58 primary files, is not
evidence for the reviewed revision. Establish the exact revision and tree
before running the reader. Do not copy untrusted logs into this tool.

On Windows, with independently verified Python and an isolated, retired
Windows build:

```powershell
python -I -B tools/dev/inspect_native_primary_inputs.py --source <verified-detached-baseline> --build <owned-retired-build>
```

The expected profile is native x64 MSVC Release, CMake 4.5.2 with a
`codemodel-v2` File API query, driver-free CLI and volume application **core** (static libraries for this build profile).
It includes 58 exact primary inputs across six targets. The GUI target,
WinFsp/Explorer, installed AMD, optional Zstd/LZ4 and SIMD/MASM are outside
this one profile. Provide the original cache, exactly one reply index,
C and C++ compiler descriptors, and each target's fresh
`CL.command.1.tlog`. The reader compares source bytes, expected and configured
target closure, and tracked primary units. It is not a build runner or a
complete compilation-command or header audit.

A matching record is not proof of compiler process identity or retirement,
full checkout provenance, runtime dependency closure, CodeQL coverage or
release eligibility. Bind those independently. The reader launches no Git,
build, scanner, workflow or network process. Private source bytes, paths and
command lines stay in the local inputs. An unqualified record is reported as
held, never as zero findings. Existing CI and scanner policies are unchanged.

For the reproducible POSIX fixture, provide a verified, read-only snapshot of
the same reviewed source and a separate empty owned scratch parent:

```sh
python3 -IB tools/dev/test_native_primary_inputs.py --source-fixture /verified/baseline --scratch-parent /owned/scratch
```

The test driver checks its exact adjacent verifier, then uses 59 real Git blob
bodies (58 primary inputs plus CMakeLists.txt) with **synthetic** File API and
MSVC records. It creates and retires only its owned temporary fixture directory
under the chosen scratch parent. These tests run no Windows compiler or
scanner and do not supply a working build receipt. No new binaries or customer runtime package inputs are added. Source archives
may include tracked development files. No license, permission, workflow, or
provider setting changes accompany this proposed development-only tool.
