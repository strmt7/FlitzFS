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

## Updated release and local-volume evidence (2026-12-29 UTC)

The [Microsoft December 21 Driver Quality update](https://techcommunity.microsoft.com/blog/winhec-online-blog/driver-quality-initiative-end-of-year-update/4584202)
confirms that 26H2 uses the 25H2 WHCP certification designation: an existing
25H2 certification remains usable, rather than requiring a new 26H2
certification. A legacy driver still loading while policy evaluation prevents
enforcement is not equivalent to certification. The gradual memory-integrity
rollout began October 28; the announced Windows baseline protections further
increase the importance of validating the exact driver with security enabled.
For new driver submissions targeting the 2027 Windows release, Microsoft
announced SPDX 3.0.1 SBOM requirements at RTM and a supported-WDK requirement
beginning June 2027. These future gates do not recertify earlier artifacts.
[Microsoft signing requirements](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/code-signing-reqs)
still require an associated EV certificate for WHCP submissions; the
[signing guidance](https://learn.microsoft.com/en-us/windows-hardware/drivers/dashboard/driver-signing-offerings)
distinguishes test attestation from Windows certification.

The [latest Dokany release](https://github.com/dokan-dev/dokany/releases/tag/v2.3.1.1000)
remains version 2.3.1.1000 (2025-09-28). Publisher metadata identifies its x64
MSI as 9269248 bytes, SHA-256
`69ff8cb37bfec3a75921c85ffd1c6370b50a9ec4ecef2cf3a009d488dcbf5465`.
The [immutable release source](https://github.com/dokan-dev/dokany/blob/f1d5de68ff459af94e309cfdd171e4b8ca2af4dd/README.md)
designates the driver, user DLL and installer LGPL; it describes signed
releases, not a verified exact WHCP certification. The newer 3.0 kernel
teardown corrections in [merged PR 1372](https://github.com/dokan-dev/dokany/pull/1372)
postdate this release. As of December 29, the [WHCP/HVCI release gate 1399](https://github.com/dokan-dev/dokany/issues/1399)
remains open, with x64 and ARM64 production signing readiness unfinished.
Preserve the existing technical prototype and native source evidence, but do
not adopt this release or infer that a later source fix is in its signed MSI.

The [ImDisk publisher](https://ltr-data.se/opencode.html/) now documents that
AWEAlloc and DevIoDrv are separate from its May 2026 2.1.2 package. This
matters for physical-memory RAM disks, but does not prohibit app-owned pageable
memory. The newer [lxl66566 ImDisk 3.0.4 release](https://github.com/lxl66566/ImDisk/releases/tag/v3.0.4)
(2026-09-07) has publisher asset metadata of 2060992 bytes, SHA-256
`95ee0ea7161118ebed457d72f2bf3331f97d1663d3b0f637b36e86bc769b9596`.
Its immutable [flush dispatch source](https://github.com/lxl66566/ImDisk/blob/355ef98632f2538eb275084fc3132d44cd74e3c5/sys/iodisp.cpp#L2179-L2195)
(Git blob `600991ecad97a9227ed79e1723aa3edf543c6656`) retains the immediate
successful proxy/VM-disk flush branch without a backing-proxy receipt.
This is source evidence only, not a source-to-binary, signature or runtime
join. Its fast paths do not establish persistent backing durability. The
separate [proxy protocol header](https://github.com/DavidXanatos/ImDisk/blob/af28678be99a5df5005d56096ebfcd4005df812d/inc/imdproxy.h)
contains a permissive notice; the driver also contains GPL and BSD material.
Preserve the applicable notices; a protocol grant does not license the entire
driver package or resolve Store eligibility. No newer archive was acquired.

An inbox alternative has a narrower boundary. Microsoft documents that
[AttachVirtualDisk](https://learn.microsoft.com/en-us/windows/win32/api/virtdisk/nf-virtdisk-attachvirtualdisk)
requires volume-management privilege and rejects compressed or EFS-encrypted
host volumes. Store MSIX apps cannot require elevation for their functionality
([MSIX preparation](https://learn.microsoft.com/en-us/windows/msix/desktop/desktop-to-uwp-prepare)).
An optional non-elevated CFAPI child directory on an independently managed,
already mounted NTFS VHDX could be investigated without app-owned attachment,
formatting, volume mutation or a third-party driver. A future controlled
read-only test would join the real mount GUID and held volume identity against
the independent host/vault, using the documented root-directory handle form of
[GetStorageDependencyInformation](https://learn.microsoft.com/en-us/windows/win32/api/virtdisk/nf-virtdisk-getstoragedependencyinformation).
Reject same-volume aliases, network shares, unsupported or ambiguous metadata,
and any need to elevate. This would test independent local-volume identity,
not prove a whole-volume custom filesystem, transparent custom block codec,
app-managed provisioning, write durability, or Store acceptance. CFAPI's
existing [sync-root contract](https://learn.microsoft.com/en-us/windows/win32/api/cfapi/nf-cfapi-cfregistersyncroot)
remains a directory-tree contract, not virtual disk creation. Traditional
[NTFS compression](https://learn.microsoft.com/en-us/windows/win32/api/winioctl/ni-winioctl-fsctl_set_compression)
is not a custom codec, and [WOF external providers](https://learn.microsoft.com/en-us/windows-hardware/drivers/ddi/ntifs/ns-ntifs-_wof_external_info)
are defined for WIM or compressed files, not arbitrary writable backends.

The current [Store policies](https://learn.microsoft.com/en-us/windows/apps/publish/store-policies)
require disclosure of non-integrated dependencies at the beginning of the
description and separate disclosure in certification notes for third-party
drivers or NT services. WHCP driver exceptions are evaluated case by case;
new acquisition of those driver/service add-ons is excluded. No driver is
adopted, distributed, installed, signed or paid for, and no Store submission,
security-policy change or independent volume test is authorized by this note.
