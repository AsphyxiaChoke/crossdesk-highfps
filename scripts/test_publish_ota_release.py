"""自用 OTA 离线回归。真实签名 APK 可由 CROSSDESK_OTA_TEST_APK 指定。"""
from contextlib import redirect_stdout
import datetime as dt
import hashlib
import io
import json
import os
from pathlib import Path
import shlex
import struct
import subprocess
import sys
import tempfile
import types
import unittest
from unittest.mock import patch
import warnings
import zipfile

from scripts import publish_ota_release as publish


B10_NAME = "crossdesk-android-arm64-personal-v1.7.8-20261204-b10-680b0f79b167.apk"
B10_CERT = "4b9a248a171d39fa4683d19b11c7efc612104cde87e45d10328eb5b054ec9cfa"
INSTALLER = "crossdesk-win-x64-v1.7.8-20261204.1.exe"
PORTABLE = "crossdesk-win-x64-portable-v1.7.8-20261204.1.zip"
B11_NAME = "crossdesk-android-arm64-personal-v1.7.9-1-20261209-b11-123abc.apk"


class AndroidReleaseOrderTests(unittest.TestCase):
    def test_hotfix_filename_and_exact_manifest_match(self):
        path = Path(B11_NAME)
        match = publish.recognize(path, "android_arm64")
        self.assertEqual((match["version"], match["code"]), ("1.7.9-1", "11"))
        with patch.object(Path, "open", return_value=io.BytesIO()), \
             patch.object(publish, "read_apk_manifest", return_value=(b"AXML", 100)), \
             patch.object(publish, "read_apk_signing_block", return_value=(110,)), \
             patch.object(publish, "verify_apk_python", return_value=B10_CERT), \
             patch.object(publish, "parse_axml_manifest", return_value=(11, "1.7.9-1")):
            with redirect_stdout(io.StringIO()):
                item, key = publish.check_android(path, match, B10_CERT)
        self.assertEqual(item, {"version_name": "1.7.9-1", "version_code": 11})
        self.assertEqual(key, (11,))

    def test_b10_legacy_and_integer_version_order(self):
        channel = "android_arm64"
        self.assertEqual(publish.recognize(Path(B10_NAME), channel)["version"], "1.7.8")
        items = [{"version_name": v, "version_code": c, "sha256": "hash"}
                 for v, c in (("1.7.9-1", 11), ("1.7.9", 9), ("1.7.8", 10))]
        self.assertEqual([item["version_code"] for item in
                          sorted(items, key=lambda item: publish.item_key(channel, item))],
                         [9, 10, 11])
        self.assertEqual(publish.check_replacement(channel, items[2], items[0], (11,), False), (10,))
        with self.assertRaisesRegex(ValueError, "版本回退"):
            publish.check_replacement(channel, items[2], items[1], (9,), False)

    def test_same_integer_code_is_rejected_even_with_same_content(self):
        old = {"version_name": "1.7.9", "version_code": 11, "sha256": "same"}
        new = {**old, "version_name": "1.7.9-1"}
        with self.assertRaisesRegex(ValueError, "已使用此构建号"):
            publish.check_replacement("android_arm64", old, new, (11,), True)


