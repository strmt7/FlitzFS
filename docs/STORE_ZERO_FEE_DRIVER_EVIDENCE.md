# Zero-fee Windows driver evidence for Store planning

Evidence date: 2026-12-28 (UTC). This is a shared FlitzFS/FlitzRAM
development record, not a dependency decision, installer, legal opinion,
or Microsoft certification. The product constraint remains no required
upfront, recurring, signing, or driver-license fee.

## Observed publisher releases

Two publisher archives were inspected as inert data; no driver was loaded,
installed, linked, redistributed, or run.

| Publisher release | Archive bytes | Archive SHA-256 | Catalog |
|---|---:|---|---|
| [LTRData ImDisk 2.1.2](https://www.ltr-data.se/opencode.html/) | 861512 | `d42059314384992b5e7754a5734e66e7ad0ad7971f69a2b5aa106429b47c4a9c` | none in 32 archive members |
| [DavidXanatos ImDisk toolkit 3.0.3](https://github.com/DavidXanatos/ImDisk/releases/tag/v3.0.3) | 799789 | `ab309f8c5c810eae5aec874f070751835234199bcd194d84cdf572f553ccfb3f` | none in the decoded 62-member CAB |

The LTRData package identifies driver version 2.1.2 in its INF. The toolkit
release contains an INF identifying driver version 3.0.0, not 3.0.3.
Both include the same GPLv2 license text. A free publisher download and
the existence of source under that license do not by themselves establish
the terms of every component or the rights to combine it with and distribute
a proprietary Store application. Applicable third-party notices and
independently granted rights must be preserved.

## What was measured

| Release and architecture | SYS bytes | SYS SHA-256 | RFC 3161 UTC genTime |
|---|---:|---|---|
| LTRData 2.1.2 AMD64 | 54016 | `72873d35ee3a9d9ef1311bbb6fdefd2dfea47b4752a6f1904bbdc6dc51afd820` | 2026-05-09 19:03:54.426 |
| LTRData 2.1.2 ARM64 | 61184 | `a5938ae18a4d8af4a1b5de874ad7a425f41a98bcebd1caabd436a0fdbf1205a1` | 2026-05-09 19:03:55.951 |
| DavidXanatos 3.0.3 AMD64 | 58048 | `3cfc11f2fcad16785ffa3b134100c20111b2d51051b931993c13aedeec116d95` | 2026-06-15 09:29:01.465 |
| DavidXanatos 3.0.3 ARM64 | 64192 | `48ed9ff2924071fc64de651e272c1041bd8e04063c43603550ded7d945b2e1e8` | 2026-06-15 09:29:00.181 |

For all four SYS images, the Authenticode PE digest matched the signed
image data; the signed content digest and RSA/SHA-256 attribute signature
were verified mathematically with the enclosed certificate. The four
embedded timestamp CMS signatures likewise verified mathematically with
enclosed certificates; the SHA-256 timestamp message imprints matched
the corresponding signer signature bytes, and all four times fell within
the image signer's certificate validity interval.

The image signer was the same enclosed Microsoft Windows Hardware
Compatibility Publisher leaf for all four images (serial
`3300000074ff3d4a9e7c401e86000000000074`), with both EKU OIDs
`1.3.6.1.4.1.311.10.3.5` and `1.3.6.1.4.1.311.10.3.5.1`.
These are structural and mathematical observations, not an operating
system trust-chain, revocation, timestamp-authority trust, kernel-load,
HVCI, Smart App Control, or WHCP certification result.

## Store and architecture boundary

Microsoft's [driver-signature validation guidance](https://learn.microsoft.com/windows-hardware/drivers/dashboard/code-signing-validate)
distinguishes attestation from certification using the returned catalog
and its signing certificate's EKUs. The two measured packages had no
catalog; their embedded leaves both contain the attestation EKU. Neither
package therefore establishes the WHCP qualification required by the
Store's case-by-case driver review. See [Microsoft Store Policies 7.20,
§10.2.4](https://learn.microsoft.com/windows/apps/publish/store-policies)
and the separate software-dependency disclosure and acquisition rules.
The PE image-digest boundary follows Microsoft's
[PE format specification](https://learn.microsoft.com/en-us/windows/win32/debug/pe-format).

A local proxy-backed disk or RAM disk is not automatically a compressed
filesystem or an app-owned/system-wide transparent RAM compressor. The
LTRData publisher also describes limitations of its legacy volume model
on current Windows. These observations neither qualify the FlitzFS local
volume semantics nor qualify FlitzRAM system-wide memory behavior.

## Additional source-only durability gate

The current publisher source was separately checked at immutable
[LTRData revision 03d54d9, sys/iodisp.cpp](https://github.com/LTRData/ImDisk/blob/03d54d9ec5dcc97063ac5e8ce6267b0855d3fba1/sys/iodisp.cpp#L1947-L1964)
(Git blob `87179d6854e82b92d667b28139c7dc51654f99e4`) and
[DavidXanatos revision af28678, sys/iodisp.cpp](https://github.com/DavidXanatos/ImDisk/blob/af28678be99a5df5005d56096ebfcd4005df812d/sys/iodisp.cpp#L2041-L2058)
(Git blob `8952b9fdc97d794842ff6fe249a74af0f52319ca`).

In those inspected ordinary writable flush-dispatch paths, after the
device-removal and read-only checks, a proxy or VM-disk branch completes
the request successfully without forwarding it to the proxy. The
alternative lower-device and queued branches differ. A successful flush
request in that source branch therefore does not establish receipt or
durable commitment of backing bytes by a proxy. This is an immutable
source observation, not a source-to-binary join for the four measured
SYS images, and not an assertion about every SCSI or flush path.

Before a persistent FlitzFS backing route can advertise durable flush or
recovery, it must independently establish end-to-end propagation and
acknowledgment of the exact committed backing generation through the
supported driver and proxy path. Failed or unknown acknowledgment must
retain prior complete recovery authority, withhold clean-state publication
and reclamation, and stop further destructive transitions. Fault-recovery
and physical power-loss qualification remain separate. A volatile RAM disk
or app-owned RAM compressor does not establish persistent backing
durability. No driver has been adopted on this evidence.

## Decision and next gate

Keep both observed releases as non-adopted research candidates. Do not
ship or require them, procure a signing certificate, install a driver,
modify security settings, or submit the app on the strength of the
above evidence. A zero-fee retail driver route remains unqualified,
not disproven in general. Its next evidence must identify the exact
supported component and complete license/redistribution terms, obtain
verifiable WHCP and Windows trust evidence without incurring a fee,
then independently qualify the relevant product behavior on isolated
Windows x64 and ARM64 systems. Store package signing and app
certification remain separate gates.

## Windows 11 kernel driver policy (April 2026 onward)

Microsoft began rolling out tighter kernel-driver trust with the April 2026
Windows updates for Windows 11 24H2, 25H2 and 26H1, with enforcement in future
versions. Evaluation can permit a load that enforcement would block; the
current client transition criteria include 30 calendar days, 250 active hours,
three restarts and no disqualifying load. A successful load during evaluation,
an ordinary Authenticode signature or an attestation-signing claim alone is not
evidence of enforced compatibility. Require the exact existing driver artifact
and its Windows Hardware Compatibility Program (WHCP) certification/signature,
or explicit Microsoft policy allow-list evidence for that specific legacy
cross-signed artifact and supported OS. Store acceptance, commercial rights and
zero-fee distribution remain separate gates. Do not rely on disabling Secure
Boot, Smart App Control, memory integrity or driver policy, custom signer
exceptions, paid or sponsored signing, or any driver installation to bypass
the evidence requirement.

Primary sources, checked 2026-12-29:

- [Microsoft Support: The Windows Driver Policy](https://support.microsoft.com/en-us/windows/hardware/drivers/the-windows-driver-policy).
- [Microsoft Windows IT Pro Blog: Removing trust for the cross-signed driver program](https://techcommunity.microsoft.com/blog/windows-itpro-blog/advancing-windows-driver-security-removing-trust-for-the-cross-signed-driver-pro/4504818).
