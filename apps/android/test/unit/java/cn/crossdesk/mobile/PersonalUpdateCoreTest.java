package cn.crossdesk.mobile;

import org.json.JSONException;
import org.json.JSONObject;
import org.junit.Rule;
import org.junit.Test;
import org.junit.rules.TemporaryFolder;

import java.io.BufferedReader;
import java.io.File;
import java.io.IOException;
import java.io.InputStream;
import java.io.InputStreamReader;
import java.io.OutputStream;
import java.net.InetAddress;
import java.nio.file.Files;
import java.security.KeyStore;
import java.security.cert.CertificateFactory;
import java.util.ArrayDeque;
import java.util.Arrays;
import java.util.Queue;
import java.util.concurrent.ExecutorService;
import java.util.concurrent.Executors;
import java.util.concurrent.Future;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicInteger;
import javax.net.ssl.HttpsURLConnection;
import javax.net.ssl.KeyManagerFactory;
import javax.net.ssl.SSLContext;
import javax.net.ssl.SSLException;
import javax.net.ssl.SSLServerSocket;
import javax.net.ssl.SSLSocket;
import javax.net.ssl.SSLSocketFactory;
import javax.net.ssl.TrustManagerFactory;

import static cn.crossdesk.mobile.PersonalUpdateManifest.DEFAULT_ORIGIN;
import static cn.crossdesk.mobile.PersonalUpdateManifest.MANIFEST_PATH;
import static cn.crossdesk.mobile.PersonalUpdateManifest.RELEASE_PATH;
import static java.nio.charset.StandardCharsets.US_ASCII;
import static java.nio.charset.StandardCharsets.UTF_8;
import static org.junit.Assert.*;

public class PersonalUpdateCoreTest {
    private static final String APK = "personal-1.7.8-b11.apk";
    private static final byte[] BODY = "fixture APK bytes".getBytes(UTF_8);
    private static final String HASH = "a1054cbb3fac6e4521d2d0044e9ffc073bb99143289d52429efda525f49fc96d";
    private static final PersonalUpdateClient.ProgressListener NO_PROGRESS = new PersonalUpdateClient.ProgressListener() {
        @Override public void downloaded(long bytes) {}
        @Override public void verifying() {}
    };
    @Rule public final TemporaryFolder temporary = new TemporaryFolder();

    @Test public void comparesOnlyStrictlyGreaterBuildCode() throws Exception {
        var parsed = parse(manifest(DEFAULT_ORIGIN));
        assertEquals("1.7.8", parsed.versionName);
        assertEquals(11L, parsed.versionCode);
        assertTrue(PersonalUpdateManifest.isNewer(10, parsed));
        assertFalse(PersonalUpdateManifest.isNewer(11, parsed));
        assertFalse(PersonalUpdateManifest.isNewer(12, parsed));
        assertFalse(PersonalUpdateManifest.isNewer(0, parsed));
        assertTrue(PersonalUpdateManifest.isNewer(10, parse(change("version_name", "0.0.1"))));
    }

    @Test public void b12UpgradesToUnpatchedB13AndB13IsAlreadyCurrent() throws Exception {
        JSONObject json = manifest(DEFAULT_ORIGIN);
        JSONObject android = json.getJSONObject("android_arm64");
        String oldName = "crossdesk-android-arm64-personal-v1.7.9-1-20261211-b12-66a6ba930f3d.apk";
        android.put("version_name", "1.7.9-1").put("version_code", 12)
                .put("file_name", oldName).put("url", DEFAULT_ORIGIN + RELEASE_PATH + oldName);
        var installed = parse(json);
        String newName = "crossdesk-android-arm64-personal-v1.7.10-20261214-b13-0123456789ab.apk";
        android.put("version_name", "1.7.10").put("version_code", 13)
                .put("file_name", newName).put("url", DEFAULT_ORIGIN + RELEASE_PATH + newName);
        var release = parse(json);
        assertEquals("1.7.10", release.versionName);
        assertTrue(PersonalUpdateManifest.isNewer(installed.versionCode, release));
        assertFalse(PersonalUpdateManifest.isNewer(release.versionCode, release));
    }