class WindowsNameTests(unittest.TestCase):
    @staticmethod
    def portable(path):
        with zipfile.ZipFile(path, "w") as archive:
            for name in publish.WINDOWS_PAYLOAD:
                archive.writestr(name, b"PE fixture")

    def test_install_pe_in_complete_portable_zip_is_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / PORTABLE
            self.portable(path)
            with patch.object(publish, "pe_versions",
                              return_value=("v1.7.8-20261204", "20261204.1", "CrossDesk")):
                with self.assertRaisesRegex(ValueError, "内部 PE 类型"):
                    publish.inspect_local(path, "windows_portable", "")

    def test_missing_payload_and_wrong_installer_description_are_rejected(self):
        with tempfile.TemporaryDirectory() as temp:
            portable = Path(temp) / PORTABLE
            with zipfile.ZipFile(portable, "w") as archive:
                archive.writestr("CrossDesk.exe", b"PE fixture")
            with self.assertRaisesRegex(ValueError, "缺少必需负载.*wgc_plugin.dll"):
                publish.inspect_local(portable, "windows_portable", "")
            installer = Path(temp) / INSTALLER
            installer.write_bytes(b"PE fixture")
            with patch.object(publish, "pe_versions",
                              return_value=("v1.7.8-20261204", "20261204.1", "CrossDesk")):
                with self.assertRaisesRegex(ValueError, "安装包 PE 类型"):
                    publish.inspect_local(installer, "windows_installer", "")

    def test_nsis_exact_payload_paths_and_inner_version(self):
        path = Path(INSTALLER)
        prefix = "$PLUGINSDIR/payload/"
        paths = [prefix + name for name in sorted(publish.WINDOWS_PAYLOAD)]
        paths.extend([prefix + "Repair-CrossDesk-Service.cmd", prefix + "uninstall.exe",
                      "$PLUGINSDIR/crossdesk_unlock.dll", "$PLUGINSDIR/crossdesk_install_files.exe"])
        version, build = "v1.7.14-1-20261229", "20261229.1"

        def check(items, inner=(version, build, "CrossDesk")):
            listing = "Type = Nsis\n----------\n" + "".join("Path = " + p + "\n" for p in items)
            with (patch.object(publish.shutil, "which", return_value="7z.exe"),
                  patch.object(publish.subprocess, "run", return_value=types.SimpleNamespace(stdout=listing)) as run,
                  patch.object(publish, "pe_versions", return_value=inner)):
                publish.check_nsis_payload(path, version, build)
                self.assertEqual(run.call_args.args[0][-1], r"$PLUGINSDIR\payload\CrossDesk.exe")

        check(paths)
        for items in [paths[:-1], paths + paths[:1], paths + ["CrossDesk.exe"],
                      paths + [prefix + "CrossDesk_Updater.exe"], paths + ["crossdesk_updater.exe"],
                      [p.removeprefix(prefix) for p in paths],
                      [p.replace("/payload/", "/other/") for p in paths]]:
            with self.subTest(items=items), self.assertRaises(ValueError):
                check(items)
        for inner in [(version, "20261229.2", "CrossDesk"), ("1.7.15", build, "CrossDesk"),
                      (version, build, "CrossDesk Portable")]:
            with self.subTest(inner=inner), self.assertRaises(ValueError):
                check(paths, inner)

    def test_portable_rejects_installer_and_official_updater(self):
        with tempfile.TemporaryDirectory() as temp:
            path = Path(temp) / PORTABLE
            for name in ["crossdesk_install_files.exe", "crossdesk_unlock.dll", "uninstall.exe",
                         "sub/CrossDesk_Updater.exe"]:
                self.portable(path)
                with zipfile.ZipFile(path, "a") as archive:
                    archive.writestr(name, b"fixture")
                with self.subTest(name=name), self.assertRaisesRegex(ValueError, "禁用文件"):
                    publish.inspect_local(path, "windows_portable", "")

    def test_legacy_and_same_day_sequences(self):
        for channel, prefix, suffix in (
            ("windows_installer", "crossdesk-win-x64-", ".exe"),
            ("windows_portable", "crossdesk-win-x64-portable-", ".zip"),
        ):
            with (self.subTest(channel=channel), tempfile.TemporaryDirectory() as temp,
                  patch.object(publish, "check_nsis_payload")):
                description = "CrossDesk Installer" if suffix == ".exe" else "CrossDesk Portable"
                keys = []
                urls = []
                for sequence in (0, 1, 2, 11):
                    suffix_build = f".{sequence}" if sequence else ""
                    path = Path(temp) / f"{prefix}v1.7.8-20261204{suffix_build}{suffix}"
                    if suffix == ".exe":
                        path.write_bytes(b"PE fixture")
                    else:
                        self.portable(path)
                    embedded = f"20261204.{sequence}" if sequence else ""
                    with patch.object(publish, "pe_versions", return_value=("v1.7.8-20261204", embedded, description)):
                        item, key = publish.inspect_local(path, channel, "")
                    self.assertEqual(f"20261204.{sequence}", item["build_id"])
                    keys.append(key)
                    urls.append(item["url"])
                current = Path(temp) / f"{prefix}v1.7.10-20261214.1{suffix}"
                if suffix == ".exe":
                    current.write_bytes(b"PE fixture")
                else:
                    self.portable(current)
                with patch.object(publish, "pe_versions", return_value=("v1.7.10-20261214", "20261214.1", description)):
                    item, key = publish.inspect_local(current, channel, "")
                self.assertEqual((item["version"], item["build_id"]), ("1.7.10", "20261214.1"))
                self.assertGreater(key, publish.version_key("1.7.9-1", "20261210.30"))
                self.assertEqual(keys, sorted(set(keys)))
                self.assertEqual(len(urls), len(set(urls)))
                with patch.object(publish, "pe_versions", return_value=("v1.7.8-20261204", "20261204.1", description)):
                    with self.assertRaisesRegex(ValueError, "SpecialBuild 与产物名不一致"):
                        publish.inspect_local(path, channel, "")

                hotfix = Path(temp) / f"{prefix}v1.7.14-1-20261229.1{suffix}"
                if suffix == ".exe":
                    hotfix.write_bytes(b"PE fixture")
                else:
                    self.portable(hotfix)
                with patch.object(publish, "pe_versions", return_value=("v1.7.14-1-20261229", "20261229.1", description)):
                    hf_item, hf_key = publish.inspect_local(hotfix, channel, "")
                self.assertEqual((hf_item["version"], hf_item["build_id"]), ("1.7.14-1", "20261229.1"))
                self.assertGreater(hf_key, publish.version_key("1.7.14", "20261229.99"))



