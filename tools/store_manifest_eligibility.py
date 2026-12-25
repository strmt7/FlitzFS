"""Narrow inert retail manifest policy observation for first-party desktop packages.

This is not a package builder, native schema validator, PE resource extractor,
signature check, entitlement provider, or redistribution authorization.
"""
from __future__ import annotations

import hashlib
import io
import re
import xml.etree.ElementTree as ET

BASE = "http://schemas.microsoft.com/appx/manifest/foundation/windows10"
UAP = "http://schemas.microsoft.com/appx/manifest/uap/windows10"
UAP3 = UAP + "/3"
UAP10 = UAP + "/10"
DESKTOP = "http://schemas.microsoft.com/appx/manifest/desktop/windows10"
RESCAP = BASE + "/restrictedcapabilities"
ASM1 = "urn:schemas-microsoft-com:asm.v1"
ASM3 = "urn:schemas-microsoft-com:asm.v3"
NS = {"": BASE, "uap": UAP, "uap3": UAP3, "uap10": UAP10, "desktop": DESKTOP, "rescap": RESCAP}
SHA = re.compile(r"[0-9a-f]{64}")
VERSION = re.compile(r"(?:0|[1-9][0-9]{0,4})(?:\.(?:0|[1-9][0-9]{0,4})){3}")
NAME = re.compile(r"[A-Za-z0-9.-]{3,50}")
EXE = re.compile(r"bin\\[A-Za-z0-9][A-Za-z0-9_.-]{0,100}\.exe")
ROLE = re.compile(r"[a-z0-9][a-z0-9._-]{0,127}")
ASSEMBLY_NAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9_.-]{0,255}")
ASSEMBLY_LANGUAGE = re.compile(r"(?:\*|[A-Za-z]{2,8}(?:-[A-Za-z0-9]{1,8}){0,7})")
PUBLIC_KEY_TOKEN = re.compile(r"[0-9A-Fa-f]{16}")
DEVICE_STEM = re.compile(r"(?:CON|PRN|AUX|NUL|COM[1-9]|LPT[1-9])")


class StoreHold(ValueError):
    """Fixed typed predicate; never raw path or manifest content."""


def need(ok, reason):
    if not ok:
        raise StoreHold(reason)


def tag(ns, local):
    return "{" + ns + "}" + local


def sha(raw):
    return hashlib.sha256(raw).hexdigest()


def xml(raw):
    need(type(raw) is bytes and 0 < len(raw) <= 65536, "bounded manifest extent")
    try:
        text = raw.decode("utf-8-sig", "strict")
        need("\x00" not in text and "<!" not in text, "no DTD/entity declaration/comment markup")
        if text.startswith("<?xml "):
            end = text.find("?>")
            need(0 < end <= 160 and re.fullmatch(
                r"<\?xml version=['\"]1\.0['\"](?: encoding=['\"][Uu][Tt][Ff]-8['\"])?"
                r"(?: standalone=['\"](?:yes|no)['\"])?\?>", text[:end + 2]) is not None,
                "exact UTF-8 declaration")
            text = text[end + 2:]
        need("<?" not in text, "no processing instruction")
        events = ET.iterparse(io.BytesIO(raw), events=("start", "end", "start-ns"))
        namespaces = []
        depth = count = 0
        for event, item in events:
            if event == "start-ns":
                namespaces.append(item)
                need(len(namespaces) <= 32, "bounded namespace declarations")
            elif event == "start":
                depth += 1
                count += 1
                need(depth <= 16 and count <= 128 and len(item.attrib) <= 16, "bounded manifest geometry")
            else:
                depth -= 1
        need(depth == 0 and count > 0, "complete manifest geometry")
        return events.root, namespaces
    except (UnicodeError, ET.ParseError, RecursionError) as error:
        raise StoreHold("invalid manifest XML") from error


def children(node, expected):
    need([item.tag for item in node] == expected, "closed manifest child roles")
    need(node.text is None or not node.text.strip(), "unexpected manifest mixed text")
    need(all(item.tail is None or not item.tail.strip() for item in node), "unexpected manifest mixed tail")
    return list(node)


def attrs(node, expected):
    need(node.attrib == expected, "exact manifest attributes")


def leaf(node, expected):
    attrs(node, expected)
    children(node, [])


def version(value):
    need(type(value) is str and VERSION.fullmatch(value) and all(int(part) <= 65535 for part in value.split(".")),
         "version geometry")
    return tuple(int(part) for part in value.split("."))


def text_leaf(node):
    attrs(node, {})
    need(not len(node) and type(node.text) is str and 0 < len(node.text) <= 256
         and node.text == node.text.strip(), "bounded property text")


