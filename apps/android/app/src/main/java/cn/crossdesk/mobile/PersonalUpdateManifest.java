package cn.crossdesk.mobile;

import org.json.JSONException;
import org.json.JSONObject;
import org.json.JSONTokener;

import java.io.IOException;
import java.nio.ByteBuffer;
import java.nio.charset.CharacterCodingException;
import java.nio.charset.StandardCharsets;
import java.time.OffsetDateTime;
import java.time.format.DateTimeParseException;
import java.util.ArrayDeque;
import java.util.HashSet;
import java.util.Set;
import java.util.regex.Matcher;
import java.util.regex.Pattern;

/** 自用更新清单只读取 Android 通道。 */
final class PersonalUpdateManifest {
    static final String DEFAULT_ORIGIN = "https://8.138.201.116";
    static final String RELEASE_PATH = "/crossdesk-releases/";
    static final String MANIFEST_PATH = RELEASE_PATH + "version.json";
    static final int MAX_MANIFEST_BYTES = 64 * 1024;
    private static final long MAX_APK_BYTES = 512L * 1024 * 1024;
    private static final Pattern APK_NAME = Pattern.compile("[A-Za-z0-9][A-Za-z0-9._-]*\\.apk");
    private static final Pattern SHA256 = Pattern.compile("[0-9a-f]{64}");
    // Android 的 JSONTokener 还接受注释、裸键和十六进制数，先限制为标准 JSON token。
    private static final Pattern JSON_TOKEN = Pattern.compile(
            "[ \\t\\r\\n]++|[{}\\[\\]:,]|(?:true|false|null|-?(?:0|[1-9][0-9]*)"
                    + "(?:\\.[0-9]+)?(?:[eE][+-]?[0-9]+)?)(?=[ \\t\\r\\n,}\\]]|$)"
                    + "|\"(?:[^\"\\\\\\x00-\\x1f]|\\\\(?:[\"\\\\/bfnrt]|u[0-9A-Fa-f]{4}))*+\"");

    static final class AndroidArtifact {
        final String versionName, fileName, url, sha256, notes, publishedAt;
        final long versionCode, size;

        private AndroidArtifact(String versionName, long versionCode, String fileName, String url,
                                String sha256, long size, String notes, String publishedAt) {
            this.versionName = versionName;
            this.versionCode = versionCode;
            this.fileName = fileName;
            this.url = url;
            this.sha256 = sha256;
            this.size = size;
            this.notes = notes;
            this.publishedAt = publishedAt;
        }
    }

    static final class InvalidManifest extends IOException {
        InvalidManifest(String field) { super(field); }
    }

    static AndroidArtifact parse(byte[] bytes, String expectedOrigin) throws InvalidManifest {
        if (bytes.length == 0 || bytes.length > MAX_MANIFEST_BYTES) {
            throw new InvalidManifest("manifest length");
        }
        try {
            String json = StandardCharsets.UTF_8.newDecoder().decode(ByteBuffer.wrap(bytes)).toString();
            checkTokens(json);
            JSONTokener tokens = new JSONTokener(json);
            Object value = tokens.nextValue();
            if (!(value instanceof JSONObject) || tokens.nextClean() != 0) {
                throw new InvalidManifest("manifest object");
            }
            JSONObject root = (JSONObject) value;
            integer(root, "schema_version", 1, 1);
            String publishedAt = string(root, "published_at");
            OffsetDateTime.parse(publishedAt);
            if (root.isNull("android_arm64")) return null;
            JSONObject artifact = root.optJSONObject("android_arm64");
            if (artifact == null) throw new InvalidManifest("android_arm64");
            String name = string(artifact, "version_name");
            if (name.trim().isEmpty() || name.length() > 64) throw new InvalidManifest("version_name");
            long code = integer(artifact, "version_code", 1, 2_100_000_000L);
            String file = string(artifact, "file_name");
            if (!isApkName(file)) throw new InvalidManifest("file_name");
            String url = string(artifact, "url");
            if (!url.equals(expectedOrigin + RELEASE_PATH + file)) throw new InvalidManifest("url");
            String sha256 = string(artifact, "sha256");
            if (!SHA256.matcher(sha256).matches()) throw new InvalidManifest("sha256");
            long size = integer(artifact, "size", 1, MAX_APK_BYTES);
            String notes = string(artifact, "notes");
            if (notes.getBytes(StandardCharsets.UTF_8).length > 4096) throw new InvalidManifest("notes");
            return new AndroidArtifact(name, code, file, url, sha256, size, notes, publishedAt);
        } catch (JSONException | CharacterCodingException | DateTimeParseException error) {
            throw new InvalidManifest("manifest encoding, syntax or published_at");
        }
    }

    private static void checkTokens(String json) throws InvalidManifest, JSONException {
        Matcher token = JSON_TOKEN.matcher(json);
        ArrayDeque<Set<String>> keys = new ArrayDeque<>();
        int offset = 0;
        int depth = 0;
        int previousStart = -1;
        int previousEnd = 0;
        while (offset < json.length()) {
            token.region(offset, json.length());
            if (!token.lookingAt()) throw new InvalidManifest("JSON token");
            char first = json.charAt(offset);
            char previous = previousStart < 0 ? 0 : json.charAt(previousStart);
            if (first == '{' || first == '[') {
                if (++depth > 64) throw new InvalidManifest("JSON nesting");
                if (first == '{') keys.push(new HashSet<>());
            } else if (first == '}' || first == ']') {
                if (previous == ',' || --depth < 0) throw new InvalidManifest("JSON delimiter");
                if (first == '}' && !keys.isEmpty()) keys.pop();
            } else if (first == ',' && (previous == ',' || previous == '[')) {
                throw new InvalidManifest("JSON delimiter");
            } else if (first == ':' && previous == '"' && !keys.isEmpty()) {
                // 不让 Android 和 JVM 对重复字段取到不同的值。
                String key = (String) new JSONTokener(json.substring(previousStart, previousEnd)).nextValue();
                if (!keys.peek().add(key)) throw new InvalidManifest("duplicate JSON key");
            }
            if (first > ' ') {
                previousStart = offset;
                previousEnd = token.end();
            }
            offset = token.end();
        }
    }

    static boolean isApkName(String name) {
        return name != null && name.length() <= 180 && !name.contains("..") && APK_NAME.matcher(name).matches();
    }

    static boolean isNewer(long local, AndroidArtifact remote) {
        return local > 0 && remote != null && remote.versionCode > local;
    }

    private static String string(JSONObject object, String field) throws InvalidManifest {
        Object value = object.opt(field);
        if (value instanceof String) return (String) value;
        throw new InvalidManifest(field);
    }

    private static long integer(JSONObject object, String field, long min, long max) throws InvalidManifest {
        Object value = object.opt(field);
        if (value instanceof Integer || value instanceof Long) {
            long integer = ((Number) value).longValue();
            if (integer >= min && integer <= max) return integer;
        }
        throw new InvalidManifest(field);
    }
}