class ApkAlgorithmsTests(unittest.TestCase):
    def test_pss_pkcs1_and_ecdsa_use_the_declared_content_digest(self):
        import datetime as dt
        from cryptography import x509
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import ec, padding, rsa
        from cryptography.x509.oid import NameOID

        zipped = io.BytesIO()
        with zipfile.ZipFile(zipped, "w") as archive:
            archive.writestr("test.txt", b"known protected data")
        original = zipped.getvalue()
        eocd = len(original) - 22
        central, = struct.unpack_from("<I", original, eocd + 16)
        sections = (original[:central], original[central:eocd], original[eocd:])

        def field(data):
            return struct.pack("<I", len(data)) + data

        def records(entries):
            return b"".join(field(struct.pack("<I", algorithm) + field(value)) for algorithm, value in entries)

        rsa_key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
        ec_key = ec.generate_private_key(ec.SECP521R1())
        cases = (
            (rsa_key, ((0x0101, hashes.SHA256(), "pss"), (0x0102, hashes.SHA512(), "pss"),
                       (0x0103, hashes.SHA256(), "pkcs1"), (0x0104, hashes.SHA512(), "pkcs1"))),
            (ec_key, ((0x0201, hashes.SHA256(), "ec"), (0x0202, hashes.SHA512(), "ec"))),
        )
        subject = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "OTA algorithm fixture")])
        now = dt.datetime.now(dt.timezone.utc)
        for key, algorithms in cases:
            with self.subTest(algorithms=[hex(code) for code, _, _ in algorithms]):
                cert = (x509.CertificateBuilder().subject_name(subject).issuer_name(subject)
                        .public_key(key.public_key()).serial_number(1)
                        .not_valid_before(now).not_valid_after(now + dt.timedelta(days=1))
                        .sign(key, hashes.SHA256()))
                der = cert.public_bytes(serialization.Encoding.DER)
                pk = key.public_key().public_bytes(serialization.Encoding.DER,
                                                   serialization.PublicFormat.SubjectPublicKeyInfo)
                digests = []
                for code, sha, _ in algorithms:
                    leaves = [hashlib.new(sha.name, b"\xA5" + len(part).to_bytes(4, "little") + part).digest()
                              for part in sections]
                    digests.append((code, hashlib.new(sha.name, b"\x5A\x03\0\0\0" + b"".join(leaves)).digest()))
                signed = field(records(digests)) + field(field(der)) + field(b"")
                signatures = []
                for code, sha, method in algorithms:
                    if method == "pss":
                        signature = key.sign(signed, padding.PSS(padding.MGF1(sha), sha.digest_size), sha)
                    elif method == "pkcs1":
                        signature = key.sign(signed, padding.PKCS1v15(), sha)
                    else:
                        signature = key.sign(signed, ec.ECDSA(sha))
                    signatures.append((code, signature))
                signer = field(signed) + field(records(signatures)) + field(pk)
                pair = struct.pack("<I", 0x7109871A) + field(field(signer))
                pairs = struct.pack("<Q", len(pair)) + pair
                size = struct.pack("<Q", len(pairs) + 24)
                block = size + pairs + size + b"APK Sig Block 42"
                end = bytearray(sections[-1])
                struct.pack_into("<I", end, 16, central + len(block))
                stream = io.BytesIO(sections[0] + block + sections[1] + end)
                self.assertEqual(hashlib.sha256(der).hexdigest(),
                                 publish.verify_apk_python(stream, *publish.read_apk_signing_block(stream)))

