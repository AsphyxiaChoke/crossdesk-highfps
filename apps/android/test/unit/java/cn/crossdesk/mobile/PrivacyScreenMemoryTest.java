package cn.crossdesk.mobile;

import android.content.SharedPreferences;
import org.json.JSONException;
import org.json.JSONObject;
import org.junit.Test;

import java.lang.reflect.Proxy;
import java.nio.charset.StandardCharsets;
import java.util.ArrayDeque;
import java.util.HashMap;
import java.util.Map;
import java.util.concurrent.TimeUnit;

import static org.junit.Assert.*;

public class PrivacyScreenMemoryTest {
    private static final long NOW = 100000;
    private final PrivacyScreenMemory memory = new PrivacyScreenMemory();
    private final RemotePrivacyScreen screen = new RemotePrivacyScreen();

    private static JSONObject report(int state, long revision, boolean supported, long unlockRevision) {
        try {
            return new JSONObject().put("type", 10).put("privacy_status", new JSONObject()
                    .put("state", state).put("revision", revision).put("supported", supported)
                    .put("overlay_active", state == 3).put("remote_paused", false)
                    .put("input_block_supported", true).put("input_blocked", state == 3)
                    .put("reason", "").put("local_unlock_revision", unlockRevision));
        } catch (JSONException error) {
            throw new AssertionError(error);
        }
    }

    private void status(int state, long revision, boolean supported, long unlockRevision) {
        assertTrue(memory.receivePrivacy(report(state, revision, supported, unlockRevision),
                new PrivacyScreenMemory.Report(revision, System.nanoTime(), NOW), screen, NOW));
    }

    private void status(int state, long revision) { status(state, revision, true, 0); }

    private boolean restores(Boolean choice) { return memory.shouldRestore(choice, true, false, screen, NOW); }

    private PrivacyScreenMemory.Restoration queueRestore() {
        memory.hostInformation("windows");
        memory.interactiveStage("user-desktop");
        memory.applyReport(1, screen);
        status(1, 1);
        assertTrue(restores(true));
        return memory.queue(screen, NOW);
    }

    private final PrivacyScreenMemory.Inbox inbox = new PrivacyScreenMemory.Inbox();
    private final ArrayDeque<Runnable> rtc = new ArrayDeque<>();
    private int sends;

    private void incoming(JSONObject event, long arrivedNanos, long elapsedMs) {
        inbox.submit(event.toString().getBytes(StandardCharsets.UTF_8), arrivedNanos, elapsedMs,
                (message, report) -> rtc.add(() -> {
                    if (report == null) return;
                    memory.applyReport(report.generation(), screen);
                    if (memory.receiveServiceStatus(message, screen)) return;
                    assertTrue(memory.receivePrivacy(message, report, screen, NOW));
                }));
    }

    private void incoming(JSONObject event) { incoming(event, System.nanoTime(), NOW); }

    private void enqueueEnable() {
        assertTrue(restores(true));
        var request = memory.queue(screen, NOW);
        rtc.add(() -> {
            boolean claimed = inbox.claim(request, NOW);
            if (claimed) sends++;
            memory.complete(request, claimed, screen);
        });
    }

    private void desktopWithPendingEnable() {
        memory.hostInformation("windows");
        memory.interactiveStage("user-desktop");
        incoming(report(1, 1, true, 0));
        rtc.remove().run();
        enqueueEnable();
    }

    @Test public void lockCallbackReturnsBeforeQueuedEnableAndFreshDesktopRestoresOnce() throws JSONException {
        desktopWithPendingEnable();
        JSONObject stage = new JSONObject().put("interactive_stage", "lock-screen");
        JSONObject service = new JSONObject().put("type", 5).put("service_status", stage);
        incoming(service);
        rtc.remove().run();
        assertEquals(0, sends);
        assertTrue(screen.desktopAvailable());
        assertFalse(screen.pending);
        rtc.remove().run();
        assertFalse(restores(true));
        stage.put("interactive_stage", "user-desktop");
        incoming(service);
        rtc.remove().run();
        enqueueEnable();
        rtc.remove().run();
        assertEquals(1, sends);
        assertFalse(restores(true));
    }

