package cn.crossdesk.mobile;

import android.content.Context;
import android.os.Handler;
import android.os.Looper;
import android.util.Log;

import java.io.File;
import java.io.IOException;
import java.nio.file.AtomicMoveNotSupportedException;
import java.nio.file.Files;
import java.nio.file.StandardCopyOption;
import java.util.LinkedHashSet;
import java.util.Set;
import java.util.concurrent.Executor;
import java.util.concurrent.Executors;
import java.util.concurrent.TimeUnit;
import java.util.function.BooleanSupplier;
import javax.net.ssl.SSLException;

import cn.crossdesk.mobile.PersonalUpdateClient.Request;
import cn.crossdesk.mobile.PersonalUpdateManifest.AndroidArtifact;

/** 进程内保留更新进度；状态和监听均由主线程管理，文件和网络在后台处理。 */
final class PersonalUpdateManager {
    enum State { IDLE, CHECKING, UP_TO_DATE, AVAILABLE, DOWNLOADING, VERIFYING, READY_TO_INSTALL, FAILED }
    enum Failure { CHECK, MANIFEST, TLS, DOWNLOAD, SPACE, INTEGRITY, PACKAGE, INSTALL }

    static final class Snapshot {
        final State state;
        final AndroidArtifact artifact;
        final long receivedBytes;
        final File verifiedApk;
        final Failure failure;

        Snapshot(State state, AndroidArtifact artifact, long receivedBytes, File verifiedApk, Failure failure) {
            this.state = state;
            this.artifact = artifact;
            this.receivedBytes = receivedBytes;
            this.verifiedApk = verifiedApk;
            this.failure = failure;
        }

        boolean hasUpdate() { return artifact != null; }
    }

    private static final String TAG = "CrossDeskUpdate";
    private static final long CACHE_AGE_MS = 7L * 24 * 60 * 60 * 1000;
    private static PersonalUpdateManager instance;

    static synchronized PersonalUpdateManager get(Context context) {
        if (instance == null) instance = new PersonalUpdateManager(context, new PersonalUpdateClient());
        return instance;
    }

    interface PackageAccess {
        long currentVersionCode();
        long cachedVersionCode(File file);
        boolean verifyApk(File file, AndroidArtifact artifact);
        void revokeInstallReadPermissions();
    }

    private final BooleanSupplier consent;
    private final File directory;
    private final PersonalUpdateClient client;
    private final PackageAccess packages;
    private final Executor main, worker;
    private final Set<Runnable> listeners = new LinkedHashSet<>();
    private Snapshot snapshot = new Snapshot(State.IDLE, null, 0, null, null);
    private Request active;
    private boolean startupChecked;
    private boolean installRequested;

    PersonalUpdateManager(Context context, PersonalUpdateClient client) {
        this(context.getApplicationContext(), client, new Handler(Looper.getMainLooper()));
    }

    private PersonalUpdateManager(Context app, PersonalUpdateClient client, Handler main) {
        this(PersonalUpdateApkProvider.directory(app), client,
                () -> app.getSharedPreferences("settings", Context.MODE_PRIVATE).getBoolean("networkConsent", false),
                new PackageAccess() {
                    @Override public long currentVersionCode() { return PersonalUpdateInstaller.currentVersionCode(app); }
                    @Override public long cachedVersionCode(File file) { return PersonalUpdateInstaller.cachedVersionCode(app, file); }
                    @Override public boolean verifyApk(File file, AndroidArtifact artifact) {
                        return PersonalUpdateInstaller.verifyApkForUpgrade(app, file, artifact);
                    }
                    @Override public void revokeInstallReadPermissions() {
                        PersonalUpdateInstaller.revokeInstallReadPermissions(app);
                    }
                }, main::post, Executors.newSingleThreadExecutor(task -> new Thread(task, "CrossDesk personal-update")));
    }

    PersonalUpdateManager(File directory, PersonalUpdateClient client, BooleanSupplier consent,
                          PackageAccess packages, Executor main, Executor worker) {
        this.directory = directory;
        this.client = client;
        this.consent = consent;
        this.packages = packages;
        this.main = main;
        this.worker = worker;
    }

    Snapshot snapshot() { return snapshot; }
    void addListener(Runnable listener) { listeners.add(listener); }
    void removeListener(Runnable listener) { listeners.remove(listener); }
    private boolean hasConsent() { return consent.getAsBoolean(); }

    void checkOnStartupIfNeeded() {
        if (startupChecked || !hasConsent() || active != null) return;
        check(false);
    }