def binary_manifest(version, code):
    none = 0xFFFFFFFF
    strings = ("versionCode", "versionName", "android", "http://schemas.android.com/apk/res/android",
               "manifest", "package", "com.crossdesk.fixture", version)
    data = bytearray()
    offsets = []
    for value in strings:
        offsets.append(len(data))
        encoded = value.encode("utf-8")
        data.extend(bytes((len(value), len(encoded))) + encoded + b"\0")
    data.extend(b"\0" * (-len(data) % 4))
    index = struct.pack(f"<{len(offsets)}I", *offsets)
    pool = (struct.pack("<HHIIIIII", 1, 28, 28 + len(index) + len(data), len(strings),
                        0, 0x100, 28 + len(index), 0) + index + data)
    ids = struct.pack("<HHIII", 0x0180, 8, 16, 0x0101021B, 0x0101021C)

    def node(kind, body):
        return struct.pack("<HHIII", kind, 16, 16 + len(body), 1, none) + body

    def attr(namespace, name, raw, kind, value):
        return struct.pack("<IIIHBBI", namespace, name, raw, 8, 0, kind, value)

    start = struct.pack("<II6H", none, 4, 20, 20, 3, 0, 0, 0)
    start += attr(3, 0, none, 0x10, code) + attr(3, 1, 7, 3, 7) + attr(none, 5, 6, 3, 6)
    namespace = struct.pack("<II", 2, 3)
    body = pool + ids + node(0x100, namespace) + node(0x102, start)
    body += node(0x103, struct.pack("<II", none, 4)) + node(0x101, namespace)
    return struct.pack("<HHI", 3, 8, 8 + len(body)) + body


def sign_apk_fixture(path, version, code, key, der):
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import padding

    def field(data):
        return struct.pack("<I", len(data)) + data

    with io.BytesIO() as output:
        with zipfile.ZipFile(output, "w") as archive:
            archive.writestr("AndroidManifest.xml", binary_manifest(version, code))
            archive.writestr("assets/test.bin", b"x" * (600 * 1024))
        raw = output.getvalue()
    central, = struct.unpack_from("<I", raw, len(raw) - 6)
    sections = (raw[:central], raw[central:-22], raw[-22:])
    leaves = [hashlib.sha256(b"\xA5" + struct.pack("<I", len(part)) + part).digest()
              for part in sections]
    digest = hashlib.sha256(b"\x5A" + struct.pack("<I", len(leaves)) + b"".join(leaves)).digest()
    public = key.public_key().public_bytes(serialization.Encoding.DER,
                                           serialization.PublicFormat.SubjectPublicKeyInfo)
    algorithm = struct.pack("<I", 0x0103)
    pairs = b""
    for scheme in (publish.APK_V2, publish.APK_V3):
        sdk = struct.pack("<II", 28, 0x7FFFFFFF) if scheme == publish.APK_V3 else b""
        attrs = field(struct.pack("<II", 0xBEEFF00D, 3)) if scheme == publish.APK_V2 else b""
        signed = field(field(algorithm + field(digest))) + field(field(der)) + sdk + field(attrs)
        signature = key.sign(signed, padding.PKCS1v15(), hashes.SHA256())
        signer = field(signed) + sdk + field(field(algorithm + field(signature))) + field(public)
        pair = struct.pack("<I", scheme) + field(field(signer))
        pairs += struct.pack("<Q", len(pair)) + pair
    size = struct.pack("<Q", len(pairs) + 24)
    block = size + pairs + size + b"APK Sig Block 42"
    end = bytearray(sections[-1])
    struct.pack_into("<I", end, 16, central + len(block))
    path.write_bytes(sections[0] + block + sections[1] + end)