    @Test public void lockScreenCapabilityAllowsManualControlButDoesNotProveWindowsDesktop() throws JSONException {
        memory.hostInformation("windows");
        memory.firstFrame();
        JSONObject stage = new JSONObject().put("interactive_stage", "lock-screen");
        JSONObject service = new JSONObject().put("type", 5).put("service_status", stage);
        assertTrue(memory.receiveServiceStatus(service, screen));
        status(1, 1);
        assertFalse(screen.canToggle(NOW));
        JSONObject capable = report(1, 2, true, 0);
        capable.getJSONObject("privacy_status").put("lock_screen_supported", true);
        incoming(capable);
        rtc.remove().run();
        assertTrue(screen.canToggle(NOW));
        assertFalse(memory.canConfirmPending());
        assertFalse(restores(true));
        stage.put("interactive_stage", "user-desktop");
        assertTrue(memory.receiveServiceStatus(service, screen));
        assertTrue(memory.canConfirmPending());
        assertTrue(restores(true));
    }

    @Test public void localUnlockCallbackReturnsBeforeQueuedEnableAndManualLockRemainsAvailable() {
        desktopWithPendingEnable();
        incoming(report(1, 2, true, 1));
        rtc.remove().run();
        assertEquals(0, sends);
        assertFalse(screen.unlockNotice);
        rtc.remove().run();
        assertTrue(screen.unlockNotice);
        assertFalse(restores(true));
        assertTrue(screen.begin(NOW, true) > 0);
    }

    @Test public void appliedReportCannotBorrowNewerInboxGenerationAndManualDisableRemainsAvailable() {
        memory.hostInformation("windows");
        memory.interactiveStage("user-desktop");
        incoming(report(1, 1, true, 0));
        rtc.remove().run();
        incoming(report(3, 2, true, 0));
        var request = memory.queue(screen, NOW);
        assertFalse(inbox.claim(request, NOW));
        rtc.remove().run();
        assertTrue(screen.enabled(NOW));
        assertTrue(screen.begin(NOW) > request.id);
        memory.complete(request, false, screen);
        assertTrue(screen.pending);
    }

    @Test public void queueWaitCountsAgainstStatusAgeAndStageCannotRefreshIt() throws JSONException {
        memory.hostInformation("windows");
        incoming(report(1, 1, true, 0), System.nanoTime() - TimeUnit.MILLISECONDS.toNanos(5001), NOW - 5001);
        incoming(new JSONObject().put("type", 5).put("service_status",
                new JSONObject().put("interactive_stage", "user-desktop")));
        rtc.remove().run();
        rtc.remove().run();
        assertEquals(NOW - 5001, screen.receivedAt);
        assertFalse(restores(true));
        incoming(report(1, 2, true, 0));
        rtc.remove().run();
        enqueueEnable();
        rtc.remove().run();
        assertEquals(1, sends);
    }

    @Test public void monotonicArrivalExpiresAtClaimEvenIfMillisecondClockHasNotAdvanced() {
        memory.hostInformation("windows");
        memory.interactiveStage("user-desktop");
        incoming(report(1, 1, true, 0), System.nanoTime() - TimeUnit.MILLISECONDS.toNanos(5001), NOW);
        rtc.remove().run();
        enqueueEnable();
        rtc.remove().run();
        assertEquals(0, sends);
        assertFalse(screen.pending);
    }

    @Test public void unrelatedControlTrafficDoesNotRevokeQueuedEnable() throws JSONException {
        desktopWithPendingEnable();
        for (int type : new int[]{1, 7, 14, 23}) incoming(new JSONObject().put("type", type));
        while (!rtc.isEmpty()) rtc.remove().run();
        assertEquals(1, sends);
    }

