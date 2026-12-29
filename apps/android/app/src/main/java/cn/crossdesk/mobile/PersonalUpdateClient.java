package cn.crossdesk.mobile;

import java.io.ByteArrayOutputStream;
import java.io.File;
import java.io.FileInputStream;
import java.io.FileOutputStream;
import java.io.IOException;
import java.io.InputStream;
import java.io.InterruptedIOException;
import java.net.HttpURLConnection;
import java.net.URL;
import java.security.MessageDigest;
import java.security.NoSuchAlgorithmException;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.concurrent.atomic.AtomicReference;
import javax.net.ssl.HttpsURLConnection;

/** 使用平台 TLS 拉取清单，下载时和落盘后分别核对安装包。 */
final class PersonalUpdateClient {
    private static final int BUFFER_BYTES = 64 * 1024;
    private static final long INSTALL_RESERVE_BYTES = 32L * 1024 * 1024;
    private final String origin;

    interface ProgressListener {
        void downloaded(long bytes);
        void verifying();
    }

    static final class IntegrityError extends IOException {}
    static final class InsufficientSpace extends IOException {}

    static final class Request {
        private final AtomicBoolean cancelled = new AtomicBoolean();
        private final AtomicReference<HttpsURLConnection> connection = new AtomicReference<>();

        void cancel() {
            cancelled.set(true);
            HttpsURLConnection active = connection.get();
            // 关闭阻塞中的连接不占用界面线程，也不排在下载任务后面。
            if (active != null) new Thread(active::disconnect, "CrossDesk update cancel").start();
        }

        void requireActive() throws InterruptedIOException {
            if (cancelled.get()) throw new InterruptedIOException("Update cancelled");
        }
    }

    PersonalUpdateClient() { this(PersonalUpdateManifest.DEFAULT_ORIGIN); }

    // 仅 JVM 测试传入环回 HTTPS 源；应用不提供源站配置入口。
    PersonalUpdateClient(String origin) {
        if (!origin.startsWith("https://")) throw new IllegalArgumentException("HTTPS required");
        this.origin = origin;
    }

    PersonalUpdateManifest.AndroidArtifact fetchManifest(Request request) throws IOException {
        HttpsURLConnection connection = open(origin + PersonalUpdateManifest.MANIFEST_PATH, 5000, 10000, request);
        connection.setRequestProperty("Cache-Control", "no-cache");
        try {
            requireOk(connection, request);
            try (InputStream input = connection.getInputStream();
                 ByteArrayOutputStream output = new ByteArrayOutputStream()) {
                byte[] buffer = new byte[8192];
                int read;
                while ((read = input.read(buffer)) != -1) {
                    request.requireActive();
                    if (output.size() + read > PersonalUpdateManifest.MAX_MANIFEST_BYTES) {
                        throw new PersonalUpdateManifest.InvalidManifest("manifest length");
                    }
                    output.write(buffer, 0, read);
                }
                request.requireActive();
                return PersonalUpdateManifest.parse(output.toByteArray(), origin);
            }
        } finally {
            disconnect(connection, request);
        }
    }

    File downloadAndVerify(PersonalUpdateManifest.AndroidArtifact artifact, File directory,
                           Request request, ProgressListener progress) throws IOException {
        String expectedUrl = origin + PersonalUpdateManifest.RELEASE_PATH + artifact.fileName;
        if (!expectedUrl.equals(artifact.url)) throw new PersonalUpdateManifest.InvalidManifest("url");
        request.requireActive();
        if (!directory.isDirectory() && !directory.mkdirs()) throw new IOException("Cannot create OTA cache");
        if (directory.getUsableSpace() < artifact.size + INSTALL_RESERVE_BYTES) throw new InsufficientSpace();

        File partial = new File(directory, artifact.fileName + ".part");
        boolean verified = false;
        try {
            HttpsURLConnection connection = open(expectedUrl, 15000, 30000, request);
            try {
                requireOk(connection, request);
                MessageDigest digest = sha256();
                long received = 0;
                try (InputStream input = connection.getInputStream();
                     FileOutputStream output = new FileOutputStream(partial)) {
                    byte[] buffer = new byte[BUFFER_BYTES];
                    while (true) {
                        request.requireActive();
                        int read = input.read(buffer);
                        if (read == -1) break;
                        request.requireActive();
                        received += read;
                        if (received > artifact.size) throw new IntegrityError();
                        output.write(buffer, 0, read);
                        digest.update(buffer, 0, read);
                        progress.downloaded(received);
                    }
                    request.requireActive();
                    if (received != artifact.size || !artifact.sha256.equals(hex(digest.digest()))) {
                        throw new IntegrityError();
                    }
                }
            } finally {
                disconnect(connection, request);
            }
            progress.verifying();
            if (!verifyFileSha256AndSize(partial, artifact.size, artifact.sha256, request)) throw new IntegrityError();
            request.requireActive();
            verified = true;
            return partial;
        } finally {
            if (!verified && partial.exists() && !partial.delete()) {
                throw new IOException("Cannot remove partial OTA package");
            }
        }
    }

    static boolean verifyFileSha256AndSize(File file, long size, String hash, Request request) throws IOException {
        if (!file.isFile() || file.length() != size) return false;
        MessageDigest digest = sha256();
        long total = 0;
        try (InputStream input = new FileInputStream(file)) {
            byte[] buffer = new byte[BUFFER_BYTES];
            int read;
            while ((read = input.read(buffer)) != -1) {
                request.requireActive();
                total += read;
                if (total > size) return false;
                digest.update(buffer, 0, read);
            }
        }
        request.requireActive();
        return total == size && hash.equals(hex(digest.digest()));
    }

    private static HttpsURLConnection open(String url, int connectTimeout, int readTimeout, Request request)
            throws IOException {
        request.requireActive();
        HttpsURLConnection connection = (HttpsURLConnection) new URL(url).openConnection();
        connection.setInstanceFollowRedirects(false);
        connection.setConnectTimeout(connectTimeout);
        connection.setReadTimeout(readTimeout);
        connection.setUseCaches(false);
        connection.setRequestProperty("Accept-Encoding", "identity");
        request.connection.set(connection);
        return connection;
    }

    private static void requireOk(HttpsURLConnection connection, Request request) throws IOException {
        request.requireActive();
        if (connection.getResponseCode() != HttpURLConnection.HTTP_OK) throw new IOException("Update HTTP status");
        request.requireActive();
    }

    private static void disconnect(HttpsURLConnection connection, Request request) {
        request.connection.compareAndSet(connection, null);
        connection.disconnect();
    }

    static MessageDigest sha256() {
        try {
            return MessageDigest.getInstance("SHA-256");
        } catch (NoSuchAlgorithmException error) {
            throw new AssertionError(error);
        }
    }

    static String hex(byte[] bytes) {
        StringBuilder text = new StringBuilder(bytes.length * 2);
        for (byte value : bytes) {
            text.append(Character.forDigit((value >>> 4) & 15, 16));
            text.append(Character.forDigit(value & 15, 16));
        }
        return text.toString();
    }
}
