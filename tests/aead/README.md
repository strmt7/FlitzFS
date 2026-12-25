# Optional authenticated-envelope structural preflight controls

This original shared research-only parser is a bounded structural
preflight, not an authenticated or shipping container format. A fixed
96-byte header, independently admitted expected context, bounded logical
and ciphertext extents, 96-bit nonce and full 128-bit tag are represented
only as untrusted borrowed views. Nonce, ciphertext and tag mutations can
pass structural admission; no cryptographic operation or authentication
is performed. A separate approved provider and producer/key/nonce policy
must verify the full tag before any trusted data is accepted.

The same authored source and synthetic correctness fixture are used in
FlitzZip, FlitzFS and FlitzRAM without changing any existing archive,
filesystem, RAM representation, default operation or product dependency.
No external supplier implementation, Store payment or account operation,
user data, installed product, package or release is designated.

Use a qualified compiler and CMake in a fresh out-of-source build:

```text
cmake -S tests/aead -B build/aead-preflight-controls
cmake --build build/aead-preflight-controls --config Release
ctest --test-dir build/aead-preflight-controls -C Release --output-on-failure
```

The test contains eight authored structural positives, including three
deliberately unauthenticated mutations, and 224 structural refusals. Its
result qualifies this bounded structural control only. The optional
stock Windows CNG known-answer witness is separate.