    @Test public void lockBeforeSendRevokesOnlyThisRestoreAndNewDesktopAllowsOneAttempt() {
        var old = queueRestore();
        assertFalse(old.claim(2, NOW)); // RTC 已收到锁屏，主线程尚未消费。
        memory.applyReport(2, screen);
        memory.interactiveStage("lock-screen");
        assertFalse(screen.pending);
        assertFalse(restores(true));
        memory.applyReport(3, screen);
        memory.interactiveStage("user-desktop");
        assertTrue(restores(true));
        var current = memory.queue(screen, NOW);
        memory.complete(old, false, screen);
        assertTrue(screen.pending);
        assertTrue(current.claim(3, NOW));
        assertFalse(current.claim(3, NOW));
        memory.complete(current, true, screen);
        status(1, 2);
        assertFalse(restores(true));
    }

    @Test public void localReleaseBeforeSendPermanentlyStopsAutomaticRestoration() {
        var old = queueRestore();
        memory.applyReport(2, screen);
        status(1, 2, true, 1);
        assertFalse(old.claim(2, NOW));
        assertFalse(screen.pending);
        assertTrue(screen.unlockNotice);
        status(1, 3, true, 1);
        assertFalse(restores(true));
        assertTrue(screen.begin(NOW, true) > old.id);
        memory.complete(old, false, screen);
        assertTrue(screen.pending);
    }

    @Test public void activeHostRevokesAutomaticEnableWithoutCancellingManualDisable() {
        var old = queueRestore();
        memory.applyReport(2, screen);
        status(3, 2);
        assertFalse(old.claim(2, NOW));
        assertTrue(screen.enabled(NOW));
        assertTrue(screen.begin(NOW) > old.id);
        memory.finishRestoration();
        memory.applyReport(3, screen);
        memory.complete(old, false, screen);
        assertTrue(screen.pending);
        status(1, 3);
        assertFalse(restores(true));
    }

    @Test public void expiredAndUnsupportedEvidenceCannotReachTheTransport() {
        var expired = queueRestore();
        assertFalse(expired.claim(1, NOW + 5001));
        memory.complete(expired, false, screen);
        assertFalse(screen.pending);
        memory.applyReport(2, screen);
        status(1, 2);
        var old = memory.queue(screen, NOW);
        memory.applyReport(3, screen);
        status(1, 2, false, 0);
        assertFalse(old.claim(2, NOW));
        assertFalse(restores(true));
        assertFalse(screen.pending);
    }

    @Test public void acceptedUnlockCannotSubstituteForAnInteractiveDesktop() throws JSONException {
        memory.hostInformation("windows");
        memory.firstFrame();
        status(1, 20);
        JSONObject accepted = new JSONObject().put("state", "accepted").put("target", "test");
        assertFalse(memory.receiveServiceStatus(accepted, screen));
        assertFalse(restores(true));
        JSONObject service = new JSONObject();
        JSONObject report = new JSONObject().put("type", 5).put("service_status", service);
        for (String stage : new String[]{"lock-screen", "credential-ui", "secure-desktop", ""}) {
            service.put("interactive_stage", stage);
            assertTrue(memory.receiveServiceStatus(report, screen));
            assertFalse(memory.receiveServiceStatus(accepted, screen));
            assertFalse(memory.canConfirmPending());
            assertFalse(restores(true));
        }
        service.put("interactive_stage", "user-desktop");
        assertTrue(memory.receiveServiceStatus(report, screen));
        assertTrue(restores(true));
        assertTrue(memory.receiveServiceStatus(new JSONObject().put("type", 5), screen));
        assertFalse(restores(true));
        assertFalse(memory.receiveServiceStatus(accepted, screen));
        assertFalse(restores(true));
        assertTrue(memory.receiveServiceStatus(report, screen));
        assertTrue(restores(true));
        memory.finishRestoration();
        assertTrue(memory.receiveServiceStatus(report, screen));
        assertFalse(restores(true));
    }

