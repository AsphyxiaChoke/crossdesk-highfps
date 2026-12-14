package cn.crossdesk.mobile;

import android.content.ClipData;
import android.content.Context;
import android.content.Intent;
import android.content.pm.PackageInfo;
import android.content.pm.PackageManager;
import android.content.pm.Signature;
import android.net.Uri;
import android.os.Build;
import android.provider.Settings;

import java.io.File;
import java.io.IOException;
import java.util.HashSet;
import java.util.Set;

/** 使用系统包管理器预检覆盖升级，并交由安装器向用户确认。 */
final class PersonalUpdateInstaller {
    static boolean isPersonalEdition(Context context) {
        return "io.github.asphyxiachoke.crossdesk.personal".equals(context.getPackageName());
    }

    @SuppressWarnings("deprecation")
    private static PackageInfo installedPackage(Context context, int flags) throws PackageManager.NameNotFoundException {
        PackageManager packages = context.getPackageManager();
        if (Build.VERSION.SDK_INT >= 33) {
            return packages.getPackageInfo(context.getPackageName(), PackageManager.PackageInfoFlags.of(flags));
        }
        return packages.getPackageInfo(context.getPackageName(), flags);
    }

    @SuppressWarnings("deprecation")
    private static PackageInfo archivePackage(Context context, File file, int flags) {
        PackageManager packages = context.getPackageManager();
        if (Build.VERSION.SDK_INT >= 33) {
            return packages.getPackageArchiveInfo(file.getPath(), PackageManager.PackageInfoFlags.of(flags));
        }
        return packages.getPackageArchiveInfo(file.getPath(), flags);
    }

    @SuppressWarnings("deprecation")
    private static long versionCode(PackageInfo info) {
        if (Build.VERSION.SDK_INT >= 28) return info.getLongVersionCode();
        return info.versionCode;
    }

    static long currentVersionCode(Context context) {
        try {
            return versionCode(installedPackage(context, 0));
        } catch (PackageManager.NameNotFoundException error) {
            return 0;
        }
    }

    static String currentVersionName(Context context) {
        try {
            String version = installedPackage(context, 0).versionName;
            return version == null ? "" : version;
        } catch (PackageManager.NameNotFoundException error) {
            return "";
        }
    }

    static long cachedVersionCode(Context context, File file) {
        PackageInfo info = archivePackage(context, file, 0);
        if (info == null || !context.getPackageName().equals(info.packageName)) return 0;
        return versionCode(info);
    }

    @SuppressWarnings("deprecation")
    static boolean verifyApkForUpgrade(Context context, File file, PersonalUpdateManifest.AndroidArtifact expected) {
        int flags = PackageManager.GET_SIGNATURES;
        if (Build.VERSION.SDK_INT >= 28) flags = PackageManager.GET_SIGNING_CERTIFICATES;
        try {
            PackageInfo installed = installedPackage(context, flags);
            PackageInfo archive = archivePackage(context, file, flags);
            if (archive == null || !context.getPackageName().equals(archive.packageName)
                    || versionCode(archive) != expected.versionCode
                    || !PersonalUpdateManifest.isNewer(versionCode(installed), expected)) return false;
            Set<String> installedSigners = signerFingerprints(installed);
            return !installedSigners.isEmpty() && installedSigners.equals(signerFingerprints(archive));
        } catch (PackageManager.NameNotFoundException error) {
            return false;
        }
    }

    @SuppressWarnings("deprecation")
    private static Set<String> signerFingerprints(PackageInfo info) {
        Signature[] signatures;
        // 只比较当前签名证书，不接受历史轮换证书。
        if (Build.VERSION.SDK_INT >= 28) {
            signatures = info.signingInfo == null ? null : info.signingInfo.getApkContentsSigners();
        } else {
            signatures = info.signatures;
        }
        Set<String> fingerprints = new HashSet<>();
        if (signatures != null) {
            for (Signature signature : signatures) {
                fingerprints.add(PersonalUpdateClient.hex(PersonalUpdateClient.sha256().digest(signature.toByteArray())));
            }
        }
        return fingerprints;
    }

    static boolean canRequestPackageInstalls(Context context) {
        return context.getPackageManager().canRequestPackageInstalls();
    }

    static Intent unknownSourcesSettingsIntent(Context context) {
        return new Intent(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, Uri.fromParts("package", context.getPackageName(), null));
    }

    static void revokeInstallReadPermissions(Context context) {
        // 撤销 OTA 目录下的所有 APK URI 授权，包括应用重启前交给安装器的 URI。
        context.revokeUriPermission(PersonalUpdateApkProvider.cacheUri(context), Intent.FLAG_GRANT_READ_URI_PERMISSION);
    }

    static Intent installApkIntent(Context context, File apk) throws IOException {
        Uri uri = PersonalUpdateApkProvider.uriFor(context, apk);
        Intent intent = new Intent(Intent.ACTION_VIEW);
        intent.setDataAndType(uri, PersonalUpdateApkProvider.APK_MIME);
        intent.setClipData(ClipData.newRawUri("apk", uri));
        intent.addFlags(Intent.FLAG_GRANT_READ_URI_PERMISSION);
        return intent;
    }
}
