"""自用 OTA 离线回归。真实 b10 APK 可由 CROSSDESK_OTA_TEST_APK 指定。"""
from contextlib import redirect_stdout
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


B10 = Path(os.getenv("CROSSDESK_OTA_TEST_APK", publish.RELEASE_DIR /
                     "crossdesk-android-arm64-personal-v1.7.8-20261204-b10-680b0f79b167.apk"))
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
        self.assertEqual(publish.recognize(B10, channel)["version"], "1.7.8")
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
    def test_legacy_and_same_day_sequences(self):
        for channel, prefix, suffix in (
            ("windows_installer", "crossdesk-win-x64-", ".exe"),
            ("windows_portable", "crossdesk-win-x64-portable-", ".zip"),
        ):
            with self.subTest(channel=channel), tempfile.TemporaryDirectory() as temp:
                keys = []
                urls = []
                for sequence in (0, 1, 2, 11):
                    suffix_build = f".{sequence}" if sequence else ""
                    path = Path(temp) / f"{prefix}v1.7.8-20261204{suffix_build}{suffix}"
                    if suffix == ".exe":
                        path.write_bytes(b"PE fixture")
                    else:
                        with zipfile.ZipFile(path, "w") as archive:
                            archive.writestr("CrossDesk.exe", b"PE fixture")
                    embedded = f"20261204.{sequence}" if sequence else ""
                    with patch.object(publish, "pe_versions", return_value=("v1.7.8-20261204", embedded)):
                        item, key = publish.inspect_local(path, channel, "")
                    self.assertEqual(f"20261204.{sequence}", item["build_id"])
                    keys.append(key)
                    urls.append(item["url"])
                self.assertEqual(keys, sorted(set(keys)))
                self.assertEqual(len(urls), len(set(urls)))
                with patch.object(publish, "pe_versions", return_value=("v1.7.8-20261204", "20261204.1")):
                    with self.assertRaisesRegex(ValueError, "SpecialBuild 与产物名不一致"):
                        publish.inspect_local(path, channel, "")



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

@unittest.skipUnless(B10.is_file(), "请通过 CROSSDESK_OTA_TEST_APK 指定发布的 b10 APK")
class ApkTests(unittest.TestCase):
    def dry_run(self, apk, *args):
        return subprocess.run(
            [sys.executable, "-X", "utf8", "-B", str(publish.__file__), "--android-apk", str(apk), "--dry-run", *args],
            capture_output=True, encoding="utf-8", check=False,
        )

    def test_real_b10_cryptography_keeps_expected_certificate(self):
        with B10.open("rb") as stream:
            layout = publish.read_apk_signing_block(stream)
            self.assertEqual({0x7109871A, 0xF05368C0}, set(layout[3]))
            self.assertEqual(B10_CERT, publish.verify_apk_python(stream, *layout))
        result = self.dry_run(B10, "--expected-android-cert-sha256", B10_CERT.upper())
        self.assertEqual(result.returncode, 0, result.stderr)
        self.assertIn(B10_CERT, result.stdout)
        self.assertIn('"version_code": 10', result.stdout)

    def test_mismatched_certificate_is_rejected(self):
        result = self.dry_run(B10, "--expected-android-cert-sha256", "0" * 64)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("签名证书 SHA-256 不匹配", result.stderr)

    def test_signed_b10_disguised_as_patch_b11_is_rejected_by_axml(self):
        with tempfile.TemporaryDirectory() as temp:
            renamed = Path(temp) / B11_NAME
            renamed.write_bytes(B10.read_bytes())
            result = self.dry_run(renamed, "--expected-android-cert-sha256", B10_CERT)
        self.assertNotEqual(result.returncode, 0)
        self.assertIn("versionCode/versionName 与产物名不一致", result.stderr)

    def test_tampered_content_and_each_signature_are_rejected(self):
        original = B10.read_bytes()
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
            fixture = Path(temp) / B10.name
            fixture.write_bytes(original)
            for label, (offset, reason) in offsets.items():
                with self.subTest(section=label), fixture.open("r+b") as stream:
                    stream.seek(offset)
                    stream.write(bytes([original[offset] ^ 1]))
                    stream.flush()
                    result = self.dry_run(fixture)
                    stream.seek(offset)
                    stream.write(original[offset:offset + 1])
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(reason, result.stderr)

    def test_unsigned_duplicate_and_oversized_manifests_are_rejected(self):
        with zipfile.ZipFile(B10) as archive:
            manifest = archive.read("AndroidManifest.xml")
        cases = (
            ("伪造 v1 标记", (("AndroidManifest.xml", manifest), ("META-INF/MANIFEST.MF", b"fake"),
                               ("META-INF/CERT.RSA", b"fake")), "缺少 v2/v3 签名块"),
            ("重复清单", (("AndroidManifest.xml", manifest), ("AndroidManifest.xml", manifest)), "不可缺失或重复"),
            ("超限清单", (("AndroidManifest.xml", b"x" * (1024 * 1024 + 1)),), "解压大小超出 1 MiB"),
        )
        with tempfile.TemporaryDirectory() as temp:
            fixture = Path(temp) / B10.name
            for label, members, reason in cases:
                with self.subTest(case=label), warnings.catch_warnings():
                    warnings.filterwarnings("ignore", "Duplicate name", UserWarning)
                    with zipfile.ZipFile(fixture, "w", compression=zipfile.ZIP_DEFLATED) as archive:
                        for name, data in members:
                            archive.writestr(name, data)
                    result = self.dry_run(fixture)
                    self.assertNotEqual(result.returncode, 0)
                    self.assertIn(reason, result.stderr)

    def test_real_publish_without_a_verifier_stops_before_ssh(self):
        with (patch.object(sys, "argv", ["publish", "--android-apk", str(B10), "--yes"]),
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
