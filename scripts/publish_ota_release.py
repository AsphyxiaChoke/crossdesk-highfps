#!/usr/bin/env python3
"""预演或手工发布 CrossDesk 自用 OTA，未选通道沿用现网。"""

import argparse
import base64
import ctypes
import datetime as dt
import hashlib
import json
import os
from pathlib import Path
import re
import shlex
import shutil
import ssl
import struct
import subprocess
import sys
import tempfile
import urllib.request
import uuid
import zipfile


RELEASE_DIR = Path("D:/桌面/czh/远控桌面工具/release")
TARGET = "root@8.138.201.116"
PREFIX = "https://8.138.201.116/crossdesk-releases/"
CHANNELS = ("windows_installer", "windows_portable", "android_arm64")
SIZE_LIMIT = 512 * 1024 * 1024
MANIFEST_LIMIT = 64 * 1024
APK_MANIFEST_LIMIT = 1024 * 1024
APK_SIGNING_BLOCK_LIMIT = 16 * 1024 * 1024
ANDROID_CERT_SHA256 = "4b9a248a171d39fa4683d19b11c7efc612104cde87e45d10328eb5b054ec9cfa"
APK_V2, APK_V3, APK_V31 = 0x7109871A, 0xF05368C0, 0x1B93AD61
VERSION = r"[0-9]+\.[0-9]+\.[0-9]+(?:-[0-9]{1,4})?"
WINDOWS = re.compile(
    rf"crossdesk-win-x64(?P<portable>-portable)?-v(?P<version>{VERSION})"
    r"-(?P<build>[0-9]{8}(?:\.[0-9]+)?)\.(?P<extension>exe|zip)"
)
ANDROID = re.compile(
    rf"crossdesk-android-arm64-personal-v(?P<version>{VERSION})"
    r"-[0-9]{8}-b(?P<code>[0-9]+)-[0-9a-f]+\.apk"
)

# 清单切换与文件落位在服务端同一文件系统完成；锁内再次核对现网快照。
REMOTE = r"""
import base64, fcntl, hashlib, json, os, re, shutil, subprocess, sys, tempfile
from pathlib import Path

root = Path("/opt/crossdesk-ota/releases")
upload = root / ".upload"
live = root / "version.json"
previous = root / "version.json.prev"
channels = {"windows_installer": ".exe", "windows_portable": ".zip", "android_arm64": ".apk"}

def read(path):
    if not path.exists():
        return None
    with path.open("rb") as stream:
        raw = stream.read(65537)
    if not raw or len(raw) > 65536:
        raise ValueError("invalid manifest size: " + path.name)
    return raw

def matches(path, item):
    if path.is_symlink():
        raise ValueError("unexpected symlink: " + path.name)
    if not path.is_file() or path.stat().st_size != item["size"]:
        return False
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
    return digest.hexdigest() == item["sha256"]

def entries(raw):
    data = json.loads(raw.decode("utf-8"))
    if type(data["schema_version"]) is not int or data["schema_version"] != 1:
        raise ValueError("invalid schema_version")
    for channel, extension in channels.items():
        item = data.get(channel)
        if item is None:
            continue
        name = item["file_name"]
        if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]{0,199}", name) or ".." in name or not name.endswith(extension):
            raise ValueError("invalid release filename")
        yield item

def require_part(stage, item):
    name = item["file_name"]
    part = stage / (name + ".part")
    if not matches(part, item):
        raise ValueError("missing or invalid uploaded file: " + name)
    return part

def move(source, destination):
    if source.stat().st_dev != destination.parent.stat().st_dev:
        raise ValueError("release staging must be on the same filesystem")
    source.chmod(0o644)
    subprocess.run(["mv", "-Tf", "--", str(source), str(destination)], check=True)

action = sys.argv[1]
if action == "inspect":
    raw = read(live)
    existing = []
    for item in json.loads(sys.argv[2]):
        path = root / item["file_name"]
        if path.exists() or path.is_symlink():
            if not matches(path, item):
                raise ValueError("published filename has different bytes: " + path.name)
            existing.append(path.name)
    print(json.dumps({"live": base64.b64encode(raw).decode() if raw is not None else None,
                      "existing": existing}))
    sys.exit(0)

upload.mkdir(mode=0o700, exist_ok=True)
if action == "rollback":
    with (upload / "publish.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        raw = read(previous)
        if raw is None or not all(matches(root / item["file_name"], item) for item in entries(raw)):
            raise ValueError("previous manifest or package not available")
        with tempfile.TemporaryDirectory(dir=upload) as temp:
            staged = Path(temp) / "version.json.tmp"
            staged.write_bytes(raw)
            move(staged, live)
    print(base64.b64encode(raw).decode())
    sys.exit(0)

if not re.fullmatch(r"[a-f0-9]{32}", sys.argv[2]):
    raise ValueError("invalid staging ID")
stage = upload / sys.argv[2]
if action == "prepare":
    stage.mkdir(mode=0o700)
elif action == "cleanup":
    if stage.is_dir():
        shutil.rmtree(stage)
elif action == "preflight":
    for item in entries(sys.argv[3].encode("utf-8")):
        require_part(stage, item)
elif action == "commit":
    with (upload / "publish.lock").open("a") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        raw = read(live)
        if (hashlib.sha256(raw).hexdigest() if raw is not None else "-") != sys.argv[3]:
            raise ValueError("live manifest changed; run publish again")
        manifest = stage / "version.json.tmp"
        proposed = read(manifest)
        if proposed is None or hashlib.sha256(proposed).hexdigest() != sys.argv[4]:
            raise ValueError("staged manifest hash mismatch")
        pending = []
        for item in entries(proposed):
            name = item["file_name"]
            final = root / name
            if final.exists() or final.is_symlink():
                if not matches(final, item):
                    raise ValueError("published filename has different bytes: " + name)
                continue
            pending.append((require_part(stage, item), final))
        for part, final in pending:
            move(part, final)
        if raw is not None:
            backup = stage / "version.json.prev"
            backup.write_bytes(raw)
            move(backup, previous)
        move(manifest, live)
else:
    raise ValueError("unknown publish operation")
"""


