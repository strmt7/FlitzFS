"""Original synthetic Store manifest eligibility controls; no real package or PE."""

import copy
import unittest

from tools import store_manifest_eligibility as guard

PROFILE = {
    "name": "Flitz.Synthetic", "publisher": "CN=Flitz Synthetic Fixture", "version": "1.0.0.0",
    "arch": "x64", "min_version": "10.0.26100.0", "max_version": "10.0.28000.0",
    "app_id": "Synthetic", "exe": r"bin\fixture.exe", "cli": r"bin\fixture-cli.exe",
}
PACKAGE = (r'''<?xml version="1.0" encoding="utf-8"?>
<Package xmlns="http://schemas.microsoft.com/appx/manifest/foundation/windows10"
 xmlns:uap="http://schemas.microsoft.com/appx/manifest/uap/windows10"
 xmlns:uap3="http://schemas.microsoft.com/appx/manifest/uap/windows10/3"
 xmlns:uap10="http://schemas.microsoft.com/appx/manifest/uap/windows10/10"
 xmlns:desktop="http://schemas.microsoft.com/appx/manifest/desktop/windows10"
 xmlns:rescap="http://schemas.microsoft.com/appx/manifest/foundation/windows10/restrictedcapabilities"
 IgnorableNamespaces="uap uap3 uap10 desktop rescap">
 <Identity Name="Flitz.Synthetic" Publisher="CN=Flitz Synthetic Fixture" Version="1.0.0.0" ProcessorArchitecture="x64"/>
 <Properties><DisplayName>Fixture</DisplayName><PublisherDisplayName>Fixture</PublisherDisplayName>
 <Description>Authored fixture</Description><Logo>resources\brand\msix\StoreLogo.png</Logo></Properties>
 <Resources><Resource Language="en-us"/></Resources>
 <Dependencies><TargetDeviceFamily Name="Windows.Desktop" MinVersion="10.0.26100.0"'''
           r''' MaxVersionTested="10.0.28000.0"/></Dependencies>
 <Capabilities><rescap:Capability Name="runFullTrust"/></Capabilities>
 <Applications><Application Id="Synthetic" Executable="bin\fixture.exe"'''
           r''' uap10:RuntimeBehavior="packagedClassicApp" uap10:TrustLevel="mediumIL">
 <uap:VisualElements DisplayName="Fixture" Description="Fixture" BackgroundColor="transparent"
 Square150x150Logo="resources\brand\msix\Square150x150Logo.png"'''
           r''' Square44x44Logo="resources\brand\msix\Square44x44Logo.png"/>
 <Extensions><uap3:Extension Category="windows.appExecutionAlias" Executable="bin\fixture-cli.exe"'''
           r''' EntryPoint="Windows.FullTrustApplication">
 <uap3:AppExecutionAlias><desktop:ExecutionAlias Alias="fixture-cli.exe"/></uap3:AppExecutionAlias>
 </uap3:Extension></Extensions></Application></Applications>
</Package>''').encode("ascii")
WIN32 = b'''<assembly xmlns="urn:schemas-microsoft-com:asm.v1" manifestVersion="1.0">
<assemblyIdentity type="win32" name="Flitz.Synthetic.Fixture" version="1.0.0.0" processorArchitecture="amd64"/>
<trustInfo xmlns="urn:schemas-microsoft-com:asm.v3"><security><requestedPrivileges>
<requestedExecutionLevel level="asInvoker" uiAccess="false"/>
</requestedPrivileges></security></trustInfo></assembly>'''
ROLES = ("host-runtime",)
CLAIMS = {"host-runtime": {"mandatory_fee": False, "rights_evidence_sha256": "a" * 64}}