def executable_role(value):
    if type(value) is not str or EXE.fullmatch(value) is None:
        return False
    # Win32 reserves these case-insensitive names even before multiple extensions.
    stem = value.rsplit("\\", 1)[-1].split(".", 1)[0].upper()
    return DEVICE_STEM.fullmatch(stem) is None


def manifest(raw, profile):
    need(type(profile) is dict and set(profile) == {
        "name", "publisher", "version", "arch", "min_version", "max_version", "app_id", "exe", "cli"
    }, "closed expected identity profile")
    for key in ("name", "app_id"):
        need(type(profile[key]) is str and NAME.fullmatch(profile[key]), "bounded identity name")
    need(type(profile["publisher"]) is str and 0 < len(profile["publisher"]) <= 256
         and profile["publisher"] == profile["publisher"].strip(), "bounded publisher")
    version(profile["version"])
    need(version(profile["min_version"]) <= version(profile["max_version"]), "device version order")
    need(profile["arch"] in ("x64", "arm64") and executable_role(profile["exe"]),
         "exact desktop executable profile")
    cli = profile["cli"]
    need(cli is None or (executable_role(cli) and cli.casefold() != profile["exe"].casefold()),
         "exact optional CLI profile")
    root, declarations = xml(raw)
    expected_ns = dict(NS)
    if cli is None:
        del expected_ns["uap3"]
        del expected_ns["desktop"]
    need(len(declarations) == len(expected_ns) and dict(declarations) == expected_ns, "closed package namespaces")
    need(root.tag == tag(BASE, "Package"), "package root")
    attrs(root, {"IgnorableNamespaces": " ".join(name for name in NS if name and name in expected_ns)})
    identity, properties, resources, dependencies, capabilities, applications = children(
        root,
        [
            tag(BASE, name)
            for name in ("Identity", "Properties", "Resources", "Dependencies", "Capabilities", "Applications")
        ],
    )
    leaf(identity, {"Name": profile["name"], "Publisher": profile["publisher"], "Version": profile["version"],
                    "ProcessorArchitecture": profile["arch"]})
    attrs(properties, {})
    props = children(
        properties, [tag(BASE, name) for name in ("DisplayName", "PublisherDisplayName", "Description", "Logo")]
    )
    for node in props:
        text_leaf(node)
    need(props[-1].text == r"resources\brand\msix\StoreLogo.png", "closed logo path")
    attrs(resources, {})
    resource, = children(resources, [tag(BASE, "Resource")])
    leaf(resource, {"Language": "en-us"})
    attrs(dependencies, {})
    device, = children(dependencies, [tag(BASE, "TargetDeviceFamily")])
    leaf(
        device,
        {"Name": "Windows.Desktop", "MinVersion": profile["min_version"], "MaxVersionTested": profile["max_version"]},
    )
    # Deliberately no package dependency, service, custom install or elevation extension in this profile.
    attrs(capabilities, {})
    capability, = children(capabilities, [tag(RESCAP, "Capability")])
    leaf(capability, {"Name": "runFullTrust"})
    attrs(applications, {})
    app, = children(applications, [tag(BASE, "Application")])
    attrs(app, {"Id": profile["app_id"], "Executable": profile["exe"],
                tag(UAP10, "RuntimeBehavior"): "packagedClassicApp", tag(UAP10, "TrustLevel"): "mediumIL"})
    expected = [tag(UAP, "VisualElements")]
    if cli is not None:
        expected.append(tag(BASE, "Extensions"))
    rows = children(app, expected)
    visual = rows[0]
    need(
        set(visual.attrib) == {"DisplayName", "Description", "BackgroundColor", "Square150x150Logo", "Square44x44Logo"}
        and all(type(value) is str and 0 < len(value) <= 256 for value in visual.attrib.values()),
        "closed visual role",
    )
    children(visual, [])
    need(
        visual.attrib["Square150x150Logo"] == r"resources\brand\msix\Square150x150Logo.png"
        and visual.attrib["Square44x44Logo"] == r"resources\brand\msix\Square44x44Logo.png",
        "closed visual logo paths",
    )
    if cli is not None:
        attrs(rows[1], {})
        extension, = children(rows[1], [tag(UAP3, "Extension")])
        attrs(extension, {"Category": "windows.appExecutionAlias", "Executable": cli,
                         "EntryPoint": "Windows.FullTrustApplication"})
        alias, = children(extension, [tag(UAP3, "AppExecutionAlias")])
        attrs(alias, {})
        executable, = children(alias, [tag(DESKTOP, "ExecutionAlias")])
        leaf(executable, {"Alias": cli.rsplit("\\", 1)[-1]})
    return {"package_manifest_sha256": sha(raw), "declared_package_dependencies": 0,
            "profile": "CLOSED_DESKTOP_MEDIUM_IL", "manifest_service_driver_elevation_roles": 0}