    @Test public void b13UpgradesToUnpatchedB14AndB14IsAlreadyCurrent() throws Exception {
        JSONObject json = manifest(DEFAULT_ORIGIN);
        JSONObject android = json.getJSONObject("android_arm64");
        String oldName = "crossdesk-android-arm64-personal-v1.7.10-20261214-b13-b3a70f469372.apk";
        android.put("version_name", "1.7.10").put("version_code", 13)
                .put("file_name", oldName).put("url", DEFAULT_ORIGIN + RELEASE_PATH + oldName);
        var installed = parse(json);
        String newName = "crossdesk-android-arm64-personal-v1.7.12-20261216-b14-0123456789ab.apk";
        android.put("version_name", "1.7.12").put("version_code", 14)
                .put("file_name", newName).put("url", DEFAULT_ORIGIN + RELEASE_PATH + newName);
        var release = parse(json);
        assertEquals("1.7.12", release.versionName);
        assertTrue(PersonalUpdateManifest.isNewer(installed.versionCode, release));
        assertFalse(PersonalUpdateManifest.isNewer(release.versionCode, release));
        assertFalse(PersonalUpdateManifest.isNewer(release.versionCode, installed));
    }

    @Test public void patchedB15UpgradesB14OnlyWhenBuildNumberIncreases() throws Exception {
        JSONObject json = manifest(DEFAULT_ORIGIN);
        String apk = "crossdesk-android-arm64-personal-v1.7.13-1-20261218-b15-0123456789ab.apk";
        json.getJSONObject("android_arm64").put("version_name", "1.7.13-1").put("version_code", 15)
                .put("file_name", apk).put("url", DEFAULT_ORIGIN + RELEASE_PATH + apk);
        var release = parse(json);
        assertEquals("1.7.13-1", release.versionName);
        assertTrue(PersonalUpdateManifest.isNewer(14, release));
        assertFalse(PersonalUpdateManifest.isNewer(15, release));
        assertFalse(PersonalUpdateManifest.isNewer(16, release));
    }