class ApkTests(unittest.TestCase):
    @classmethod
    def setUpClass(cls):
        from cryptography import x509
        from cryptography.hazmat.primitives import hashes, serialization
        from cryptography.hazmat.primitives.asymmetric import rsa
        from cryptography.x509.oid import NameOID

        root = Path(cls.enterClassContext(tempfile.TemporaryDirectory(prefix="CrossDesk OTA signed & ")))
        key = rsa.generate_private_key(public_exponent=65537, key_size=2048)
        subject = x509.Name([x509.NameAttribute(NameOID.COMMON_NAME, "CrossDesk test fixture")])
        now = dt.datetime.now(dt.timezone.utc)
        cert = (x509.CertificateBuilder().subject_name(subject).issuer_name(subject)
                .public_key(key.public_key()).serial_number(1).not_valid_before(now)
                .not_valid_after(now + dt.timedelta(days=1)).sign(key, hashes.SHA256()))
        der = cert.public_bytes(serialization.Encoding.DER)
        cls.cert = hashlib.sha256(der).hexdigest()
        cls.b10, cls.b11 = root / B10_NAME, root / B11_NAME
        sign_apk_fixture(cls.b10, "1.7.8", 10, key, der)
        sign_apk_fixture(cls.b11, "1.7.9-1", 11, key, der)

    def inspect(self, apk, cert=None):
        with redirect_stdout(io.StringIO()):
            return publish.inspect_local(apk, "android_arm64", "", cert or self.cert)

    @staticmethod
    def dry_run(apk, *args):
        return subprocess.run(
            [sys.executable, "-X", "utf8", "-B", str(publish.__file__), "--android-apk", str(apk), "--dry-run", *args],
            capture_output=True, encoding="utf-8", check=False,
        )

    def test_signed_b10_and_b11_match_manifest_and_certificate(self):
        for apk, version, code in ((self.b10, "1.7.8", 10), (self.b11, "1.7.9-1", 11)):
            with self.subTest(apk=apk.name), apk.open("rb") as stream:
                layout = publish.read_apk_signing_block(stream)
                self.assertEqual({publish.APK_V2, publish.APK_V3}, set(layout[3]))
                self.assertEqual(self.cert, publish.verify_apk_python(stream, *layout))
                item, key = self.inspect(apk)
                self.assertEqual((version, code, (code,)), (item["version_name"], item["version_code"], key))
        real = os.getenv("CROSSDESK_OTA_TEST_APK")
        if real:
            self.verify_production_apk(Path(real))

    def verify_production_apk(self, apk):
        match = publish.recognize(apk, "android_arm64")
        self.assertIsNotNone(match, apk.name)
        expected = int(match["code"]), match["version"]
        with apk.open("rb") as stream:
            axml, manifest_end = publish.read_apk_manifest(stream)
            layout = publish.read_apk_signing_block(stream)
            self.assertEqual({0x7109871A, 0xF05368C0}, set(layout[3]))
            self.assertLessEqual(manifest_end, layout[0])
            self.assertEqual(B10_CERT, publish.verify_apk_python(stream, *layout))
            self.assertEqual(expected, publish.parse_axml_manifest(axml))
        result = self.dry_run(apk)
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(B10_CERT, result.stdout)
        _, start, raw = result.stdout.partition("\n{")
        self.assertTrue(start, result.stdout)
        android = json.loads("{" + raw)["android_arm64"]
        self.assertEqual(expected, (android["version_code"], android["version_name"]))
        self.assertEqual(apk.name, android["file_name"])

    def test_mismatched_certificate_is_rejected(self):
        with self.assertRaisesRegex(ValueError, "签名证书 SHA-256 不匹配"):
            self.inspect(self.b10, "0" * 64)
        with (patch.object(sys, "argv", ["publish", "--android-apk", str(self.b10), "--yes"]),
              patch.object(publish.subprocess, "check_output") as ssh):
            with self.assertRaisesRegex(ValueError, "签名证书 SHA-256 不匹配"):
                publish.main()
        ssh.assert_not_called()
        override = self.dry_run(self.b10, "--expected-android-cert-sha256", self.cert)
        self.assertNotEqual(0, override.returncode)
        self.assertIn("unrecognized arguments", override.stderr)

    def test_signed_b10_disguised_as_patch_b11_is_rejected_by_axml(self):
        with tempfile.TemporaryDirectory() as temp:
            renamed = Path(temp) / B11_NAME
            renamed.write_bytes(self.b10.read_bytes())
            with self.assertRaisesRegex(ValueError, "versionCode/versionName 与产物名不一致"):
                self.inspect(renamed)

    def test_tampered_content_and_each_signature_are_rejected(self):
        self.verify_tampering(self.b10, self.cert)
        real = os.getenv("CROSSDESK_OTA_TEST_APK")
        if real:
            self.verify_tampering(Path(real), B10_CERT)

    def verify_tampering(self, apk, cert):
        original = apk.read_bytes()
        # b10 的 ZIP 无注释。定位两份签名的实际签名字节，避免改到不参与验签的填充。
        eocd = len(original) - 22
        self.assertEqual(b"PK\x05\x06", original[eocd:eocd + 4])
        cd_start, = struct.unpack_from("<I", original, eocd + 16)
        signing_size, = struct.unpack_from("<Q", original, cd_start - 24)
        pair = cd_start - signing_size
        offsets = {"内容": (512 * 1024, "内容摘要与签名数据不一致")}
        while pair < cd_start - 24:
            size, scheme = struct.unpack_from("<QI", original, pair)
            if scheme in (0x7109871A, 0xF05368C0):
                signer = pair + 12 + 4 + 4
                signed_size, = struct.unpack_from("<I", original, signer)
                signatures = signer + 4 + signed_size + (8 if scheme == 0xF05368C0 else 0)
                offsets[scheme] = (signatures + 16, "签名块密码学验签失败")
                missing = "APK 缺少 v2 签名块" if scheme == 0x7109871A else "APK 签名块缺少声明的 v3 签名"
                offsets[f"删除签名块 {scheme:#x}"] = (pair + 8, missing)
            pair += 8 + size
        self.assertEqual(5, len(offsets))
        with tempfile.TemporaryDirectory(prefix="CrossDesk OTA & ") as temp:
            fixture = Path(temp) / apk.name
            modified = bytearray(original)
            for label, (offset, reason) in offsets.items():
                with self.subTest(section=label):
                    modified[offset] ^= 1
                    fixture.write_bytes(modified)
                    with self.assertRaisesRegex(ValueError, reason):
                        self.inspect(fixture, cert)
                    modified[offset] ^= 1

    def test_unsigned_duplicate_and_oversized_manifests_are_rejected(self):
        with zipfile.ZipFile(self.b10) as archive:
            manifest = archive.read("AndroidManifest.xml")
        cases = (
            ("伪造 v1 标记", (("AndroidManifest.xml", manifest), ("META-INF/MANIFEST.MF", b"fake"),
                               ("META-INF/CERT.RSA", b"fake")), "缺少 v2/v3 签名块"),
            ("重复清单", (("AndroidManifest.xml", manifest), ("AndroidManifest.xml", manifest)), "不可缺失或重复"),
            ("超限清单", (("AndroidManifest.xml", b"x" * (1024 * 1024 + 1)),), "解压大小超出 1 MiB"),
        )
        with tempfile.TemporaryDirectory() as temp:
            fixture = Path(temp) / B10_NAME
            for label, members, reason in cases:
                with self.subTest(case=label), warnings.catch_warnings():
                    warnings.filterwarnings("ignore", "Duplicate name", UserWarning)
                    with zipfile.ZipFile(fixture, "w", compression=zipfile.ZIP_DEFLATED) as archive:
                        for name, data in members:
                            archive.writestr(name, data)
                    with self.assertRaisesRegex(ValueError, reason):
                        self.inspect(fixture)

    def test_real_publish_without_a_verifier_stops_before_ssh(self):
        with (patch.object(sys, "argv", ["publish", "--android-apk", str(self.b10), "--yes"]),
              patch.object(publish, "verify_apk_python", side_effect=ImportError("cryptography")),
              patch.dict(os.environ, {"JAVA_HOME": ""}),
              patch.object(publish.shutil, "which", return_value=None),
              patch.object(publish.subprocess, "check_output") as external):
            with self.assertRaisesRegex(ValueError, "APK 未验签"):
                publish.main()
        external.assert_not_called()


