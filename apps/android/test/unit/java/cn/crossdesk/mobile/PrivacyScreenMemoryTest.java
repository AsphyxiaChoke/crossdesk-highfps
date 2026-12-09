package cn.crossdesk.mobile;

import android.content.SharedPreferences;
import org.json.JSONObject;
import org.junit.Test;

import java.lang.reflect.Proxy;
import java.util.HashMap;
import java.util.Map;

import static org.junit.Assert.*;

public class PrivacyScreenMemoryTest {
    private static final long NOW = 100000;
    private final PrivacyScreenMemory memory = new PrivacyScreenMemory();
    private final RemotePrivacyScreen screen = new RemotePrivacyScreen();

    private static JSONObject report(int state, long revision, boolean supported, long unlockRevision) {
        return new JSONObject().put("type", 10).put("privacy_status", new JSONObject()
                .put("state", state).put("revision", revision).put("supported", supported)
                .put("overlay_active", state == 3).put("remote_paused", false)
                .put("input_block_supported", true).put("input_blocked", state == 3)
                .put("reason", "").put("local_unlock_revision", unlockRevision));
    }

    private Boolean status(int state, long revision, boolean supported, long unlockRevision, long receivedAt, long now) {
        boolean unlocked = screen.received && (int)(unlockRevision - screen.localUnlockRevision) > 0;
        assertTrue(screen.receive(report(state, revision, supported, unlockRevision), receivedAt));
        return memory.observe(screen, unlocked, screen.desktopAvailable, now);
    }

    private void status(int state, long revision) { assertNull(status(state, revision, true, 0, NOW, NOW)); }

    private boolean restores(Boolean choice) { return memory.shouldRestore(choice, true, false, screen, NOW); }

    private void windows(boolean known, boolean others) { memory.hostInformation("windows", known, others); }

    @Test public void restoreRequiresSavedOnConnectedControlFreshOffAndInteractiveHost() {
        assertFalse(restores(true));
        windows(true, false);
        memory.firstFrame();
        status(1, 20);
        assertFalse(restores(true));
        memory.interactiveStage("credential-ui");
        memory.interactiveStage("");
        assertFalse(restores(true));
        memory.interactiveStage("user-desktop");
        assertFalse(restores(null));
        assertFalse(restores(false));
        assertFalse(memory.shouldRestore(true, false, false, screen, NOW));
        assertFalse(memory.shouldRestore(true, true, true, screen, NOW));
        assertFalse(memory.shouldRestore(true, true, false, screen, NOW + 5001));
        assertNull(status(1, 20, false, 0, NOW, NOW));
        assertFalse(restores(true));
        status(1, 20);
        screen.pending = true;
        assertFalse(restores(true));
        screen.pending = false;
        assertTrue(restores(true));
        memory.automaticRequested();
        status(1, 20);
        assertFalse(restores(true));
    }

    @Test public void frameMakesNonWindowsReadyAndNewSessionCanRestoreIndependently() {
        memory.hostInformation("macos", true, false);
        status(1, 1);
        assertFalse(restores(true));
        memory.firstFrame();
        assertTrue(restores(true));
        memory.automaticRequested();
        assertFalse(restores(true));
        PrivacyScreenMemory next = new PrivacyScreenMemory();
        next.hostInformation("macos", true, false);
        next.firstFrame();
        assertFalse(next.shouldRestore(true, true, false, new RemotePrivacyScreen(), NOW));
        assertTrue(next.shouldRestore(true, true, false, screen, NOW));
    }

    @Test public void existingProtectionAndPhysicalUnlockNeverAutoReopenInThisSession() {
        windows(true, false);
        memory.interactiveStage("user-desktop");
        status(3, 20);
        status(1, 21);
        assertFalse(restores(true));

        PrivacyScreenMemory unlocked = new PrivacyScreenMemory();
        unlocked.hostInformation("windows", true, false);
        unlocked.interactiveStage("user-desktop");
        unlocked.observe(screen, true, true, NOW);
        assertFalse(unlocked.shouldRestore(true, true, false, screen, NOW));
    }

    @Test public void manualPersistsOnlyNewerMatchingTerminalAfterSubmission() {
        windows(true, false);
        status(1, 20);
        memory.manualRequest(1, true, screen, NOW);
        memory.submitted(1, true);
        status(1, 20);
        assertFalse(screen.receive(report(3, 19, true, 0), NOW));
        assertFalse(screen.receive(new JSONObject().put("type", 10), NOW));
        status(2, 21);
        assertEquals(Boolean.TRUE, status(3, 22, true, 0, NOW, NOW));
        status(3, 22);
        memory.manualRequest(2, false, screen, NOW);
        memory.submitted(2, true);
        status(4, 23);
        assertEquals(Boolean.FALSE, status(1, 24, true, 0, NOW, NOW));
        assertFalse(restores(true));
    }