    @Test public void ignoresWindowsAndAcceptsAbsentAndroidChannel() throws Exception {
        JSONObject json = manifest(DEFAULT_ORIGIN);
        json.put("windows_installer", new JSONObject().put("malformed_for_android", true));
        json.put("android_arm64", JSONObject.NULL);
        assertNull(parse(json));
        json.remove("android_arm64");
        assertNull(parse(json));
        json.put("android_arm64", "present but invalid");
        assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(json));
    }

    @Test public void rejectsMalformedSchemaAndWrongFieldTypes() throws Exception {
        for (Object schema : new Object[]{ "1", 2, 1.5, JSONObject.NULL }) {
            assertThrows(PersonalUpdateManifest.InvalidManifest.class,
                    () -> parse(manifest(DEFAULT_ORIGIN).put("schema_version", schema)));
        }
        for (Object code : new Object[]{ "11", 1.5, true, 0, -1, 2_100_000_001L, JSONObject.NULL }) {
            assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(change("version_code", code)));
        }
        assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(change("version_name", " ")));
        assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(change("version_name", "a".repeat(65))));
        assertThrows(PersonalUpdateManifest.InvalidManifest.class,
                () -> parse(manifest(DEFAULT_ORIGIN).put("published_at", "2026-13-04T20:00:00+08:00")));
        String valid = manifest(DEFAULT_ORIGIN).toString();
        String schema = "\"schema_version\":1";
        for (String invalid : new String[]{
                valid.replace(schema, "schema_version:1"), valid.replace(schema, "\"schema_version\":01"),
                valid.replace(schema, "\"schema_version\":0x1"), valid.replace(schema, "\"schema_version\":1.0"),
                valid.replace(schema, "\"schema_version\":2, " + schema),
                valid + "{}", "/* comment */" + valid, "\uFEFF" + valid }) {
            assertThrows(PersonalUpdateManifest.InvalidManifest.class,
                    () -> PersonalUpdateManifest.parse(invalid.getBytes(UTF_8), DEFAULT_ORIGIN));
        }
        assertThrows(PersonalUpdateManifest.InvalidManifest.class,
                () -> PersonalUpdateManifest.parse(new byte[] { (byte) 0xc3, 0x28 }, DEFAULT_ORIGIN));
    }

    @Test public void enforcesPackageNamePathHashAndLengthLimits() throws Exception {
        for (String file : new String[]{ "../a.apk", "a..apk", "a/b.apk", "a\\b.apk", "a b.apk", "a.exe", ".a.apk",
                "a".repeat(177) + ".apk" }) {
            JSONObject json = change("file_name", file);
            json.getJSONObject("android_arm64").put("url", DEFAULT_ORIGIN + RELEASE_PATH + file);
            assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(json));
        }
        String correctUrl = DEFAULT_ORIGIN + RELEASE_PATH + APK;
        for (String url : new String[]{ correctUrl.replace("https:", "http:"), correctUrl + "?query=1",
                correctUrl + "#fragment", DEFAULT_ORIGIN + ".example" + RELEASE_PATH + APK,
                "https://version.example" + RELEASE_PATH + APK,
                "https://8.138.201.116:443" + RELEASE_PATH + APK,
                "https://8.138.201.116@example.test" + RELEASE_PATH + APK,
                DEFAULT_ORIGIN + RELEASE_PATH + "another.apk" }) {
            assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(change("url", url)));
        }
        assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(change("sha256", "A".repeat(64))));
        assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(change("sha256", "a".repeat(63))));
        for (Object size : new Object[]{"5", 0, -1, 512L * 1024 * 1024 + 1}) {
            assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(change("size", size)));
        }
        assertEquals("é".repeat(2048), parse(change("notes", "é".repeat(2048))).notes);
        assertThrows(PersonalUpdateManifest.InvalidManifest.class, () -> parse(change("notes", "é".repeat(2049))));
    }

    @Test public void acceptsOnlyBoundedManifestBodiesOverTls() throws Exception {
        try (Loopback server = new Loopback(null, false, true)) {
            var parsed = new PersonalUpdateClient(server.origin).fetchManifest(new PersonalUpdateClient.Request());
            assertEquals(11L, parsed.versionCode);
            assertEquals(1, server.requests.get());
        }
        byte[] tooLarge = new byte[PersonalUpdateManifest.MAX_MANIFEST_BYTES + 1];
        Arrays.fill(tooLarge, (byte) ' ');
        try (Loopback server = new Loopback(tooLarge, false, true)) {
            assertThrows(PersonalUpdateManifest.InvalidManifest.class,
                    () -> new PersonalUpdateClient(server.origin).fetchManifest(new PersonalUpdateClient.Request()));
        }
    }

    @Test public void refusesRedirectAndUntrustedCertificate() throws Exception {
        try (Loopback server = new Loopback(null, true, true)) {
            assertThrows(IOException.class,
                    () -> new PersonalUpdateClient(server.origin).fetchManifest(new PersonalUpdateClient.Request()));
            assertEquals(1, server.requests.get());
        }
        try (Loopback server = new Loopback(null, false, false)) {
            assertThrows(SSLException.class,
                    () -> new PersonalUpdateClient(server.origin).fetchManifest(new PersonalUpdateClient.Request()));
            assertEquals(0, server.requests.get());
        }
    }

    @Test public void verifiesExactBytesAndRejectsTamperedFiles() throws Exception {
        File directory = temporary.newFolder();
        try (Loopback server = new Loopback(BODY, false, true)) {
            var client = new PersonalUpdateClient(server.origin);
            var artifact = PersonalUpdateManifest.parse(manifest(server.origin).toString().getBytes(UTF_8), server.origin);
            var request = new PersonalUpdateClient.Request();
            File staged = client.downloadAndVerify(artifact, directory, request, NO_PROGRESS);
            assertEquals(APK + ".part", staged.getName());
            assertArrayEquals(BODY, Files.readAllBytes(staged.toPath()));
            byte[] modified = BODY.clone();
            modified[0] ^= 1;
            Files.write(staged.toPath(), modified);
            assertFalse(PersonalUpdateClient.verifyFileSha256AndSize(staged, artifact.size, artifact.sha256, request));
        }
    }

    @Test public void badSizeHashAndCancelRemovePartialFiles() throws Exception {
        File directory = temporary.newFolder();
        byte[] tampered = BODY.clone();
        tampered[0] ^= 1;
        for (byte[] bytes : new byte[][] { tampered, Arrays.copyOf(BODY, BODY.length + 1),
                Arrays.copyOf(BODY, BODY.length - 1) }) {
            try (Loopback server = new Loopback(bytes, false, true)) {
                var artifact = PersonalUpdateManifest.parse(manifest(server.origin).toString().getBytes(UTF_8), server.origin);
                assertThrows(PersonalUpdateClient.IntegrityError.class, () -> new PersonalUpdateClient(server.origin)
                        .downloadAndVerify(artifact, directory, new PersonalUpdateClient.Request(), NO_PROGRESS));
                assertEquals(0, directory.list().length);
            }
        }
        try (Loopback server = new Loopback(BODY, false, true)) {
            var artifact = PersonalUpdateManifest.parse(manifest(server.origin).toString().getBytes(UTF_8), server.origin);
            var request = new PersonalUpdateClient.Request();
            assertThrows(java.io.InterruptedIOException.class, () -> new PersonalUpdateClient(server.origin)
                    .downloadAndVerify(artifact, directory, request, new PersonalUpdateClient.ProgressListener() {
                        @Override public void downloaded(long bytes) { request.cancel(); }
                        @Override public void verifying() { fail("取消后不得校验并安装"); }
                    }));
            assertEquals(0, directory.list().length);
        }
    }

    @Test public void withdrawConsentPurgesReadyApkAndRevokesPermission() throws Exception {
        checkWithdrawal(true);
    }

    @Test public void withdrawConsentAfterFinalMoveDiscardsLateReadyResult() throws Exception {
        checkWithdrawal(false);
    }

    private void checkWithdrawal(boolean publishReady) throws Exception {
        try (Loopback server = new Loopback(BODY, false, true, true)) {
            File cache = temporary.newFolder();
            Queue<Runnable> main = new ArrayDeque<>();
            Queue<Runnable> worker = new ArrayDeque<>();
            var consent = new AtomicBoolean(true);
            var revoked = new AtomicInteger();
            var ready = new AtomicInteger();
            var manager = new PersonalUpdateManager(cache, new PersonalUpdateClient(server.origin), consent::get,
                    new PersonalUpdateManager.PackageAccess() {
                        @Override public long currentVersionCode() { return 10; }
                        @Override public long cachedVersionCode(File file) { return 11; }
                        @Override public boolean verifyApk(File file, PersonalUpdateManifest.AndroidArtifact artifact) {
                            return file.isFile() && artifact.versionCode == 11;
                        }
                        @Override public void revokeInstallReadPermissions() { revoked.incrementAndGet(); }
                    }, main::add, worker::add);
            manager.addListener(() -> {
                if (manager.snapshot().state == PersonalUpdateManager.State.READY_TO_INSTALL) ready.incrementAndGet();
            });
            manager.checkManually();
            worker.remove().run();
            while (!main.isEmpty()) main.remove().run();
            assertEquals(PersonalUpdateManager.State.AVAILABLE, manager.snapshot().state);

            manager.startDownloadAndPrepareInstall();
            worker.remove().run();
            File apk = new File(cache, APK);
            assertArrayEquals(BODY, Files.readAllBytes(apk.toPath()));
            assertEquals(2, server.requests.get());
            if (publishReady) {
                while (!main.isEmpty()) main.remove().run();
                assertEquals(PersonalUpdateManager.State.READY_TO_INSTALL, manager.snapshot().state);
                assertTrue(manager.takeInstallRequest());
            } else {
                assertEquals(PersonalUpdateManager.State.DOWNLOADING, manager.snapshot().state);
            }
            File partial = new File(cache, "leftover.part");
            File candidate = new File(cache, "." + APK);
            File unrelated = new File(cache, "keep.txt");
            for (File entry : new File[] {partial, candidate, unrelated}) {
                Files.write(entry.toPath(), BODY);
            }

            consent.set(false);
            manager.onConsentWithdrawn();
            assertEquals(PersonalUpdateManager.State.IDLE, manager.snapshot().state);
            assertNull(manager.snapshot().verifiedApk);
            assertFalse(manager.takeInstallRequest());
            assertEquals(0, revoked.get());
            assertTrue(apk.isFile());
            // 重新授权也不能让已撤回的请求恢复安装或取消清理。
            consent.set(true);
            while (!main.isEmpty()) main.remove().run();
            worker.remove().run();
            assertTrue(worker.isEmpty());
            assertEquals(PersonalUpdateManager.State.IDLE, manager.snapshot().state);
            assertEquals(publishReady ? 1 : 0, ready.get());
            assertFalse(manager.takeInstallRequest());
            assertEquals(1, revoked.get());
            assertFalse(apk.exists());
            assertFalse(partial.exists());
            assertFalse(candidate.exists());
            assertTrue(unrelated.isFile());
        }
    }

    private static JSONObject manifest(String origin) throws JSONException {
        return new JSONObject().put("schema_version", 1).put("published_at", "2026-12-04T20:00:00+08:00")
                .put("android_arm64", new JSONObject().put("version_name", "1.7.8").put("version_code", 11)
                        .put("file_name", APK).put("url", origin + RELEASE_PATH + APK)
                        .put("sha256", HASH).put("size", BODY.length).put("notes", "修复\n键鼠输入"));
    }

    private static JSONObject change(String key, Object value) throws JSONException {
        JSONObject json = manifest(DEFAULT_ORIGIN);
        json.getJSONObject("android_arm64").put(key, value);
        return json;
    }

    private static PersonalUpdateManifest.AndroidArtifact parse(JSONObject json) throws IOException {
        return PersonalUpdateManifest.parse(json.toString().getBytes(UTF_8), DEFAULT_ORIGIN);
    }

    /** 重用仓库中的环回证书，应用代码仍使用平台默认校验。 */
    private static final class Loopback implements AutoCloseable {
        final String origin;
        final AtomicInteger requests = new AtomicInteger();
        private final SSLServerSocket listener;
        private final ExecutorService worker = Executors.newSingleThreadExecutor();
        private final SSLSocketFactory previous = HttpsURLConnection.getDefaultSSLSocketFactory();
        private final Future<?> response;

        Loopback(byte[] body, boolean redirect, boolean trustFixture) throws Exception {
            this(body, redirect, trustFixture, false);
        }

        Loopback(byte[] body, boolean redirect, boolean trustFixture, boolean manifestThenApk) throws Exception {
            char[] password = "local-test-only".toCharArray();
            KeyStore serverKeys = KeyStore.getInstance("PKCS12");
            try (InputStream key = PersonalUpdateCoreTest.class.getResourceAsStream("/tls/valid.p12")) {
                serverKeys.load(key, password);
            }
            KeyManagerFactory keys = KeyManagerFactory.getInstance(KeyManagerFactory.getDefaultAlgorithm());
            keys.init(serverKeys, password);
            SSLContext serverTls = SSLContext.getInstance("TLS");
            serverTls.init(keys.getKeyManagers(), null, null);
            listener = (SSLServerSocket) serverTls.getServerSocketFactory().createServerSocket(
                    0, 2, InetAddress.getByName("127.0.0.1"));
            origin = "https://127.0.0.1:" + listener.getLocalPort();
            byte[] manifestPayload = manifest(origin).toString().getBytes(UTF_8);
            if (trustFixture) {
                KeyStore roots = KeyStore.getInstance(KeyStore.getDefaultType());
                roots.load(null, null);
                try (InputStream root = PersonalUpdateCoreTest.class.getResourceAsStream("/tls/root.pem")) {
                    roots.setCertificateEntry("fixture", CertificateFactory.getInstance("X.509").generateCertificate(root));
                }
                TrustManagerFactory trust = TrustManagerFactory.getInstance(TrustManagerFactory.getDefaultAlgorithm());
                trust.init(roots);
                SSLContext clientTls = SSLContext.getInstance("TLS");
                clientTls.init(null, trust.getTrustManagers(), null);
                HttpsURLConnection.setDefaultSSLSocketFactory(clientTls.getSocketFactory());
            }
            response = worker.submit(() -> {
                do {
                    try (SSLSocket socket = (SSLSocket) listener.accept()) {
                        socket.setSoTimeout(5000);
                        BufferedReader input = new BufferedReader(new InputStreamReader(socket.getInputStream(), US_ASCII));
                        String request = input.readLine();
                        if (request == null) break;
                        requests.incrementAndGet();
                        String line;
                        do { line = input.readLine(); } while (line != null && !line.isEmpty());
                        OutputStream output = socket.getOutputStream();
                        boolean manifestRequest = request.startsWith("GET " + MANIFEST_PATH + " ");
                        if (redirect && manifestRequest) {
                            output.write(("HTTP/1.1 302 Found\r\nLocation: " + origin
                                    + "/redirected\r\nContent-Length: 0\r\nConnection: close\r\n\r\n").getBytes(US_ASCII));
                        } else {
                            byte[] payload = body == null || (manifestThenApk && manifestRequest) ? manifestPayload : body;
                            output.write(("HTTP/1.1 200 OK\r\nContent-Length: " + payload.length
                                    + "\r\nConnection: close\r\n\r\n").getBytes(US_ASCII));
                            output.write(payload);
                        }
                        output.flush();
                    } catch (IOException error) {
                        // 客户端拒绝证书、取消或关闭连接均可能使环回服务退出。
                        return;
                    }
                } while ((redirect || manifestThenApk) && requests.get() < 2);
            });
        }

        @Override public void close() throws Exception {
            try {
                listener.close();
                response.get(10, TimeUnit.SECONDS);
            } finally {
                worker.shutdownNow();
                HttpsURLConnection.setDefaultSSLSocketFactory(previous);
            }
        }
    }
}
