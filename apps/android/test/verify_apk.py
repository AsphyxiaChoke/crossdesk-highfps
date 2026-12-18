#!/usr/bin/env python3
"""检查 APK 包身份、原生库对齐和离线构建资料。"""
from pathlib import Path
import argparse
import json
import re
import struct
import subprocess
import zipfile


ANDROID = Path(__file__).resolve().parents[1]
FORK = 'https://github.com/AsphyxiaChoke/crossdesk-highfps'
OFFICIAL_PACKAGE = 'cn.crossdesk.mobile'
PERSONAL_PACKAGE = 'io.github.asphyxiachoke.crossdesk.personal'
MINIRTC = 'https://github.com/kunkundi/minirtc'
OTA_PROVIDER = 'cn.crossdesk.mobile.PersonalUpdateApkProvider'
OTA_PERMISSION = 'android.permission.REQUEST_INSTALL_PACKAGES'
FORBIDDEN_DEX_URL = re.compile(
    rb'(?:version[.]|downloads[.]|https?://(?:www[.])?)crossdesk[.]cn'
    rb'|http://8[.]138[.]201[.]116', re.IGNORECASE)


def verify_package_version(badging, version_name, version_code, application_id=OFFICIAL_PACKAGE):
    package = next((line for line in badging.splitlines() if line.startswith('package: ')), '')
    attributes = dict(re.findall(r"(\w+)='([^']*)'", package))
    expected = {'name': application_id, 'versionName': version_name, 'versionCode': str(version_code)}
    for key, value in expected.items():
        if attributes.get(key) != value:
            raise ValueError(f'Unexpected APK {key}: expected {value!r}, got {attributes.get(key)!r}')


def verify_ota_manifest(xmltree, application_id):
    """核对编译后的声明及其所属父元素，拒绝仅出现在其他组件的同名属性。"""
    stack = []
    permissions = []
    providers = []
    for line in xmltree.splitlines():
        element = re.match(r'^(\s*)E: ([\w-]+)\b', line)
        if element:
            indent = len(element[1])
            while stack and stack[-1][0] >= indent:
                stack.pop()
            attributes = {}
            stack.append((indent, element[2], attributes))
            path = [entry[1] for entry in stack]
            if path == ['manifest', 'uses-permission']:
                permissions.append(attributes)
            elif path == ['manifest', 'application', 'provider']:
                providers.append(attributes)
            continue
        attr = re.match(r'^\s*A: (?:android:|http://schemas[.]android[.]com/apk/res/android:)'
                        r'(\w+)(?:\([^)]*\))?=(.*)$', line)
        if attr and stack:
            quoted = re.match(r'^"([^"]*)"', attr[2])
            value = quoted[1] if quoted else attr[2].strip()
            stack[-1][2][attr[1]] = value
    if not any(entry.get('name') == OTA_PERMISSION for entry in permissions):
        raise ValueError('APK is missing REQUEST_INSTALL_PACKAGES')
    expected_authority = f'{application_id}.ota.fileprovider'
    ota = [entry for entry in providers if entry.get('name') == OTA_PROVIDER]
    if len(ota) != 1 or ota[0].get('authorities') != expected_authority:
        raise ValueError(f'APK must declare {OTA_PROVIDER} with authority {expected_authority}')
    if (ota[0].get('exported') not in ('false', '(type 0x12)0x0') or
            ota[0].get('grantUriPermissions') not in ('true', '(type 0x12)0xffffffff')):
        raise ValueError('OTA provider must be private and grant individual URI permissions')


def verify_ota_dex(archive):
    dex = [name for name in archive.namelist() if re.fullmatch(r'classes\d*\.dex', name)]
    if not dex:
        raise ValueError('APK contains no application DEX')
    origin = endpoint = False
    for name in dex:
        data = archive.read(name)
        if FORBIDDEN_DEX_URL.search(data):
            raise ValueError(f'{name} references a forbidden update URL')
        origin |= b'https://8.138.201.116' in data
        endpoint |= b'/crossdesk-releases/version.json' in data
    if not (origin and endpoint):
        raise ValueError('Missing personal HTTPS OTA origin or manifest path')