def version_key(version, build):
    if not re.fullmatch(rf"[vV]?{VERSION}", version) or not re.fullmatch(r"[0-9]{8}(?:\.[0-9]+)?", build):
        raise ValueError(f"版本或构建号不合法：{version} / {build}")
    base, _, hotfix = version.lstrip("vV").partition("-")
    date, _, sequence = build.partition(".")
    dt.datetime.strptime(date, "%Y%m%d")
    key = (*map(int, base.split(".")), int(hotfix or 0), int(date), int(sequence or 0))
    if max(key) >= 2**64:
        raise ValueError("版本号超出客户端整数范围")
    return key


def pe_versions(path):
    with path.open("rb") as stream:
        if stream.read(2) != b"MZ":
            raise ValueError(f"非 Windows PE 文件：{path.name}")
    if sys.platform != "win32":
        raise ValueError("读取 Windows 版本资源需要在 Windows 运行")
    version = ctypes.WinDLL("version", use_last_error=True)
    u32 = ctypes.c_uint32
    version.GetFileVersionInfoSizeW.argtypes = (ctypes.c_wchar_p, ctypes.POINTER(u32))
    version.GetFileVersionInfoSizeW.restype = u32
    version.GetFileVersionInfoW.argtypes = (ctypes.c_wchar_p, u32, u32, ctypes.c_void_p)
    version.VerQueryValueW.argtypes = (
        ctypes.c_void_p, ctypes.c_wchar_p, ctypes.POINTER(ctypes.c_void_p), ctypes.POINTER(ctypes.c_uint)
    )
    size = version.GetFileVersionInfoSizeW(str(path), None)
    if not size:
        raise ValueError(f"缺少 PE 版本资源：{path.name}")
    buffer = ctypes.create_string_buffer(size)
    if not version.GetFileVersionInfoW(str(path), 0, size, buffer):
        raise ctypes.WinError(ctypes.get_last_error())
    ptr, length = ctypes.c_void_p(), ctypes.c_uint()
    if not version.VerQueryValueW(buffer, r"\VarFileInfo\Translation", ctypes.byref(ptr), ctypes.byref(length)):
        raise ValueError(f"版本资源缺少语言表：{path.name}")
    translations = ctypes.cast(ptr, ctypes.POINTER(ctypes.c_uint16))
    for i in range(0, length.value // 2 - 1, 2):
        prefix = f"\\StringFileInfo\\{translations[i]:04x}{translations[i + 1]:04x}\\"
        found = {}
        for name in ("FileVersion", "SpecialBuild", "FileDescription"):
            if version.VerQueryValueW(buffer, prefix + name, ctypes.byref(ptr), ctypes.byref(length)):
                found[name] = ctypes.wstring_at(ptr, length.value).rstrip("\0")
        if found.get("FileVersion"):
            return found["FileVersion"], found.get("SpecialBuild", ""), found.get("FileDescription", "")
    raise ValueError(f"缺少 PE FileVersion：{path.name}")


WINDOWS_PAYLOAD = {
    "crossdesk.exe", "crossdesk_service.exe", "crossdesk_session_helper.exe",
    "crossdesk_privacy_cursor_helper.exe", "crossdesk_privacy_window.dll",
    "slint_cpp.dll", "wgc_plugin.dll", "vbcable_driver_pack46.zip",
    "usbmmidd_v2/license.txt", "usbmmidd_v2/deviceinstaller.exe",
    "usbmmidd_v2/deviceinstaller64.exe", "usbmmidd_v2/usbmmidd.inf",
    "usbmmidd_v2/usbmmidd.bat", "usbmmidd_v2/usbmmidd.cat",
    "usbmmidd_v2/win32/usbmmidd.dll", "usbmmidd_v2/x64/usbmmidd.dll",
}


def require_windows_payload(path, names, required):
    missing = sorted(required - names)
    if missing:
        raise ValueError(f"Windows 包缺少必需负载：{path.name} ({', '.join(missing)})")


def check_nsis_payload(path, file_version, special_build):
    # xmake 自带的 24.08 会漏列 NSIS 3.11 的卸载程序，优先使用系统安装版。
    installed = Path(os.environ.get("ProgramFiles", r"C:\Program Files")) / "7-Zip" / "7z.exe"
    seven_zip = str(installed) if installed.is_file() else shutil.which("7z.exe")
    if not seven_zip:
        raise ValueError("检查 NSIS 安装包需要 7-Zip (7z.exe)")
    listing = subprocess.run([seven_zip, "l", "-slt", "-sccUTF-8", "-tNsis", "--", str(path)],
                             check=True, capture_output=True, encoding="utf-8").stdout
    header, separator, entries = listing.partition("----------\n")
    if not separator or "Type = Nsis" not in header.splitlines():
        raise ValueError(f"不是有效的 NSIS 安装包：{path.name}")
    names = [line[7:].replace("\\", "/").lower() for line in entries.splitlines()
             if line.startswith("Path = ")]
    prefix = "$pluginsdir/payload/"
    required = {prefix + name for name in WINDOWS_PAYLOAD}
    required.update({
        prefix + "repair-crossdesk-service.cmd", prefix + "uninstall.exe",
        prefix + "usbmmidd_v2/idd_instructions.txt",
        "$pluginsdir/crossdesk_install_files.exe", "$pluginsdir/crossdesk_unlock.dll",
    })
    require_windows_payload(path, set(names), required)
    if len(set(names)) != len(names):
        raise ValueError(f"NSIS 安装包包含重复路径：{path.name}")
    # 必需文件只允许出现在实包对应的完整路径，禁止额外副本和官方升级器。
    reserved = {name.rsplit("/", 1)[-1] for name in required}
    reserved.add("crossdesk_updater.exe")
    for name in names:
        if name not in required and name.rsplit("/", 1)[-1] in reserved:
            raise ValueError(f"NSIS 安装包包含禁用或错位的负载：{name}")
    subprocess.run([seven_zip, "t", "-tNsis", "--", str(path)], check=True, capture_output=True)
    with tempfile.TemporaryDirectory() as temp:
        nested = Path(temp) / "CrossDesk.exe"
        with nested.open("wb") as output:
            subprocess.run([seven_zip, "e", "-so", "-tNsis", "--", str(path),
                            r"$PLUGINSDIR\payload\CrossDesk.exe"],
                           check=True, stdout=output, stderr=subprocess.PIPE)
        inner_version, inner_build, inner_description = pe_versions(nested)
        if inner_description != "CrossDesk":
            raise ValueError(f"安装包内的 CrossDesk.exe 类型错误：{path.name}")
        if (inner_version, inner_build) != (file_version, special_build):
            raise ValueError(f"安装包内外 FileVersion 或 SpecialBuild 不一致：{path.name}")


def check_windows(path, channel, match):
    if channel == "windows_installer":
        file_version, special_build, description = pe_versions(path)
        if description != "CrossDesk Installer":
            raise ValueError(f"安装包 PE 类型不是 CrossDesk Installer：{path.name}")
        check_nsis_payload(path, file_version, special_build)
    else:
        with zipfile.ZipFile(path) as archive, tempfile.TemporaryDirectory() as temp:
            members = archive.infolist()
            if sum(entry.file_size for entry in members) > SIZE_LIMIT:
                raise ValueError(f"便携包解压后超过大小上限：{path.name}")
            names = set()
            files = set()
            for entry in members:
                name = entry.filename.removesuffix("/")
                if "\\" in name or ":" in name or any(part in ("", ".", "..") for part in name.split("/")):
                    raise ValueError(f"便携包包含不安全路径：{entry.filename}")
                name = name.lower()
                if name.rsplit("/", 1)[-1] in {
                    "crossdesk_updater.exe", "crossdesk_install_files.exe", "crossdesk_unlock.dll",
                    "repair-crossdesk-service.cmd", "uninstall.exe",
                }:
                    raise ValueError(f"便携包包含安装专用或禁用文件：{entry.filename}")
                if name in names:
                    raise ValueError(f"便携包包含重复路径：{entry.filename}")
                names.add(name)
                if not entry.is_dir() and entry.file_size:
                    files.add(name)
            executables = [entry for entry in members if entry.filename.lower() == "crossdesk.exe"]
            require_windows_payload(path, files, WINDOWS_PAYLOAD)
            failed = archive.testzip()
            if failed:
                raise ValueError(f"便携包 CRC 校验失败：{failed}")
            nested = Path(temp) / "CrossDesk.exe"
            with archive.open(executables[0]) as source, nested.open("wb") as receiver:
                shutil.copyfileobj(source, receiver)
            file_version, special_build, description = pe_versions(nested)
            if description != "CrossDesk Portable":
                raise ValueError(f"便携包内部 PE 类型不是 CrossDesk Portable：{path.name}")
    tag = match["version"]
    date, _, sequence = match["build"].partition(".")
    if file_version.lstrip("vV") not in (tag, f"{tag}-{date}"):
        raise ValueError(f"FileVersion 与产物名不一致：{path.name} ({file_version})")
    build_id = special_build or f"{date}.0"
    key = version_key(tag, build_id)
    if key[4] != int(date) or (sequence and key[5] != int(sequence)):
        raise ValueError(f"SpecialBuild 与产物名不一致：{path.name} ({build_id})")
    if not special_build and file_version.lstrip("vV") == tag:
        raise ValueError(f"客户端未嵌入日期与 SpecialBuild：{path.name}")
    return {"version": tag, "build_id": build_id}, key


def parse_axml_manifest(raw):
    if len(raw) < 8 or struct.unpack_from("<H", raw, 0)[0] != 0x0003:
        raise ValueError("AndroidManifest.xml 不是有效的二进制 AXML")
    strings = []
    pos = struct.unpack_from("<H", raw, 2)[0]
    while pos + 8 <= len(raw):
        chunk_type, header_size, chunk_size = struct.unpack_from("<HHI", raw, pos)
        if chunk_size < 8 or pos + chunk_size > len(raw):
            break
        if chunk_type == 0x0001:  # RES_STRING_POOL_TYPE
            string_count, _, flags, strings_start, _ = struct.unpack_from("<IIIII", raw, pos + 8)
            utf8 = bool(flags & (1 << 8))
            offsets = struct.unpack_from(f"<{string_count}I", raw, pos + header_size)
            pool_base = pos + strings_start
            for rel in offsets:
                cursor = pool_base + rel
                if utf8:
                    length = raw[cursor]
                    cursor += 2 if (length & 0x80) else 1
                    byte_len = raw[cursor]
                    if byte_len & 0x80:
                        byte_len = ((byte_len & 0x7F) << 8) | raw[cursor + 1]
                        cursor += 2
                    else:
                        cursor += 1
                    strings.append(raw[cursor:cursor + byte_len].decode("utf-8", errors="replace"))
                else:
                    char_len = struct.unpack_from("<H", raw, cursor)[0]
                    if char_len & 0x8000:
                        char_len = ((char_len & 0x7FFF) << 16) | struct.unpack_from("<H", raw, cursor + 2)[0]
                        cursor += 4
                    else:
                        cursor += 2
                    strings.append(raw[cursor:cursor + char_len * 2].decode("utf-16-le", errors="replace"))
        elif chunk_type == 0x0102:  # RES_XML_START_ELEMENT_TYPE
            name_idx = struct.unpack_from("<i", raw, pos + 20)[0]
            elem_name = strings[name_idx] if 0 <= name_idx < len(strings) else ""
            if elem_name == "manifest":
                attr_start, attr_size, attr_count = struct.unpack_from("<HHH", raw, pos + 24)
                version_code = None
                version_name = None
                cursor = pos + header_size + attr_start
                for _ in range(attr_count):
                    if cursor + 20 > pos + chunk_size:
                        break
                    _, attr_name_idx, raw_val_idx = struct.unpack_from("<iii", raw, cursor)
                    data_type = raw[cursor + 15]
                    data_val = struct.unpack_from("<I", raw, cursor + 16)[0]
                    attr_name = strings[attr_name_idx] if 0 <= attr_name_idx < len(strings) else ""
                    if attr_name == "versionCode" and data_type in (0x10, 0x11):
                        version_code = int(data_val)
                    elif attr_name == "versionName":
                        if raw_val_idx >= 0 and raw_val_idx < len(strings):
                            version_name = strings[raw_val_idx]
                        elif data_type == 0x03 and data_val < len(strings):
                            version_name = strings[data_val]
                    cursor += attr_size
                return version_code, version_name
        pos += chunk_size
    return None, None


def read_apk_manifest(stream):
    with zipfile.ZipFile(stream) as archive:
        entries = [entry for entry in archive.infolist() if entry.filename == "AndroidManifest.xml"]
        if len(entries) != 1:
            raise ValueError("APK 必须有唯一的 AndroidManifest.xml（不可缺失或重复）")
        entry = entries[0]
        if not 1 <= entry.file_size <= APK_MANIFEST_LIMIT:
            raise ValueError("AndroidManifest.xml 解压大小超出 1 MiB 或为空")
        with archive.open(entry) as manifest:
            raw = manifest.read(APK_MANIFEST_LIMIT + 1)
        if len(raw) != entry.file_size:
            raise ValueError("AndroidManifest.xml 解压长度与 ZIP 目录不一致")
    # 确保用于版本校验的 Manifest 完整位于签名块之前。
    stream.seek(entry.header_offset + 26)
    name_size, extra_size = struct.unpack("<HH", stream.read(4))
    end = entry.header_offset + 30 + name_size + extra_size + entry.compress_size
    return raw, end


def read_apk_signing_block(stream):
    file_size = stream.seek(0, os.SEEK_END)
    tail_start = max(0, file_size - (65535 + 22 + 20))
    stream.seek(tail_start)
    tail = stream.read()
    pos = len(tail)
    while True:
        pos = tail.rfind(b"PK\x05\x06", 0, pos)
        if pos < 0:
            raise ValueError("APK 缺少有效 ZIP EOCD")
        if pos + 22 <= len(tail):
            comment_size, = struct.unpack_from("<H", tail, pos + 20)
            if pos + 22 + comment_size == len(tail):
                break
    eocd = bytearray(tail[pos:])
    disk, cd_disk, entries_on_disk, entries, cd_size, cd_start = struct.unpack_from("<4H2I", eocd, 4)
    if (disk or cd_disk or entries_on_disk != entries or not entries
            or (pos >= 20 and tail[pos - 20:pos - 16] == b"PK\x06\x07")
            or cd_start < 32 or cd_start + cd_size != tail_start + pos):
        raise ValueError("APK ZIP 中央目录或 EOCD 边界无效")

    stream.seek(cd_start - 24)
    footer = stream.read(24)
    if len(footer) != 24 or footer[8:] != b"APK Sig Block 42":
        raise ValueError("APK 缺少 v2/v3 签名块")
    size, = struct.unpack_from("<Q", footer)
    block_start = cd_start - 8 - size
    if not 24 <= size < APK_SIGNING_BLOCK_LIMIT or block_start <= 0:
        raise ValueError("APK 签名块大小无效")
    stream.seek(block_start)
    block = memoryview(stream.read(size + 8))
    if len(block) != size + 8 or struct.unpack_from("<Q", block)[0] != size:
        raise ValueError("APK 签名块首尾长度不一致")
    pairs = block[8:-24]
    schemes = {}
    while pairs:
        if len(pairs) < 12:
            raise ValueError("APK 签名块条目被截断")
        length, block_id = struct.unpack_from("<QI", pairs)
        if length < 4 or length > len(pairs) - 8:
            raise ValueError("APK 签名块条目长度无效")
        if block_id in (APK_V2, APK_V3, APK_V31):
            if block_id in schemes:
                raise ValueError("APK 含重复的 v2/v3 签名块")
            schemes[block_id] = pairs[12:8 + length]
        pairs = pairs[8 + length:]
    # 自用包还支持不认识 v3 的安卓 8 设备。
    if APK_V2 not in schemes:
        raise ValueError("APK 缺少 v2 签名块")
    return block_start, cd_start, eocd, schemes


def take_apk_field(data):
    if len(data) < 4:
        raise ValueError("APK 签名字段长度缺失")
    length, = struct.unpack_from("<I", data)
    if length > len(data) - 4:
        raise ValueError("APK 签名字段越过边界")
    return data[4:4 + length], data[4 + length:]


def apk_fields(data):
    while data:
        field, data = take_apk_field(data)
        yield field


def apk_algorithm_records(data):
    records = {}
    for field in apk_fields(data):
        if len(field) < 4:
            raise ValueError("APK 缺少签名算法编号")
        algorithm, = struct.unpack_from("<I", field)
        value, tail = take_apk_field(field[4:])
        if not value or tail or algorithm in records:
            raise ValueError("APK 签名算法记录为空、重复或包含多余数据")
        records[algorithm] = value
    return records


def apk_content_digest(stream, block_start, cd_start, eocd, algorithm):
    # 三段分别从 1 MiB 边界开始切块；EOCD 使用签名块起点替换中央目录偏移。
    chunk_size = 1024 * 1024
    cd_size, = struct.unpack_from("<I", eocd, 12)
    normalized_eocd = eocd[:]
    struct.pack_into("<I", normalized_eocd, 16, block_start)
    sections = ((0, block_start), (cd_start, cd_size))
    chunk_count = 1 + sum((length + chunk_size - 1) // chunk_size for _, length in sections)
    combined = hashlib.new(algorithm, struct.pack("<BI", 0x5A, chunk_count))

    def add_chunk(data):
        digest = hashlib.new(algorithm, struct.pack("<BI", 0xA5, len(data)))
        digest.update(data)
        combined.update(digest.digest())

    for start, length in sections:
        stream.seek(start)
        while length:
            count = min(length, chunk_size)
            data = stream.read(count)
            if len(data) != count:
                raise ValueError("APK 受保护区段被截断")
            add_chunk(data)
            length -= count
    add_chunk(normalized_eocd)
    return combined.digest()


def verify_apk_python(stream, block_start, cd_start, eocd, schemes):
    from cryptography import x509
    from cryptography.exceptions import InvalidSignature, UnsupportedAlgorithm
    from cryptography.hazmat.primitives import hashes, serialization
    from cryptography.hazmat.primitives.asymmetric import dsa, ec, padding, rsa

    if APK_V31 in schemes:
        raise ValueError("Python 验签不支持 APK v3.1 轮换证书")
    # v2/v3 分块摘要算法；发布只接受每一种声明的算法都能做真实验证。
    algorithms = {
        0x0101: ("sha256", hashes.SHA256, rsa.RSAPublicKey, "pss"),
        0x0102: ("sha512", hashes.SHA512, rsa.RSAPublicKey, "pss"),
        0x0103: ("sha256", hashes.SHA256, rsa.RSAPublicKey, "pkcs1"),
        0x0104: ("sha512", hashes.SHA512, rsa.RSAPublicKey, "pkcs1"),
        0x0201: ("sha256", hashes.SHA256, ec.EllipticCurvePublicKey, "ecdsa"),
        0x0202: ("sha512", hashes.SHA512, ec.EllipticCurvePublicKey, "ecdsa"),
        0x0301: ("sha256", hashes.SHA256, dsa.DSAPublicKey, "dsa"),
    }
    fingerprints = set()
    content = {}
    for scheme, block in schemes.items():
        signers, tail = take_apk_field(block)
        if not signers or tail:
            raise ValueError("APK 签名块缺少有效签名者")
        sdk_ranges = []
        for signer in apk_fields(signers):
            signed, signer = take_apk_field(signer)
            if scheme == APK_V3:
                if len(signer) < 8:
                    raise ValueError("APK v3 缺少签名者 SDK 范围")
                minimum, maximum = struct.unpack_from("<II", signer)
                if not 1 <= minimum <= maximum <= 0x7FFFFFFF:
                    raise ValueError("APK v3 签名者 SDK 范围无效")
                if any(minimum <= high and maximum >= low for low, high in sdk_ranges):
                    raise ValueError("APK v3 签名者 SDK 范围重叠")
                sdk_ranges.append((minimum, maximum))
                signer = signer[8:]
            signatures, signer = take_apk_field(signer)
            public_key, tail = take_apk_field(signer)
            signatures = apk_algorithm_records(signatures)
            if not signatures or not public_key or tail:
                raise ValueError("APK 签名者缺少签名或公钥")
            try:
                key = serialization.load_der_public_key(bytes(public_key))
                for algorithm, signature in signatures.items():
                    if algorithm not in algorithms:
                        raise ValueError(f"Python 验签不支持 APK 签名算法 0x{algorithm:04x}")
                    _, hash_type, key_type, method = algorithms[algorithm]
                    if not isinstance(key, key_type):
                        raise ValueError("APK 公钥类型与签名算法不匹配")
                    sha = hash_type()
                    if method == "pss":
                        args = (padding.PSS(mgf=padding.MGF1(sha), salt_length=sha.digest_size), sha)
                    elif method == "pkcs1":
                        args = (padding.PKCS1v15(), sha)
                    elif method == "ecdsa":
                        args = (ec.ECDSA(sha),)
                    else:
                        args = (sha,)
                    key.verify(bytes(signature), bytes(signed), *args)
            except (InvalidSignature, UnsupportedAlgorithm) as error:
                raise ValueError("APK 签名块密码学验签失败") from error

            digests, fields = take_apk_field(signed)
            certificates, fields = take_apk_field(fields)
            if scheme == APK_V3:
                if len(fields) < 8 or struct.unpack_from("<II", fields) != (minimum, maximum):
                    raise ValueError("APK v3 SDK 范围与签名数据不一致")
                fields = fields[8:]
            attrs, tail = take_apk_field(fields)
            # apksig 的 v2 签名数据可在末尾含额外的零长度字段。
            if tail and (scheme != APK_V2 or tail != b"\0" * 4):
                raise ValueError("APK 签名数据包含多余字段")
            for attr in apk_fields(attrs):
                if len(attr) < 4:
                    raise ValueError("APK 签名属性被截断")
                attr_id, = struct.unpack_from("<I", attr)
                if scheme == APK_V2 and attr_id == 0xBEEFF00D:
                    if len(attr) != 8 or (struct.unpack_from("<I", attr, 4)[0] == 3 and APK_V3 not in schemes):
                        raise ValueError("APK 签名块缺少声明的 v3 签名")
                if scheme == APK_V3 and attr_id in (0x3BA06F8C, 0x559F8B02):
                    raise ValueError("Python 验签不支持 APK v3 证书轮换属性")

            leaf = None
            for certificate in apk_fields(certificates):
                parsed = x509.load_der_x509_certificate(bytes(certificate))
                if leaf is None:
                    leaf = parsed
            if leaf is None or leaf.public_key().public_bytes(
                serialization.Encoding.DER, serialization.PublicFormat.SubjectPublicKeyInfo
            ) != public_key:
                raise ValueError("APK 签名公钥与首个 X.509 证书不一致")
            fingerprints.add(leaf.fingerprint(hashes.SHA256()).hex())
            digests = apk_algorithm_records(digests)
            if list(digests) != list(signatures):
                raise ValueError("APK 摘要与签名算法列表不一致")
            for algorithm, digest in digests.items():
                hash_name = algorithms[algorithm][0]
                if hash_name not in content:
                    content[hash_name] = apk_content_digest(stream, block_start, cd_start, eocd, hash_name)
                if content[hash_name] != digest:
                    raise ValueError("APK 内容摘要与签名数据不一致")
    if len(fingerprints) != 1:
        raise ValueError("CrossDesk APK 各签名必须使用同一张证书")
    return fingerprints.pop()


def verify_apk_with_sdk(path):
    java_name = "java.exe" if os.name == "nt" else "java"
    java_home = os.getenv("JAVA_HOME")
    java = Path(java_home) / "bin" / java_name if java_home else None
    if java is None or not java.is_file():
        found = shutil.which(java_name)
        java = Path(found) if found else None
    if java is not None:
        java = java.resolve()
    if java is None or (os.name == "nt" and java.suffix.lower() != ".exe"):
        raise ValueError("APK 未验签：需要 Python cryptography 或原生 Java 与 SDK 的 apksigner.jar")
    roots = [os.getenv("ANDROID_SDK_ROOT"), os.getenv("ANDROID_HOME")]
    if os.getenv("LOCALAPPDATA"):
        roots.append(Path(os.environ["LOCALAPPDATA"]) / "Android" / "Sdk")
    for root in filter(None, roots):
        jars = sorted((Path(root) / "build-tools").glob("*/lib/apksigner.jar"), reverse=True)
        if jars:
            jar = jars[0]
            break
    else:
        raise ValueError("APK 未验签：找不到 SDK build-tools 中的 apksigner.jar")
    report = subprocess.check_output(
        [str(java), "-jar", str(jar.resolve()), "verify", "--verbose", "--print-certs", "-Werr", str(path)],
        encoding="utf-8", errors="replace",
    )
    if not re.search(r"^Verified using v2 scheme [^\r\n]*: true\r?$", report, re.MULTILINE):
        raise ValueError("SDK 验签未确认 APK v2 签名")
    fingerprints = re.findall(r"^Signer #\d+ certificate SHA-256 digest: ([0-9a-fA-F]{64})\r?$", report, re.MULTILINE)
    if len(fingerprints) != 1:
        raise ValueError("CrossDesk APK 必须有唯一的签名证书指纹")
    return fingerprints[0].lower()


def check_android(path, match, expected_cert_sha256):
    code = int(match["code"])
    if not 1 <= code <= 2100000000:
        raise ValueError(f"APK versionCode 超出范围：{path.name}")
    with path.open("rb") as stream:
        axml, manifest_end = read_apk_manifest(stream)
        layout = read_apk_signing_block(stream)
        if manifest_end > layout[0]:
            raise ValueError("AndroidManifest.xml 超出 APK 签名保护范围")
        try:
            fingerprint = verify_apk_python(stream, *layout)
        except ImportError:
            fingerprint = verify_apk_with_sdk(path)
    if fingerprint != expected_cert_sha256:
        raise ValueError(f"APK 签名证书 SHA-256 不匹配：{fingerprint}")
    parsed_code, parsed_name = parse_axml_manifest(axml)
    if (parsed_code, parsed_name) != (code, match["version"]):
        raise ValueError(
            f"APK versionCode/versionName 与产物名不一致：{path.name} ({parsed_code}, {parsed_name})"
        )
    print(f"APK 密码学验签通过，证书 SHA-256：{fingerprint}")
    return {"version_name": match["version"], "version_code": code}, (code,)


def recognize(path, channel):
    if channel == "android_arm64":
        return ANDROID.fullmatch(path.name)
    match = WINDOWS.fullmatch(path.name)
    is_portable = channel == "windows_portable"
    if match and bool(match["portable"]) == is_portable and match["extension"] == ("zip" if is_portable else "exe"):
        return match
    return None


def inspect_local(path, channel, notes, expected_android_cert_sha256=ANDROID_CERT_SHA256):
    match = recognize(path, channel)
    if not match or not path.is_file() or len(path.name) > 200:
        raise ValueError(f"{channel} 产物不存在或命名不合法：{path}")
    before = path.stat()
    if not 1 <= before.st_size <= SIZE_LIMIT:
        raise ValueError(f"产物大小不合法：{path.name}")
    if channel == "android_arm64":
        version, key = check_android(path, match, expected_android_cert_sha256)
    else:
        version, key = check_windows(path, channel, match)
    digest = hashlib.sha256()
    size = 0
    with path.open("rb") as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(block)
            size += len(block)
    after = path.stat()
    if size != before.st_size or (after.st_size, after.st_mtime_ns) != (before.st_size, before.st_mtime_ns):
        raise ValueError(f"检查期间产物发生变化：{path.name}")
    sha = digest.hexdigest()
    sidecar = path.with_name(path.name + ".sha256")
    if sidecar.is_file():
        words = sidecar.read_text(encoding="utf-8-sig").split()
        if not words or words[0].lower() != sha:
            raise ValueError(f"SHA-256 旁证不匹配：{sidecar.name}")
    return {**version, "file_name": path.name, "url": PREFIX + path.name, "sha256": sha,
            "size": size, "notes": notes}, key


def no_duplicate_keys(pairs):
    result = {}
    for key, value in pairs:
        if key in result:
            raise ValueError(f"清单含重复字段：{key}")
        result[key] = value
    return result


def read_manifest(raw):
    if raw is None:
        return {}
    if len(raw) > MANIFEST_LIMIT:
        raise ValueError("现网清单超过 64 KiB")
    data = json.loads(raw.decode("utf-8"), object_pairs_hook=no_duplicate_keys)
    if not isinstance(data, dict) or type(data.get("schema_version")) is not int or data["schema_version"] != 1:
        raise ValueError("现网清单 schema_version 无效")
    timestamp = dt.datetime.fromisoformat(data["published_at"])
    if timestamp.tzinfo is None:
        raise ValueError("现网清单时间必须包含时区")
    for channel in CHANNELS:
        item = data.get(channel)
        if item is None:
            continue
        name = item["file_name"]
        if (not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9._-]{0,199}", name) or ".." in name
                or not name.endswith(dict(zip(CHANNELS, (".exe", ".zip", ".apk")))[channel])
                or item["url"] != PREFIX + name or not re.fullmatch(r"[0-9a-f]{64}", item["sha256"])
                or type(item["size"]) is not int or not 1 <= item["size"] <= SIZE_LIMIT
                or not valid_notes(item["notes"])):
            raise ValueError(f"现网 {channel} 清单条目无效")
        item_key(channel, item)
    return data


def item_key(channel, item):
    if channel == "android_arm64":
        code = item["version_code"]
        if type(code) is not int or not 1 <= code <= 2100000000 or not isinstance(item["version_name"], str):
            raise ValueError("现网安卓版本字段无效")
        return (code,)
    return version_key(item["version"], item["build_id"])


def check_replacement(channel, old, item, key, allow_downgrade):
    previous = item_key(channel, old) if old else None
    if previous is not None and key < previous and not allow_downgrade:
        raise ValueError(f"{channel} 版本回退：{previous} → {key}")
    if previous == key and (channel == "android_arm64" or old["sha256"] != item["sha256"]):
        raise ValueError(f"{channel} 已使用此构建号，必须使用新构建号")
    return previous


def valid_notes(notes):
    return isinstance(notes, str) and len(notes.encode("utf-8")) <= 4096 and all(
        ord(char) >= 32 and ord(char) != 127 or char in "\r\n\t" for char in notes
    )


class NoRedirect(urllib.request.HTTPRedirectHandler):
    def redirect_request(self, request, fp, code, message, headers, new_url):
        return None


def verify_public(expected):
    opener = urllib.request.build_opener(urllib.request.HTTPSHandler(context=ssl.create_default_context()), NoRedirect)
    manifest = urllib.request.Request(PREFIX + "version.json", headers={"Cache-Control": "no-cache"})
    with opener.open(manifest, timeout=15) as response:
        actual = response.read(MANIFEST_LIMIT + 1)
        if response.status != 200 or actual != expected:
            raise ValueError("公网清单与已切换的清单不同")
    for channel in CHANNELS:
        item = read_manifest(actual).get(channel)
        if item is None:
            continue
        last = min(63, item["size"] - 1)
        request = urllib.request.Request(item["url"], headers={"Range": f"bytes=0-{last}"})
        with opener.open(request, timeout=15) as response:
            if (response.status != 206 or response.headers.get("Content-Range") != f"bytes 0-{last}/{item['size']}"
                    or len(response.read(last + 2)) != last + 1):
                raise ValueError(f"公网分段下载校验失败：{item['file_name']}")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--release-dir", type=Path, default=RELEASE_DIR)
    parser.add_argument("--win-installer", type=Path)
    parser.add_argument("--win-portable", type=Path)
    parser.add_argument("--android-apk", type=Path)
    parser.add_argument("--auto-latest", action="store_true")
    notes = parser.add_mutually_exclusive_group()
    notes.add_argument("--notes", default="")
    notes.add_argument("--notes-file", type=Path)
    parser.add_argument("--identity-file", type=Path, default=os.getenv("CROSSDESK_OTA_SSH_KEY"))
    parser.add_argument("--dry-run", action="store_true")
    parser.add_argument("--allow-downgrade", action="store_true")
    parser.add_argument("--rollback", action="store_true")
    parser.add_argument("--yes", action="store_true")
    args = parser.parse_args()
    release_dir = args.release_dir.resolve()
    paths = dict(zip(CHANNELS, (args.win_installer, args.win_portable, args.android_apk)))
    specified = any(paths.values())
    if (args.auto_latest and specified) or (args.rollback and (specified or args.auto_latest or args.dry_run)):
        parser.error("自动挑选、指定产物及回滚必须分开执行")
    if not args.rollback and not (specified or args.auto_latest):
        parser.error("请指定至少一个产物或 --auto-latest")

    ssh_options = ["-o", "BatchMode=yes", "-o", "StrictHostKeyChecking=yes"]
    if args.identity_file:
        ssh_options += ["-i", str(args.identity_file.expanduser().resolve())]

    def remote(action, *arguments):
        command = "python3 -c " + shlex.quote(REMOTE) + " " + shlex.join((action, *arguments))
        return subprocess.check_output(["ssh", *ssh_options, TARGET, command])

    def confirmed():
        return args.yes or input("确认执行以上操作？输入 y 继续：").strip().lower() == "y"

    if args.rollback:
        print("恢复已经保存的上一版清单，现有安装包保留。")
        if confirmed():
            verify_public(base64.b64decode(remote("rollback")))
            print("已原子回滚，公网自检通过。")
        return

    if args.auto_latest:
        candidates = list(release_dir.iterdir())
        for channel in CHANNELS:
            ranked = []
            for candidate in candidates:
                match = recognize(candidate, channel)
                if match and candidate.is_file():
                    key = (int(match["code"]),) if channel == "android_arm64" else version_key(match["version"], match["build"])
                    ranked.append((key, candidate.name, candidate))
            if ranked:
                paths[channel] = max(ranked)[2]
    if not any(paths.values()):
        raise ValueError("目录中没有匹配的产物")
    notes = args.notes_file.read_text(encoding="utf-8-sig") if args.notes_file else args.notes
    if not valid_notes(notes):
        raise ValueError("更新说明须为 4096 字节以内的 UTF-8 纯文本")

    selected = {}
    for channel, path in paths.items():
        if path:
            if not path.is_absolute():
                path = release_dir / path
            item, key = inspect_local(path.resolve(), channel, notes)
            selected[channel] = (path.resolve(), item, key)

    snapshot = None
    existing = []
    if not args.dry_run:
        requested = [{key: item[key] for key in ("file_name", "size", "sha256")}
                     for _, item, _ in selected.values()]
        info = json.loads(remote("inspect", json.dumps(requested, separators=(",", ":"))))
        snapshot = base64.b64decode(info["live"]) if info["live"] is not None else None
        existing = info["existing"]
    current = read_manifest(snapshot)
    manifest = {"schema_version": 1, "published_at": dt.datetime.now().astimezone().isoformat(timespec="seconds")}
    for channel in CHANNELS:
        old = current.get(channel)
        manifest[channel] = old
        if channel not in selected:
            continue
        _, item, key = selected[channel]
        previous = check_replacement(channel, old, item, key, args.allow_downgrade)
        manifest[channel] = item
        transfer = "跳过已核对包" if item["file_name"] in existing else "上传"
        print(f"{channel}: {previous} → {key} | {item['file_name']} | {item['size']} B | {item['sha256'][:16]} | {transfer}")
    raw = (json.dumps(manifest, ensure_ascii=False, indent=2) + "\n").encode("utf-8")
    if len(raw) > MANIFEST_LIMIT:
        raise ValueError("生成的清单超过 64 KiB")
    if args.dry_run:
        print("离线预演，未指定的通道仅在实际发布时从现网继承。")
        print(raw.decode("utf-8"), end="")
        return
    if not confirmed():
        return

    stage = uuid.uuid4().hex
    remote("prepare", stage)
    remote_dir = f"{TARGET}:/opt/crossdesk-ota/releases/.upload/{stage}"
    try:
        staged = {"schema_version": 1}
        for channel, (path, item, _) in selected.items():
            if item["file_name"] not in existing:
                subprocess.run(["scp", *ssh_options, str(path), f"{remote_dir}/{item['file_name']}.part"], check=True)
                staged[channel] = {key: item[key] for key in ("file_name", "size", "sha256")}
        remote("preflight", stage, json.dumps(staged, separators=(",", ":")))
        with tempfile.TemporaryDirectory() as temp:
            manifest_file = Path(temp) / "version.json.tmp"
            manifest_file.write_bytes(raw)
            subprocess.run(["scp", *ssh_options, str(manifest_file), f"{remote_dir}/version.json.tmp"], check=True)
        expected = hashlib.sha256(snapshot).hexdigest() if snapshot is not None else "-"
        remote("commit", stage, expected, hashlib.sha256(raw).hexdigest())
    finally:
        try:
            remote("cleanup", stage)
        except (OSError, subprocess.CalledProcessError):
            print(f"未能清理本次 .upload/{stage}，请检查远端暂存目录。", file=sys.stderr)
    print("远端已原子切换清单，正在进行公网自检。")
    verify_public(raw)
    print("公网 HTTPS 清单与分段下载自检通过。")


if __name__ == "__main__":
    try:
        main()
    except subprocess.CalledProcessError as error:
        sys.exit(f"外部命令 {error.cmd[0]} 失败（退出码 {error.returncode}）。")
    except (OSError, ValueError, KeyError, TypeError, zipfile.BadZipFile, struct.error, EOFError) as error:
        sys.exit(f"OTA 发布流程停止：{error}")
