package cn.crossdesk.mobile;

import android.content.ContentProvider;
import android.content.ContentValues;
import android.content.Context;
import android.content.res.AssetFileDescriptor;
import android.database.Cursor;
import android.database.MatrixCursor;
import android.net.Uri;
import android.os.ParcelFileDescriptor;
import android.provider.OpenableColumns;

import java.io.File;
import java.io.FileNotFoundException;
import java.io.IOException;

/** 只向获得临时 URI 读权限的系统安装器提供私有缓存中的 APK。 */
public final class PersonalUpdateApkProvider extends ContentProvider {
    static final String APK_MIME = "application/vnd.android.package-archive";
    private static final String AUTHORITY_SUFFIX = ".ota.fileprovider";
    private static final String DIRECTORY = "ota";
    private static final String URI_PREFIX = "/" + DIRECTORY + "/";

    static File directory(Context context) {
        return new File(context.getCacheDir(), DIRECTORY);
    }

    static Uri uriFor(Context context, File file) throws IOException {
        File target = resolve(context, file.getName());
        if (!target.equals(file.getCanonicalFile())) throw new FileNotFoundException();
        return cacheUri(context).buildUpon().appendPath(file.getName()).build();
    }

    static Uri cacheUri(Context context) {
        return new Uri.Builder().scheme("content").authority(context.getPackageName() + AUTHORITY_SUFFIX)
                .appendPath(DIRECTORY).build();
    }

    private static File resolve(Context context, String name) throws IOException {
        if (!PersonalUpdateManifest.isApkName(name)) throw new FileNotFoundException();
        File base = new File(context.getCacheDir().getCanonicalFile(), DIRECTORY);
        File target = new File(base, name);
        // 文件和 ota 目录都不能通过符号链接偏离缓存位置。
        if (!target.equals(target.getCanonicalFile()) || !target.isFile()) throw new FileNotFoundException();
        return target;
    }

    private File resolve(Uri uri) throws FileNotFoundException {
        Context context = getContext();
        String path = uri.getEncodedPath();
        if (context == null || !"content".equals(uri.getScheme())
                || !(context.getPackageName() + AUTHORITY_SUFFIX).equals(uri.getEncodedAuthority())
                || path == null || !path.startsWith(URI_PREFIX)
                || uri.getEncodedQuery() != null || uri.getEncodedFragment() != null) {
            throw new FileNotFoundException();
        }
        try {
            return resolve(context, path.substring(URI_PREFIX.length()));
        } catch (IOException error) {
            throw new FileNotFoundException();
        }
    }

    @Override public boolean onCreate() { return true; }

    @Override public String getType(Uri uri) {
        try {
            resolve(uri);
            return APK_MIME;
        } catch (FileNotFoundException error) {
            return null;
        }
    }

    @Override public Cursor query(Uri uri, String[] projection, String selection, String[] args, String order) {
        File file;
        try {
            file = resolve(uri);
        } catch (FileNotFoundException error) {
            return null;
        }
        String[] columns = projection;
        if (columns == null) columns = new String[] { OpenableColumns.DISPLAY_NAME, OpenableColumns.SIZE };
        MatrixCursor cursor = new MatrixCursor(columns, 1);
        Object[] values = new Object[columns.length];
        for (int i = 0; i < columns.length; i++) {
            if (OpenableColumns.DISPLAY_NAME.equals(columns[i])) values[i] = file.getName();
            if (OpenableColumns.SIZE.equals(columns[i])) values[i] = file.length();
        }
        cursor.addRow(values);
        return cursor;
    }

    @Override public ParcelFileDescriptor openFile(Uri uri, String mode) throws FileNotFoundException {
        if (!"r".equals(mode)) throw new SecurityException("Read-only APK provider");
        return ParcelFileDescriptor.open(resolve(uri), ParcelFileDescriptor.MODE_READ_ONLY);
    }

    @Override public AssetFileDescriptor openAssetFile(Uri uri, String mode) throws FileNotFoundException {
        ParcelFileDescriptor descriptor = openFile(uri, mode);
        return new AssetFileDescriptor(descriptor, 0, descriptor.getStatSize());
    }

    @Override public Uri insert(Uri uri, ContentValues values) { throw new UnsupportedOperationException(); }
    @Override public int update(Uri uri, ContentValues values, String selection, String[] args) {
        throw new UnsupportedOperationException();
    }
    @Override public int delete(Uri uri, String selection, String[] args) { throw new UnsupportedOperationException(); }
}