    void checkManually() {
        if (hasConsent() && active == null) check(true);
    }

    private void check(boolean manual) {
        startupChecked = true;
        installRequested = false;
        Request request = new Request();
        active = request;
        publish(State.CHECKING, null, 0, null, null);
        worker.execute(() -> {
            try {
                long localCode = packages.currentVersionCode();
                if (localCode <= 0 || !hasConsent()) throw new IOException("Local update check unavailable");
                AndroidArtifact artifact = client.fetchManifest(request);
                if (PersonalUpdateManifest.isNewer(localCode, artifact)) {
                    finish(request, State.AVAILABLE, artifact, null, null);
                } else {
                    finish(request, State.UP_TO_DATE, null, null, null);
                }
            } catch (PersonalUpdateManifest.InvalidManifest error) {
                checkFailed(request, manual, Failure.MANIFEST);
            } catch (SSLException error) {
                checkFailed(request, manual, Failure.TLS);
            } catch (IOException | RuntimeException error) {
                checkFailed(request, manual, Failure.CHECK);
            }
        });
    }

    private void checkFailed(Request request, boolean manual, Failure failure) {
        Log.w(TAG, "Update check: " + failure);
        finish(request, manual ? State.FAILED : State.IDLE, null, null, manual ? failure : null);
    }

    void startDownloadAndPrepareInstall() {
        AndroidArtifact artifact = snapshot.artifact;
        if (!hasConsent() || active != null || artifact == null
                || (snapshot.state != State.AVAILABLE && snapshot.state != State.FAILED)) return;
        Request request = new Request();
        active = request;
        installRequested = true;
        publish(State.DOWNLOADING, artifact, 0, null, null);
        worker.execute(() -> preparePackage(request, artifact));
    }

    private void preparePackage(Request request, AndroidArtifact artifact) {
        File target = new File(directory, artifact.fileName);
        File partial = null;
        // 包管理器需要 APK 后缀；以点开头的候选文件仍不在提供器白名单内。
        File candidate = new File(directory, "." + artifact.fileName);
        File ready = null;
        Failure failure = null;
        try {
            request.requireActive();
            if (!hasConsent()) throw new IOException("Network consent withdrawn");
            if (Files.isSymbolicLink(directory.toPath())) throw new IOException("Invalid OTA cache directory");
            if (Files.isSymbolicLink(target.toPath()) && !delete(target)) throw new IOException("Invalid OTA cache");
            if (target.isFile()) {
                progress(request, State.VERIFYING, artifact, 0);
                if (PersonalUpdateClient.verifyFileSha256AndSize(target, artifact.size, artifact.sha256, request)) {
                    if (!packages.verifyApk(target, artifact)) {
                        failure = delete(target) ? Failure.PACKAGE : Failure.DOWNLOAD;
                        finish(request, State.FAILED, artifact, null, failure);
                        return;
                    }
                    request.requireActive();
                    ready = target;
                    finish(request, State.READY_TO_INSTALL, artifact, target, null);
                    return;
                }
                if (!target.delete()) throw new IOException("Cannot remove invalid OTA cache");
            }

            progress(request, State.DOWNLOADING, artifact, 0);
            partial = client.downloadAndVerify(artifact, directory, request, new PersonalUpdateClient.ProgressListener() {
                private long lastReport;
                @Override public void downloaded(long bytes) {
                    long now = System.nanoTime();
                    if (bytes != artifact.size && lastReport != 0 && now - lastReport < TimeUnit.MILLISECONDS.toNanos(100)) return;
                    lastReport = now;
                    progress(request, State.DOWNLOADING, artifact, bytes);
                }

                @Override public void verifying() {
                    progress(request, State.VERIFYING, artifact, artifact.size);
                }
            });
            move(partial, candidate);
            request.requireActive();
            if (!packages.verifyApk(candidate, artifact)) {
                failure = Failure.PACKAGE;
            } else {
                request.requireActive();
                move(candidate, target);
                ready = target;
            }
        } catch (PersonalUpdateClient.InsufficientSpace error) {
            failure = Failure.SPACE;
        } catch (PersonalUpdateClient.IntegrityError error) {
            failure = Failure.INTEGRITY;
        } catch (SSLException error) {
            failure = Failure.TLS;
        } catch (IOException | RuntimeException error) {
            failure = Failure.DOWNLOAD;
        } finally {
            boolean removedPartial = delete(partial);
            boolean removedCandidate = delete(candidate);
            if (ready == null && (!removedPartial || !removedCandidate)) failure = Failure.DOWNLOAD;
        }
        finish(request, ready == null ? State.FAILED : State.READY_TO_INSTALL, artifact, ready, failure);
    }