    @Test public void restoreRequiresSavedOnConnectedControlFreshOffAndInteractiveHost() {
        assertFalse(restores(true));
        memory.hostInformation("windows");
        memory.firstFrame();
        status(1, 20);
        assertFalse(restores(true));
        memory.interactiveStage("credential-ui");
        assertFalse(restores(true));
        memory.interactiveStage("user-desktop");
        assertFalse(restores(null));
        assertFalse(restores(false));
        assertFalse(memory.shouldRestore(true, false, false, screen, NOW));
        assertFalse(memory.shouldRestore(true, true, true, screen, NOW));
        assertFalse(memory.shouldRestore(true, true, false, screen, NOW + 5001));
        status(1, 20, false, 0);
        assertFalse(restores(true));
        status(1, 20);
        screen.pending = true;
        assertFalse(restores(true));
        screen.pending = false;
        assertTrue(restores(true));
        memory.finishRestoration();
        status(1, 20);
        assertFalse(restores(true));
    }

    @Test public void windowsEmptyNullAndUnknownStagesInvalidatePreviousDesktopUntilNewReport() {
        memory.hostInformation("windows");
        memory.firstFrame();
        memory.interactiveStage("user-desktop");
        for (String stage : new String[]{"", null, "future-stage"}) {
            assertTrue(memory.canConfirmPending());
            memory.interactiveStage(stage);
            assertFalse(memory.canConfirmPending());
            status(1, 21);
            assertFalse(restores(true));
            memory.interactiveStage("user-desktop");
            assertTrue(restores(true));
        }
        memory.finishRestoration();
        status(1, 22);
        assertFalse(restores(true));
    }

    @Test public void invalidWindowsStageDoesNotConfirmPendingCommand() {
        memory.hostInformation("windows");
        memory.interactiveStage("user-desktop");
        status(1, 20);
        assertTrue(screen.begin(NOW) > 0);
        memory.finishRestoration();
        memory.interactiveStage(null);
        status(3, 21);
        assertTrue(screen.pending);
        memory.interactiveStage("user-desktop");
        status(3, 21);
        assertFalse(screen.pending);
        assertFalse(restores(true));
    }

    @Test public void firstFrameMakesNonWindowsReadyOnlyWithoutStageReports() {
        status(1, 1);
        assertFalse(restores(true));
        memory.firstFrame();
        memory.hostInformation("unknown");
        assertFalse(restores(true));
        assertFalse(memory.canConfirmPending());
        memory.hostInformation("macos");
        assertTrue(restores(true));
        memory.interactiveStage("secure-desktop");
        memory.interactiveStage("");
        assertFalse(restores(true));
    }

    @Test public void existingProtectionAndPhysicalUnlockNeverAutoReopenInThisSession() {
        memory.hostInformation("windows");
        memory.interactiveStage("user-desktop");
        status(3, 20);
        status(1, 21);
        assertFalse(restores(true));
        PrivacyScreenMemory unlocked = new PrivacyScreenMemory();
        unlocked.hostInformation("windows");
        unlocked.interactiveStage("user-desktop");
        assertTrue(unlocked.receivePrivacy(report(1, 22, true, 1),
                new PrivacyScreenMemory.Report(22, System.nanoTime(), NOW), screen, NOW));
        assertFalse(unlocked.shouldRestore(true, true, false, screen, NOW));
    }

    @Test public void secondControllersMatchingBroadcastCannotWriteDevicePreference() {
        Profile profile = new Profile();
        memory.hostInformation("windows");
        memory.interactiveStage("user-desktop");
        status(1, 20);
        assertTrue(screen.begin(NOW) > 0);
        memory.finishRestoration();
        // A 已发出人工请求，B 随后开启保护；A 没有收到新的控制端数量快照。
        status(2, 21);
        status(3, 22);
        assertTrue(screen.enabled(NOW));
        assertFalse(screen.pending);
        assertNull(RecentConnections.privacyScreenChoice(profile.preferences));
        assertEquals(0, profile.writes);
        RecentConnections.setPrivacyScreenChoice(profile.preferences, false);
        status(1, 23, true, 1);
        assertEquals(Boolean.FALSE, RecentConnections.privacyScreenChoice(profile.preferences));
        assertEquals(1, profile.writes);
    }