@unittest.skipUnless(sys.platform == "win32", "Windows 原生进程回归")
class NativeVerifierTests(unittest.TestCase):
    def test_only_native_executable_and_literal_arguments(self):
        with tempfile.TemporaryDirectory(prefix="Android SDK & ") as temp:
            root = Path(temp)
            jar = root / "build-tools" / "35.0.0" / "lib" / "apksigner.jar"
            jar.parent.mkdir(parents=True)
            jar.touch()
            java = root / "java.exe"
            java.touch()
            apk = root / "input.apk"
            report = ("Verified using v2 scheme (APK Signature Scheme v2): true\n"
                      f"Signer #1 certificate SHA-256 digest: {B10_CERT}\n")
            with (patch.dict(os.environ, {"JAVA_HOME": "", "ANDROID_SDK_ROOT": str(root)}),
                  patch.object(publish.shutil, "which") as find,
                  patch.object(publish.subprocess, "check_output", return_value=report) as call):
                for suffix in (".bat", ".cmd"):
                    find.return_value = str(root / ("java.exe" + suffix))
                    with self.assertRaisesRegex(ValueError, "APK 未验签"):
                        publish.verify_apk_with_sdk(apk)
                call.assert_not_called()
                find.return_value = str(java)
                self.assertEqual(B10_CERT, publish.verify_apk_with_sdk(apk))
                find.assert_called_with("java.exe")
                call.assert_called_once_with(
                    [str(java.resolve()), "-jar", str(jar.resolve()), "verify", "--verbose", "--print-certs",
                     "-Werr", str(apk)],
                    encoding="utf-8", errors="replace",
                )