def verify_notice_asset(archive, asset, notices_dir):
    content = archive.read(f'assets/{asset}').decode('utf-8').replace('\r\n', '\n').replace('\r', '\n')
    if not content.strip():
        raise ValueError(f'Empty bundled notice: {asset}')
    if notices_dir is not None and content != (notices_dir / asset).read_text(encoding='utf-8'):
        raise ValueError(f'Bundled notice differs from generated content: {asset}')
    return content


def verify(path, source_revision=None, minirtc_revision=None, notices_dir=None, personal=False):
    with zipfile.ZipFile(path) as archive, open(path, 'rb') as raw:
        libraries = [i for i in archive.infolist() if i.filename.endswith('.so')]
        if [i.filename for i in libraries] != ['lib/arm64-v8a/libcrossdesk_android.so']:
            raise ValueError('APK must contain exactly the arm64 native controller library')
        library = libraries[0]
        data = archive.read(library)
        if data[:6] != b'\x7fELF\x02\x01' or struct.unpack_from('<H', data, 18)[0] != 183:
            raise ValueError('Native library is not little-endian ELF64 AArch64')
        offset = struct.unpack_from('<Q', data, 32)[0]
        size, count = struct.unpack_from('<HH', data, 54)
        segments = [struct.unpack_from('<IIQQQQQQ', data, offset + i * size) for i in range(count)]
        loads = [s for s in segments if s[0] == 1]
        if not loads or any(s[7] < 16384 or (s[2] - s[3]) % 16384 for s in loads):
            raise ValueError('ELF PT_LOAD segments must be aligned to at least 16 KB')
        if library.compress_type != zipfile.ZIP_STORED:
            raise ValueError('Native library must be stored uncompressed')
        raw.seek(library.header_offset + 26)
        name, extra = struct.unpack('<HH', raw.read(4))
        if (library.header_offset + 30 + name + extra) % 16384:
            raise ValueError('APK native library entry is not 16 KB aligned')
        if not personal:
            if archive.read('assets/PRIVACY.md') != (ANDROID.parents[1] / 'PRIVACY.md').read_bytes():
                raise ValueError('Missing or outdated bundled privacy policy')
            source = json.loads(archive.read('assets/SourceMetadata.json'))
            if source['schemaVersion'] != 1 or len(source['revision']) != 40:
                raise ValueError('Missing source revision')
            for document in source['buildDocuments']:
                if not archive.read('assets/' + document['asset']):
                    raise ValueError('Missing source build instructions')
            print(f'PASS: {Path(path).name}: arm64, 16 KB ELF/ZIP alignment, privacy policy and source metadata')
            return
        # 只统一换行符，仍逐字符比较整份隐私政策。
        policy = archive.read('assets/PRIVACY.md').decode('utf-8').replace('\r\n', '\n').replace('\r', '\n')
        if policy != (ANDROID / '隐私政策.md').read_text(encoding='utf-8'):
            raise ValueError('Missing or outdated bundled Android privacy policy')
        verify_ota_dex(archive)
        source = json.loads(verify_notice_asset(archive, 'SourceMetadata.json', notices_dir))
        revision = source['revision']
        if source['schemaVersion'] != 1 or not re.fullmatch(r'[0-9a-f]{40}', revision):
            raise ValueError('Missing source revision')
        if source_revision is not None or minirtc_revision is not None:
            if source.get('isModified') is not False:
                raise ValueError('APK source must be from a clean checkout')
            if (source.get('sourceURL') != f'{FORK}/tree/{revision}' or
                    source.get('buildInstructionsURL') != f'{FORK}/blob/{revision}/apps/android/README.md'):
                raise ValueError('APK source URLs do not point to the fork revision')
        if source_revision is not None and revision != source_revision:
            raise ValueError(f'Unexpected APK source revision: expected {source_revision}, got {revision}')
        if minirtc_revision is not None:
            commit = source.get('miniRTCRevision', '')
            if commit != minirtc_revision or not re.fullmatch(r'[0-9a-f]{40}', commit):
                raise ValueError(f'Unexpected APK MiniRTC commit: expected {minirtc_revision}, got {commit}')
            if source.get('miniRTCSourceURL') != f'{MINIRTC}/tree/{commit}':
                raise ValueError('APK MiniRTC source URL does not point to the official gitlink commit')
        build_documents = source['buildDocuments']
        if not build_documents:
            raise ValueError('Missing source build instructions')
        if notices_dir is not None and len({document['asset'] for document in build_documents}) < 6:
            raise ValueError('APK must contain at least six distinct build documents')
        for document in build_documents:
            verify_notice_asset(archive, document['asset'], notices_dir)
        components = json.loads(verify_notice_asset(archive, 'ThirdPartyLicenses.json', notices_dir))['components']
        verify_notice_asset(archive, 'THIRD_PARTY_NOTICES.txt', notices_dir)
        if not components:
            raise ValueError('Missing components in bundled license index')
        for component in components:
            documents = component['documents']
            if not documents:
                raise ValueError(f"Missing license documents for {component['id']}")
            for document in documents:
                verify_notice_asset(archive, document['asset'], notices_dir)
    print(f'PASS: {Path(path).name}: arm64, 16 KB ELF/ZIP alignment, privacy policy, DEX URLs, source metadata and offline notices')


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('apk', type=Path)
    parser.add_argument('--aapt2', type=Path)
    parser.add_argument('--version-name')
    parser.add_argument('--version-code', type=int)
    parser.add_argument('--application-id', help='Package expected in aapt2 badging (default: cn.crossdesk.mobile)')
    parser.add_argument('--source-revision', help='Expected full Git commit of a clean build')
    parser.add_argument('--minirtc-revision', help='Expected full MiniRTC gitlink commit')
    parser.add_argument('--notices-dir', type=Path, help='Generated notices directory for exact content validation')
    args = parser.parse_args()
    application_id = args.application_id or OFFICIAL_PACKAGE
    personal = application_id == PERSONAL_PACKAGE
    if personal and any(value is None for value in (args.source_revision, args.minirtc_revision)):
        parser.error('Personal verification requires --source-revision and --minirtc-revision')
    if any(value is not None for value in (args.aapt2, args.version_name, args.version_code, args.application_id)):
        if any(value is None for value in (args.aapt2, args.version_name, args.version_code)):
            parser.error('--aapt2, --version-name and --version-code must be supplied together')
        badging = subprocess.check_output([str(args.aapt2), 'dump', 'badging', str(args.apk)], encoding='utf-8')
        verify_package_version(badging, args.version_name, args.version_code, application_id)
        resources = subprocess.check_output([str(args.aapt2), 'dump', 'resources', str(args.apk)], encoding='utf-8')
        host = '8.138.201.116' if personal else 'api.crossdesk.cn'
        if not re.search(r'string/default_signaling_host\s+\(\) "' + re.escape(host) + '"', resources):
            raise ValueError(f'Unexpected default signaling host: expected {host}')
        xmltree = subprocess.check_output([str(args.aapt2), 'dump', 'xmltree', '--file', 'AndroidManifest.xml',
                                           str(args.apk)], encoding='utf-8')
        if personal:
            verify_ota_manifest(xmltree, application_id)
            print(f'PASS: {args.apk.name}: private OTA provider, URI grant and install permission')
        elif OTA_PERMISSION in xmltree or OTA_PROVIDER in xmltree:
            raise ValueError('Official configuration must not declare OTA install permission or provider')
        print(f'PASS: {args.apk.name}: versionName={args.version_name}, versionCode={args.version_code}')
    verify(args.apk, args.source_revision, args.minirtc_revision, args.notices_dir, personal)