    @Test public void wrongRequestPrematureStatusAndSendFailureDoNotPersist() {
        windows(true, false);
        status(1, 20);
        memory.manualRequest(1, true, screen, NOW);
        memory.submitted(9, true);
        status(2, 21);
        memory.submitted(1, true);
        status(3, 22);
        memory.manualRequest(2, false, screen, NOW);
        memory.submitted(2, false);
        status(1, 23);
        memory.manualRequest(3, true, screen, NOW);
        memory.submitted(3, true);
        status(1, 24);
        status(3, 25);
    }

    @Test public void ambiguousMissingOrOtherControllerNeverPersistsEvenIfItLeaves() {
        status(1, 1);
        windows(false, false);
        memory.manualRequest(1, true, screen, NOW);
        memory.submitted(1, true);
        windows(true, false);
        status(3, 2);
        memory.manualRequest(2, false, screen, NOW);
        memory.submitted(2, true);
        windows(true, true);
        windows(true, false);
        status(1, 3);
    }

    @Test public void rejectionUnsupportedTimeoutStaleAndLocalUnlockCancelPersistence() {
        windows(true, false);
        status(1, 1);
        memory.manualRequest(1, true, screen, NOW);
        memory.submitted(1, true);
        status(5, 2);
        status(1, 3);
        memory.manualRequest(2, true, screen, NOW);
        memory.submitted(2, true);
        assertNull(status(0, 3, false, 0, NOW, NOW));
        status(3, 4);
        memory.manualRequest(3, false, screen, NOW);
        memory.submitted(3, true);
        assertNull(status(1, 5, true, 0, NOW, NOW + 5001));
        memory.manualRequest(4, true, screen, NOW);
        memory.submitted(4, true);
        assertNull(status(3, 6, true, 0, NOW + 15000, NOW + 15000));
        memory.manualRequest(5, false, screen, NOW);
        memory.submitted(5, true);
        assertNull(status(1, 7, true, 1, NOW, NOW));
    }

    @Test public void relockViewOnlyDesktopTransitionAndAnotherSessionDoNotSave() {
        windows(true, false);
        status(1, 1);
        memory.manualRequest(1, null, screen, NOW);
        memory.submitted(1, true);
        status(3, 2);
        memory.manualRequest(2, false, screen, NOW);
        memory.submitted(2, true);
        memory.cancelManual();
        status(1, 3);
        memory.manualRequest(3, true, screen, NOW);
        memory.submitted(3, true);
        memory.interactiveStage("secure-desktop");
        memory.interactiveStage("user-desktop");
        status(3, 4);
        memory.manualRequest(4, false, screen, NOW);
        memory.submitted(4, true);
        PrivacyScreenMemory next = new PrivacyScreenMemory();
        next.hostInformation("windows", true, false);
        RemotePrivacyScreen freshScreen = new RemotePrivacyScreen();
        assertTrue(freshScreen.receive(report(1, 5, true, 0), NOW));
        assertNull(next.observe(freshScreen, false, true, NOW));
    }

    @Test public void privacyChoiceIsTriStateAndProfileSeparatesServersDevicesAndLan() {
        Map<String, Map<String, Boolean>> profiles = new HashMap<>();
        String server = "Example.test:9099";
        String first = RecentConnections.deviceProfileName(server, "123456789");
        assertEquals(first, RecentConnections.deviceProfileName("example.test:9099", "123456789"));
        Map<String, Boolean> firstValues = profiles.computeIfAbsent(first, key -> new HashMap<>());
        SharedPreferences firstProfile = preferences(firstValues);
        assertNull(RecentConnections.privacyScreenChoice(firstProfile));
        firstValues.put(PrivacyScreenMemory.KEY, true);
        assertEquals(Boolean.TRUE, RecentConnections.privacyScreenChoice(firstProfile));
        for (String isolated : new String[]{RecentConnections.deviceProfileName(server, "987654321"),
                RecentConnections.deviceProfileName("example.test:9098", "123456789"),
                RecentConnections.deviceProfileName("another.test:9099", "123456789"),
                RecentConnections.deviceProfileName(server, "192.0.2.1:9099")}) {
            assertNotEquals(first, isolated);
            assertNull(RecentConnections.privacyScreenChoice(
                    preferences(profiles.computeIfAbsent(isolated, key -> new HashMap<>()))));
        }
        firstValues.put(PrivacyScreenMemory.KEY, false);
        assertEquals(Boolean.FALSE, RecentConnections.privacyScreenChoice(firstProfile));
        firstValues.remove(PrivacyScreenMemory.KEY);
        assertNull(RecentConnections.privacyScreenChoice(firstProfile));
    }

    private static SharedPreferences preferences(Map<String, Boolean> values) {
        return (SharedPreferences)Proxy.newProxyInstance(SharedPreferences.class.getClassLoader(),
                new Class<?>[]{SharedPreferences.class}, (obj, method, args) -> {
                    if ("contains".equals(method.getName())) return values.containsKey(args[0]);
                    if ("getBoolean".equals(method.getName())) return values.getOrDefault(args[0], (Boolean)args[1]);
                    throw new UnsupportedOperationException(method.getName());
                });
    }
}