class StagingTests(unittest.TestCase):
    def test_windows_identical_retry_preserves_rollback(self):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "remote"
            root.mkdir()
            live, previous = root / "version.json", root / "version.json.prev"
            old = {"schema_version": 1, "published_at": "2026-12-14T10:00:00+08:00", "android_arm64": None}
            arguments = ["publish", "--yes", "--release-dir", temp]
            channels = ("windows_installer", "windows_portable")
            for channel, option, suffix, ext in ((channels[0], "--win-installer", "", "exe"),
                                                  (channels[1], "--win-portable", "-portable", "zip")):
                name = f"crossdesk-win-x64{suffix}-v1.7.10-20261214.32.{ext}"
                data = channel.encode()
                (root / name).write_bytes(data)
                old[channel] = {"version": "1.7.10", "build_id": "20261214.32", "file_name": name,
                                "url": publish.PREFIX + name, "size": len(data), "notes": "",
                                "sha256": hashlib.sha256(data).hexdigest()}
                new_name = f"crossdesk-win-x64{suffix}-v1.7.12-20261216.1.{ext}"
                (Path(temp) / new_name).write_bytes(b"new " + data)
                arguments.extend([option, new_name])
            original = json.dumps(old).encode()
            live.write_bytes(original)
            # 在临时目录执行发布器的实际检查、提交和回滚，替代 SSH、文件锁和跨平台移动命令。
            program = publish.REMOTE.replace('root = Path("/opt/crossdesk-ota/releases")', f"root = Path({str(root)!r})")
            actions = []

            def ssh(command):
                self.assertEqual(command[0], "ssh")
                _, _, _, action, *args = shlex.split(command[-1])
                actions.append(action)
                output = io.StringIO()
                with patch.object(sys, "argv", ["remote", action, *args]), redirect_stdout(output):
                    try:
                        exec(program, {})
                    except SystemExit as result:
                        self.assertEqual(result.code, 0)
                return output.getvalue().encode()

            def transfer(command, *, check):
                self.assertTrue(check)
                if command[0] == "mv":
                    os.replace(command[-2], command[-1])
                    return
                self.assertEqual(command[0], "scp")
                _, stage, name = command[-1].rsplit("/", 2)
                (root / ".upload" / stage / name).write_bytes(Path(command[-2]).read_bytes())

            version = {"version": "1.7.12", "build_id": "20261216.1"}
            with (patch.object(sys, "argv", arguments),
                  patch.object(publish, "check_windows", return_value=(version, publish.version_key("1.7.12", "20261216.1"))),
                  patch.object(publish.subprocess, "check_output", side_effect=ssh),
                  patch.object(publish.subprocess, "run", side_effect=transfer),
                  patch.dict(sys.modules, {"fcntl": types.SimpleNamespace(LOCK_EX=2, flock=lambda *_: None)}),
                  patch.object(publish, "verify_public", side_effect=lambda raw: self.assertEqual(raw, live.read_bytes())),
                  redirect_stdout(io.StringIO())):
                publish.main()
                current = live.read_bytes()
                self.assertEqual(previous.read_bytes(), original)
                for channel in channels:
                    self.assertEqual(publish.read_manifest(current)[channel]["build_id"], "20261216.1")
                for retry in (arguments, arguments[:4] + arguments[-2:]):
                    actions.clear()
                    with patch.object(sys, "argv", retry), self.assertRaisesRegex(ValueError, "已使用此构建号"):
                        publish.main()
                    self.assertEqual(actions, ["inspect"])
                    self.assertEqual((live.read_bytes(), previous.read_bytes()), (current, original))
                with patch.object(sys, "argv", ["publish", "--rollback", "--yes"]):
                    publish.main()
                self.assertEqual(live.read_bytes(), original)
                for channel in channels:
                    item = publish.read_manifest(live.read_bytes())[channel]
                    self.assertEqual((item["version"], item["build_id"]), ("1.7.10", "20261214.32"))

    def test_all_parts_checked_before_manifest(self):
        self.check_flow()

    def test_preflight_failure_cleans_up_without_uploading_manifest(self):
        for failure in ("missing", "length", "sha256"):
            with self.subTest(failure=failure):
                self.check_flow(failure)

    def check_flow(self, failure=None):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp) / "remote"
            root.mkdir()
            fixtures = {INSTALLER: b"installer file", PORTABLE: b"portable file"}
            for name, data in fixtures.items():
                (Path(temp) / name).write_bytes(data)
            program = publish.REMOTE.replace('root = Path("/opt/crossdesk-ota/releases")', f"root = Path({str(root)!r})")
            seen = []

            def ssh(command):
                self.assertEqual("ssh", command[0])
                _, _, _, action, *args = shlex.split(command[-1])
                seen.append(action)
                if action == "inspect":
                    return b'{"live":null,"existing":[]}'
                if action == "commit":
                    return b""
                if action == "preflight":
                    expected = json.loads(args[1])
                    self.assertEqual(
                        set(fixtures),
                        {item["file_name"] for channel, item in expected.items() if channel != "schema_version"},
                    )
                # 实际执行服务端暂存检查与清理，仅替换根目录和 Windows 缺失的 fcntl。
                with (patch.object(sys, "argv", ["remote", action, *args]),
                      patch.dict(sys.modules, {"fcntl": types.ModuleType("fcntl")})):
                    try:
                        exec(program, {})
                    except ValueError as error:
                        self.assertEqual("preflight", action)
                        self.assertIn("missing or invalid uploaded file: " + PORTABLE, str(error))
                        raise subprocess.CalledProcessError(1, command) from error
                return b""

            def scp(command, *, check):
                self.assertTrue(check)
                self.assertEqual("scp", command[0])
                _, stage, name = command[-1].rsplit("/", 2)
                seen.append(name)
                data = Path(command[-2]).read_bytes()
                if name == PORTABLE + ".part" and failure:
                    if failure == "missing":
                        return
                    if failure == "length":
                        data += b"x"
                    else:
                        data = bytes([data[0] ^ 1]) + data[1:]
                (root / ".upload" / stage / name).write_bytes(data)

            arguments = ["publish", "--release-dir", temp, "--win-installer", INSTALLER,
                         "--win-portable", PORTABLE, "--yes"]
            with (patch.object(sys, "argv", arguments),
                  patch.object(publish, "check_windows", return_value=({"version": "1.7.8", "build_id": "20261204.1"},
                                                                      (1, 7, 8, 0, 20261204, 1))),
                  patch.object(publish.subprocess, "check_output", side_effect=ssh),
                  patch.object(publish.subprocess, "run", side_effect=scp),
                  patch.object(publish, "verify_public") as public,
                  redirect_stdout(io.StringIO())):
                prefix = ["inspect", "prepare", INSTALLER + ".part", PORTABLE + ".part", "preflight"]
                if failure:
                    with self.assertRaises(subprocess.CalledProcessError):
                        publish.main()
                    self.assertEqual(prefix + ["cleanup"], seen)
                    public.assert_not_called()
                else:
                    publish.main()
                    self.assertEqual(prefix + ["version.json.tmp", "commit", "cleanup"], seen)
                    public.assert_called_once()
                    manifest = json.loads(public.call_args.args[0])
                    self.assertEqual(hashlib.sha256(fixtures[PORTABLE]).hexdigest(),
                                     manifest["windows_portable"]["sha256"])
            self.assertEqual([], list((root / ".upload").iterdir()))


if __name__ == "__main__":
    unittest.main()
