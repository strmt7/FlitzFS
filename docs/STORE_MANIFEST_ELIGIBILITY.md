# Raw Store manifest eligibility evidence

This is an engineering control for the initial first-party Windows desktop
Store profile. It is not a package builder, native manifest-schema validator,
PE resource extractor, entitlement provider, or consumer privacy policy.
It does not sign, install, run, certify, submit, or release a product.

## Local authored controls

From the repository root, use the standard local Python test command:

```powershell
py -3 -B -m unittest tools.test_store_manifest_eligibility
```

The seven synthetic test methods use inert, authored XML and role claims.
They exercise a GUI-only and a GUI/CLI fixture, forbidden declarations,
explicit Win32 trust and identity, reserved device names, incomplete or paid
prerequisite claims, and malformed XML or identity. They do not use a supplier,
the Store, a package, or an executable.

## Exact release evidence required separately

The neutral `tools/store_manifest_eligibility.py` observation accepts a closed
expected identity profile and raw package XML bytes. The profile admits only
the initial reviewed desktop medium-integrity-level application convention,
with an optional exact CLI alias. A declared service, driver, elevated app,
custom installer, or unreviewed framework dependency does not pass this
profile. The policy is deliberately narrower than all technically possible
MSIX configurations.

For each declared executable, the caller must independently obtain and bind
the actual embedded manifest to the exact held final PE identity, resource
type, identifier, and extent. A source template or an unrelated XML file is not
proof of that relationship. The raw observer requires an explicit Win32
assembly identity and as-invoker/non-UIAccess trust declaration; the complete
native schema, actual resource extraction, process behavior, signature,
runtime dependency closure and redistribution rights remain unassessed.

The exact external prerequisite roster and each no-mandatory-fee/rights
evidence digest must come from an independently reviewed complete release
dependency inventory, not from inference or missing rows. The observer
checks claim shapes; it does not prove that the linked runtime, installer,
host, supplier or packaging prerequisites are fee-free or commercially
redistributable. The owner's separate Store-sales commission decision is
not a dependency-rights grant.

A successful raw observation always records that package readiness and Store
certification remain unassessed. Each product needs its own exact current
identity, actual native source/PE/package/runtime/linkage evidence, current
rights review, privacy readiness and independent acceptance before any
distribution decision. Common authored tests do not activate a product or
establish a premium SKU or customer entitlement.

## Microsoft primary references

- [Prepare desktop applications for MSIX](https://learn.microsoft.com/en-us/windows/msix/desktop/desktop-to-uwp-prepare)
- [App capability declarations](https://learn.microsoft.com/windows/apps/package-and-deploy/app-capability-declarations)
- [Package dependencies](https://learn.microsoft.com/en-us/uwp/schemas/appxpackage/uapmanifestschema/element-f-dependencies)
- [Win32 application manifests](https://learn.microsoft.com/en-us/windows/win32/sbscs/application-manifests)
- [Windows path naming rules](https://learn.microsoft.com/en-us/windows/win32/fileio/naming-a-file)