def win32_manifest(raw, arch):
    root, _ = xml(raw)
    need(root.tag == tag(ASM1, "assembly"), "Win32 assembly manifest root")
    attrs(root, {"manifestVersion": "1.0"})
    direct = list(root)
    need((root.text is None or not root.text.strip())
         and all(node.tail is None or not node.tail.strip() for node in direct), "Win32 assembly mixed text")
    if direct and direct[0].tag == tag(ASM1, "noInherit"):
        leaf(direct[0], {})
        identity_index = 1
    else:
        identity_index = 0
    need(len(direct) > identity_index and direct[identity_index].tag == tag(ASM1, "assemblyIdentity"),
         "first Win32 assembly identity")
    identity = direct[identity_index]
    need([node for node in direct if node.tag.rsplit("}", 1)[-1] == "assemblyIdentity"] == [identity],
         "one direct Win32 assembly identity")
    need([node for node in direct if node.tag.rsplit("}", 1)[-1] == "noInherit"] == direct[:identity_index],
         "one optional leading noInherit")
    required = {"type", "name", "version"}
    optional = {"language", "processorArchitecture", "publicKeyToken"}
    need(required <= set(identity.attrib) <= required | optional
         and identity.attrib["type"] == "win32" and ASSEMBLY_NAME.fullmatch(identity.attrib["name"]),
         "bounded Win32 assembly identity")
    children(identity, [])
    version(identity.attrib["version"])
    if "language" in identity.attrib:
        need(ASSEMBLY_LANGUAGE.fullmatch(identity.attrib["language"]), "bounded Win32 assembly language")
    if "processorArchitecture" in identity.attrib:
        expected_arch = {"x64": "amd64", "arm64": "arm64"}[arch]
        need(identity.attrib["processorArchitecture"].lower() in (expected_arch, "*"),
             "matching Win32 assembly architecture")
    if "publicKeyToken" in identity.attrib:
        need(PUBLIC_KEY_TOKEN.fullmatch(identity.attrib["publicKeyToken"]), "bounded public key token")
    trust = [node for node in root.iter() if node.tag.rsplit("}", 1)[-1] == "trustInfo"]
    need(len(trust) == 1 and trust[0] in list(root) and trust[0].tag == tag(ASM3, "trustInfo"),
         "one explicit embedded trust role")
    attrs(trust[0], {})
    security, = children(trust[0], [tag(ASM3, "security")])
    attrs(security, {})
    privileges, = children(security, [tag(ASM3, "requestedPrivileges")])
    attrs(privileges, {})
    execution, = children(privileges, [tag(ASM3, "requestedExecutionLevel")])
    need([node for node in root.iter() if node.tag.rsplit("}", 1)[-1] == "requestedExecutionLevel"] == [execution],
         "one explicit embedded execution level")
    leaf(execution, {"level": "asInvoker", "uiAccess": "false"})
    need(not any(node.tag.rsplit("}", 1)[-1].casefold() == "autoelevate" for node in root.iter()),
         "no auto-elevation declaration")
    return sha(raw)


def observe(raw, profile, embedded, prerequisite_roles, prerequisite_claims):
    result = manifest(raw, profile)
    names = {profile["exe"]} | ({profile["cli"]} if profile["cli"] is not None else set())
    need(type(embedded) is dict and set(embedded) == names, "complete declared executable manifest roles")
    need(type(prerequisite_roles) is tuple and len(prerequisite_roles) <= 256
         and all(type(role) is str and ROLE.fullmatch(role) for role in prerequisite_roles)
         and tuple(sorted(set(prerequisite_roles))) == prerequisite_roles, "exact external prerequisite roster")
    need(type(prerequisite_claims) is dict and set(prerequisite_claims) == set(prerequisite_roles),
         "complete external prerequisite claims")
    for row in prerequisite_claims.values():
        need(type(row) is dict and set(row) == {"mandatory_fee", "rights_evidence_sha256"}
             and row["mandatory_fee"] is False and type(row["rights_evidence_sha256"]) is str
             and SHA.fullmatch(row["rights_evidence_sha256"]), "fee or unassessed prerequisite claim")
    result.update(
        executable_manifest_sha256={name: win32_manifest(embedded[name], profile["arch"]) for name in sorted(names)},
        external_prerequisite_claim_count=len(prerequisite_roles),
        embedded_pe_resource_join="CALLER_MUST_PROVE_EXACT_FINAL_PE",
        package_payload_native_schema_and_security="UNASSESSED",
        complete_runtime_and_redistribution_rights="UNASSESSED",
        store_certification="UNASSESSED",
        package_ready=False,
    )
    return result