    @Test public void deviceSettingSetClearAndNewSessionRestoreAreIndependent() {
        Profile profile = new Profile();
        assertNull(RecentConnections.privacyScreenChoice(profile.preferences));
        RecentConnections.setPrivacyScreenChoice(profile.preferences, true);
        assertEquals(Boolean.TRUE, RecentConnections.privacyScreenChoice(profile.preferences));
        for (int session = 0; session < 2; ++session) {
            PrivacyScreenMemory next = new PrivacyScreenMemory();
            RemotePrivacyScreen current = new RemotePrivacyScreen();
            next.hostInformation("windows");
            next.interactiveStage("user-desktop");
            assertFalse(next.shouldRestore(true, true, false, current, NOW));
            assertTrue(current.receive(report(1, 1, true, 0), NOW, next.canConfirmPending()));
            assertTrue(next.shouldRestore(RecentConnections.privacyScreenChoice(profile.preferences),
                    true, false, current, NOW));
            next.finishRestoration();
            assertFalse(next.shouldRestore(true, true, false, current, NOW));
        }
        RecentConnections.setPrivacyScreenChoice(profile.preferences, false);
        assertEquals(Boolean.FALSE, RecentConnections.privacyScreenChoice(profile.preferences));
        RecentConnections.setPrivacyScreenChoice(profile.preferences, null);
        assertNull(RecentConnections.privacyScreenChoice(profile.preferences));
    }

    @Test public void profileSeparatesServersDevicesAndLan() {
        Map<String, Profile> profiles = new HashMap<>();
        String server = "Example.test:9099";
        String first = RecentConnections.deviceProfileName(server, "123456789");
        assertEquals(first, RecentConnections.deviceProfileName("example.test:9099", "123456789"));
        Profile firstProfile = profiles.computeIfAbsent(first, key -> new Profile());
        RecentConnections.setPrivacyScreenChoice(firstProfile.preferences, true);
        for (String isolated : new String[]{RecentConnections.deviceProfileName(server, "987654321"),
                RecentConnections.deviceProfileName("example.test:9098", "123456789"),
                RecentConnections.deviceProfileName("another.test:9099", "123456789"),
                RecentConnections.deviceProfileName(server, "192.0.2.1:9099")}) {
            assertNotEquals(first, isolated);
            assertNull(RecentConnections.privacyScreenChoice(
                    profiles.computeIfAbsent(isolated, key -> new Profile()).preferences));
        }
        assertEquals(Boolean.TRUE, RecentConnections.privacyScreenChoice(firstProfile.preferences));
    }

    private static final class Profile {
        final Map<String, Boolean> values = new HashMap<>();
        int writes;
        final SharedPreferences preferences = (SharedPreferences) Proxy.newProxyInstance(
                SharedPreferences.class.getClassLoader(), new Class<?>[]{SharedPreferences.class}, (obj, method, args) -> {
                    switch (method.getName()) {
                        case "contains": return values.containsKey(args[0]);
                        case "getBoolean": return values.getOrDefault(args[0], (Boolean)args[1]);
                        case "edit": return editor();
                        default: throw new UnsupportedOperationException(method.getName());
                    }
                });
        SharedPreferences.Editor editor() {
            return (SharedPreferences.Editor) Proxy.newProxyInstance(SharedPreferences.Editor.class.getClassLoader(),
                    new Class<?>[]{SharedPreferences.Editor.class}, (obj, method, args) -> {
                        switch (method.getName()) {
                            case "putBoolean": values.put((String)args[0], (Boolean)args[1]); return obj;
                            case "remove": values.remove(args[0]); return obj;
                            case "apply": ++writes; return null;
                            default: throw new UnsupportedOperationException(method.getName());
                        }
                    });
        }
    }
}
