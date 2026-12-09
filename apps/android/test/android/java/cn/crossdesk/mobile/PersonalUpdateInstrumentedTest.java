package cn.crossdesk.mobile;

import android.content.ContentResolver;
import android.content.Context;
import android.content.Intent;
import android.content.SharedPreferences;
import android.content.res.AssetFileDescriptor;
import android.database.Cursor;
import android.net.Uri;
import android.provider.OpenableColumns;
import android.provider.Settings;

import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.Test;
import org.junit.runner.RunWith;

import java.io.File;
import java.io.FileNotFoundException;
import java.nio.file.Files;

import static org.junit.Assert.*;
import static org.junit.Assume.assumeTrue;

@RunWith(AndroidJUnit4.class)
public class PersonalUpdateInstrumentedTest {
    @Test public void providerIsReadOnlyAndUsesPersonalPackageAuthority() throws Exception {
        Context context = InstrumentationRegistry.getInstrumentation().getTargetContext();
        assumeTrue(PersonalUpdateInstaller.isPersonalEdition(context));
        File directory = PersonalUpdateApkProvider.directory(context);
        if (!directory.isDirectory()) assertTrue(directory.mkdirs());
        File file = File.createTempFile("provider-fixture-", ".apk", directory);
        byte[] contents = new byte[] { 1, 2, 3, 4 };
        try {
            Files.write(file.toPath(), contents);
            Uri uri = PersonalUpdateApkProvider.uriFor(context, file);
            assertEquals(context.getPackageName() + ".ota.fileprovider", uri.getAuthority());
            ContentResolver resolver = context.getContentResolver();
            assertEquals(PersonalUpdateApkProvider.APK_MIME, resolver.getType(uri));
            try (Cursor metadata = resolver.query(uri, new String[] {
                    OpenableColumns.SIZE, OpenableColumns.DISPLAY_NAME }, null, null, null)) {
                assertNotNull(metadata);
                assertTrue(metadata.moveToFirst());
                assertEquals(contents.length, metadata.getLong(0));
                assertEquals(file.getName(), metadata.getString(1));
            }
            try (AssetFileDescriptor descriptor = resolver.openAssetFileDescriptor(uri, "r")) {
                assertNotNull(descriptor);
                assertEquals(contents.length, descriptor.getLength());
                try (var input = descriptor.createInputStream()) {
                    assertEquals(1, input.read());
                }
            }
            assertThrows(SecurityException.class, () -> resolver.openFileDescriptor(uri, "w"));
            for (String path : new String[] { "/ota/%2e%2e%2f" + file.getName(),
                    "/ota/" + file.getName() + ".part", "/other/" + file.getName() }) {
                Uri invalid = Uri.parse("content://" + uri.getAuthority() + path);
                assertThrows(FileNotFoundException.class, () -> resolver.openFileDescriptor(invalid, "r"));
            }

            assertTrue(PersonalUpdateInstaller.currentVersionCode(context) > 0);
            assertFalse(PersonalUpdateInstaller.currentVersionName(context).isEmpty());
            Intent install = PersonalUpdateInstaller.installApkIntent(context, file);
            assertEquals(Intent.ACTION_VIEW, install.getAction());
            assertEquals(uri, install.getData());
            assertEquals(uri, install.getClipData().getItemAt(0).getUri());
            assertEquals(Intent.FLAG_GRANT_READ_URI_PERMISSION,
                    install.getFlags() & (Intent.FLAG_GRANT_READ_URI_PERMISSION | Intent.FLAG_GRANT_WRITE_URI_PERMISSION));
            Intent authorize = PersonalUpdateInstaller.unknownSourcesSettingsIntent(context);
            assertEquals(Settings.ACTION_MANAGE_UNKNOWN_APP_SOURCES, authorize.getAction());
            assertEquals(context.getPackageName(), authorize.getData().getSchemeSpecificPart());
        } finally {
            Files.deleteIfExists(file.toPath());
        }
    }

    @Test public void consentIsRequiredAndWithdrawalClearsInFlightState() {
        var instrumentation = InstrumentationRegistry.getInstrumentation();
        Context context = instrumentation.getTargetContext();
        SharedPreferences settings = context.getSharedPreferences("settings", Context.MODE_PRIVATE);
        boolean hadConsent = settings.contains("networkConsent");
        boolean originalConsent = settings.getBoolean("networkConsent", false);
        var updates = new PersonalUpdateManager(context, new PersonalUpdateClient("https://127.0.0.1:1"));
        try {
            instrumentation.runOnMainSync(() -> {
                settings.edit().putBoolean("networkConsent", false).apply();
                updates.checkOnStartupIfNeeded();
                updates.checkManually();
                updates.startDownloadAndPrepareInstall();
                assertEquals(PersonalUpdateManager.State.IDLE, updates.snapshot().state);
                settings.edit().putBoolean("networkConsent", true).apply();
                updates.checkOnStartupIfNeeded();
                assertEquals(PersonalUpdateManager.State.CHECKING, updates.snapshot().state);
                settings.edit().putBoolean("networkConsent", false).apply();
                updates.onConsentWithdrawn();
                assertEquals(PersonalUpdateManager.State.IDLE, updates.snapshot().state);
                assertFalse(updates.snapshot().hasUpdate());
                assertFalse(updates.takeInstallRequest());
            });
            instrumentation.waitForIdleSync();
            instrumentation.runOnMainSync(() -> assertEquals(PersonalUpdateManager.State.IDLE, updates.snapshot().state));
        } finally {
            if (hadConsent) settings.edit().putBoolean("networkConsent", originalConsent).commit();
            else settings.edit().remove("networkConsent").commit();
        }
    }
}
