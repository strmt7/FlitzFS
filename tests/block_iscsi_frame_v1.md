# Standalone bounded iSCSI framing proof

This research fixture checks a small, fixed-ownership C++20 envelope receiver,
canonical emitter and CRC32C wire representation. It is not a storage provider,
SCSI command implementation, iSCSI target, login/authentication implementation,
network listener, mounted filesystem or product feature. It has no project,
SDK or third-party library dependency beyond the C++ standard library. The
published protocol constants and CRC examples are factual test inputs from
[RFC 7143](https://www.rfc-editor.org/rfc/rfc7143.html), including Appendix A.4.

## Reproduce the portable test

Run from the root of a clean checkout with a GCC-compatible C++20 toolchain.
The independently verified run used GCC 14 on Linux. All outputs below are
local temporary build artifacts, not project binaries or release artifacts.

```sh
out=$(mktemp -d)
c++ -std=c++20 -O0 -g0 -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror \
  -Isrc -MMD -MF "$out/frame.d" -c tests/test_block_iscsi_frame_v1.cpp \
  -o "$out/frame.o"
c++ "$out/frame.o" -o "$out/test-block-frame"
"$out/test-block-frame"
```

The AddressSanitizer and UndefinedBehaviorSanitizer cohort was separately
compiled and linked; reproduce with the same options and a toolchain providing
both sanitizers:

```sh
out=$(mktemp -d)
c++ -std=c++20 -O0 -g0 -fsanitize=address,undefined -fno-omit-frame-pointer \
  -Wall -Wextra -Wpedantic -Wconversion -Wshadow -Werror -Isrc \
  -MMD -MF "$out/frame.d" -c tests/test_block_iscsi_frame_v1.cpp -o "$out/frame.o"
c++ -fsanitize=address,undefined -fno-omit-frame-pointer "$out/frame.o" \
  -o "$out/test-block-frame"
ASAN_OPTIONS=detect_leaks=0:halt_on_error=1 UBSAN_OPTIONS=halt_on_error=1 \
  "$out/test-block-frame"
```

Both observed builds returned exit code 0 without diagnostics and the same
142-byte standard-output line:

```text
bounded iSCSI framing: RFC CRC=5; vectors=96; splits=2932; coalesced=2; wire controls=10; policy=9; header=21; digest=5; emit=8; truncated=63
```

The sanitizer cohort did not run LeakSanitizer. These are portable bounded
fixture results, not full RFC interoperability, transport security, actual
Windows or storage evidence. The test is deliberately not yet a registered
CMake/CTest or product build role; no external service or hardware is used.