class StoreManifestEligibilityTests(unittest.TestCase):
    def observe(self, raw=PACKAGE, profile=None, executable=None, claims=None, roles=ROLES):
        profile = PROFILE if profile is None else profile
        executable = {profile["exe"]: WIN32, profile["cli"]: WIN32} if executable is None else executable
        claims = CLAIMS if claims is None else claims
        return guard.observe(raw, profile, executable, roles, claims)

    def test_exact_closed_medium_il_fixture(self):
        result = self.observe()
        self.assertEqual(result["declared_package_dependencies"], 0)
        self.assertEqual(len(result["executable_manifest_sha256"]), 2)
        self.assertEqual(result["external_prerequisite_claim_count"], 1)
        self.assertEqual(result["complete_runtime_and_redistribution_rights"], "UNASSESSED")
        self.assertFalse(result["package_ready"])

    def test_exact_gui_only_fixture(self):
        profile = dict(PROFILE, cli=None)
        raw = PACKAGE.replace(b' xmlns:uap3="http://schemas.microsoft.com/appx/manifest/uap/windows10/3"\n', b"")
        raw = raw.replace(b' xmlns:desktop="http://schemas.microsoft.com/appx/manifest/desktop/windows10"\n', b"")
        raw = raw.replace(
            b'IgnorableNamespaces="uap uap3 uap10 desktop rescap"', b'IgnorableNamespaces="uap uap10 rescap"'
        )
        start = raw.index(b"<Extensions>")
        end = raw.index(b"</Extensions>", start) + len(b"</Extensions>")
        raw = raw[:start] + raw[end:]
        result = self.observe(raw, profile, executable={profile["exe"]: WIN32})
        self.assertEqual(len(result["executable_manifest_sha256"]), 1)
        self.assertFalse(result["package_ready"])

    def test_manifest_declared_driver_service_elevation_and_dependencies_hold(self):
        for old, new in (
            (b"</Dependencies>", b'<PackageDependency Name="Unreviewed" MinVersion="1.0.0.0"/></Dependencies>'),
            (b"</Capabilities>", b'<rescap:Capability Name="allowElevation"/></Capabilities>'),
            (b'Name="runFullTrust"', b'Name="packagedServices"'),
            (b'Category="windows.appExecutionAlias"', b'Category="windows.service"'),
            (b'Category="windows.appExecutionAlias"', b'Category="windows.customInstall"'),
            (b'TrustLevel="mediumIL"', b'TrustLevel="appContainer"'),
            (b"</Applications>", b"<Driver/></Applications>"),
        ):
            with self.subTest(role=new), self.assertRaises(guard.StoreHold):
                self.observe(PACKAGE.replace(old, new, 1))

    def test_actual_embedded_manifests_must_be_explicit_and_complete(self):
        for changed in (
            WIN32.replace(b"asInvoker", b"requireAdministrator"),
            WIN32.replace(b"asInvoker", b"highestAvailable"),
            WIN32.replace(b'uiAccess="false"', b'uiAccess="true"'),
            WIN32.replace(b"</assembly>", b"<autoElevate>true</autoElevate></assembly>"),
            b'<assembly xmlns="urn:schemas-microsoft-com:asm.v1"/>',
            WIN32.replace(b' manifestVersion="1.0"', b""),
            WIN32.replace(b'manifestVersion="1.0"', b'manifestVersion="2.0"'),
            WIN32.replace(b'<assemblyIdentity', b'<foreignIdentity'),
            WIN32.replace(b' type="win32"', b""),
            WIN32.replace(b'type="win32"', b'type="Win32"'),
            WIN32.replace(b' name="Flitz.Synthetic.Fixture"', b""),
            WIN32.replace(b'Flitz.Synthetic.Fixture', b"X" * 257),
            WIN32.replace(b'version="1.0.0.0"', b'version="65536.0.0.0"'),
            WIN32.replace(b'processorArchitecture="amd64"', b'processorArchitecture="arm64"'),
            WIN32.replace(b"<assemblyIdentity", b"<Unknown/><assemblyIdentity"),
            WIN32.replace(b"<assemblyIdentity", b"<noInherit/><noInherit/><assemblyIdentity"),
            WIN32.replace(
                b"</assembly>", b'<assemblyIdentity type="win32" name="Other" version="1.0.0.0"/></assembly>'
            ),
        ):
            with self.subTest(), self.assertRaises(guard.StoreHold):
                self.observe(executable={PROFILE["exe"]: changed, PROFILE["cli"]: WIN32})
        with self.assertRaises(guard.StoreHold):
            self.observe(executable={PROFILE["exe"]: WIN32})
        optional = WIN32.replace(b"<assemblyIdentity", b"<noInherit/><assemblyIdentity", 1)
        optional = optional.replace(b'processorArchitecture="amd64"',
                                    b'processorArchitecture="*" language="en-us" publicKeyToken="0123456789abcdef"')
        result = self.observe(executable={PROFILE["exe"]: optional, PROFILE["cli"]: WIN32})
        self.assertEqual(len(result["executable_manifest_sha256"]), 2)
        self.assertFalse(result["package_ready"])

    def test_reserved_executable_device_stems_hold(self):
        for name in ("CON.exe", "prn.more.exe", "Aux.exe", "nUl.tar.exe", "CoM1.exe", "COM9.more.exe",
                     "Lpt1.exe", "lPT9.exe", "COM\u00b9.exe", "LPT\u00b2.exe"):
            value = "bin\\" + name
            with self.subTest(role=name):
                self.assertFalse(guard.executable_role(value))
                for key in ("exe", "cli"):
                    with self.assertRaises(guard.StoreHold):
                        self.observe(profile=dict(PROFILE, **{key: value}))
        for name in ("CONSOLE.exe", "COM10.exe", "LPT10.exe"):
            with self.subTest(nondevice=name):
                self.assertTrue(guard.executable_role("bin\\" + name))
        with self.assertRaises(guard.StoreHold):
            self.observe(profile=dict(PROFILE, cli=r"bin\FIXTURE.exe"))

    def test_unknown_or_paid_external_prerequisite_hold(self):
        for claims in ({}, {"host-runtime": {"mandatory_fee": True, "rights_evidence_sha256": "a" * 64}},
                       {"host-runtime": {"mandatory_fee": 0, "rights_evidence_sha256": "a" * 64}},
                       {"host-runtime": {"mandatory_fee": False, "rights_evidence_sha256": "not-a-pin"}}):
            with self.subTest(), self.assertRaises(guard.StoreHold):
                self.observe(claims=claims)

    def test_xml_and_exact_identity_hold(self):
        for raw in (b"<!DOCTYPE Package [<!ENTITY x 'test'>]>" + PACKAGE,
                    PACKAGE.replace(b"</Package>", b"<Unknown/></Package>"),
                    PACKAGE.replace(b'ProcessorArchitecture="x64"', b'ProcessorArchitecture="arm64"'),
                    PACKAGE.replace(b"Flitz.Synthetic", b"Other.Synthetic"),
                    PACKAGE + b"\x00", b"x" * 65537):
            with self.subTest(), self.assertRaises(guard.StoreHold):
                self.observe(raw)
        profile = copy.deepcopy(PROFILE)
        profile["cli"] = profile["exe"]
        with self.assertRaises(guard.StoreHold):
            self.observe(profile=profile)


if __name__ == "__main__":
    unittest.main()