    private void progress(Request request, State state, AndroidArtifact artifact, long bytes) {
        main.execute(() -> {
            if (active == request && hasConsent()) publish(state, artifact, bytes, null, null);
        });
    }

    private void finish(Request request, State state, AndroidArtifact artifact, File file, Failure failure) {
        main.execute(() -> {
            // 已取消任务的进度和结果不能覆盖撤回授权或下一次操作的状态。
            if (active != request) return;
            active = null;
            if (!hasConsent()) {
                onConsentWithdrawn();
                return;
            }
            if (state != State.READY_TO_INSTALL) installRequested = false;
            publish(state, artifact, 0, file, failure);
        });
    }

    void cancelDownload() {
        if (snapshot.state != State.DOWNLOADING) return;
        cancelActive();
        publish(State.AVAILABLE, snapshot.artifact, 0, null, null);
    }

    void onConsentWithdrawn() {
        cancelActive();
        // 排在旧下载之后、下一次检查或下载之前，覆盖取消发生在最后一次移入之后的情形。
        worker.execute(this::purgeWithdrawnFiles);
        publish(State.IDLE, null, 0, null, null);
    }

    private void purgeWithdrawnFiles() {
        try {
            packages.revokeInstallReadPermissions();
        } catch (RuntimeException error) {
            Log.w(TAG, "Cannot revoke OTA URI permissions", error);
        }
        if (Files.isSymbolicLink(directory.toPath())) return;
        File[] entries = directory.listFiles();
        if (entries == null) return;
        for (File entry : entries) {
            String name = entry.getName();
            if ((name.endsWith(".apk") || name.endsWith(".part")) &&
                    (!entry.isDirectory() || Files.isSymbolicLink(entry.toPath()))) delete(entry);
        }
    }

    private void cancelActive() {
        if (active != null) active.cancel();
        active = null;
        installRequested = false;
    }

    boolean takeInstallRequest() {
        if (!installRequested || !hasConsent() || snapshot.state != State.READY_TO_INSTALL) return false;
        installRequested = false;
        return true;
    }

    void installFailed() {
        if (snapshot.state == State.READY_TO_INSTALL) {
            publish(State.FAILED, snapshot.artifact, 0, null, Failure.INSTALL);
        }
    }

    private void publish(State state, AndroidArtifact artifact, long bytes, File apk, Failure failure) {
        snapshot = new Snapshot(state, artifact, bytes, apk, failure);
        for (Runnable listener : listeners) listener.run();
    }

    void cleanupStaleFilesAsync() {
        worker.execute(() -> {
            // 重启后仍未授权时，补做可能被进程退出中断的撤回清理。
            if (!hasConsent()) {
                purgeWithdrawnFiles();
                return;
            }
            if (Files.isSymbolicLink(directory.toPath())) return;
            File[] files = directory.listFiles();
            if (files == null) return;
            long localCode = packages.currentVersionCode();
            long oldest = System.currentTimeMillis() - CACHE_AGE_MS;
            File newest = null;
            long newestCode = 0;
            for (File file : files) {
                if (!PersonalUpdateManifest.isApkName(file.getName()) || !file.isFile()
                        || Files.isSymbolicLink(file.toPath()) || file.lastModified() < oldest) {
                    delete(file);
                    continue;
                }
                long code = packages.cachedVersionCode(file);
                if (code <= localCode || code <= 0) {
                    delete(file);
                } else if (code > newestCode || (code == newestCode && file.lastModified() > newest.lastModified())) {
                    delete(newest);
                    newest = file;
                    newestCode = code;
                } else {
                    delete(file);
                }
            }
        });
    }

    private static void move(File source, File target) throws IOException {
        try {
            Files.move(source.toPath(), target.toPath(), StandardCopyOption.ATOMIC_MOVE,
                    StandardCopyOption.REPLACE_EXISTING);
        } catch (AtomicMoveNotSupportedException error) {
            if (!source.renameTo(target)) throw error;
        }
    }

    private static boolean delete(File file) {
        if (file != null && (file.exists() || Files.isSymbolicLink(file.toPath())) && !file.delete()) {
            Log.w(TAG, "Cannot remove OTA cache entry");
            return false;
        }
        return true;
    }
}
