package cn.crossdesk.mobile;

import org.json.JSONArray;
import org.json.JSONObject;
import org.junit.Test;

import java.util.concurrent.FutureTask;

import static org.junit.Assert.*;

public class ClipboardSyncTest {
    private final ClipboardSync.Automatic automatic = new ClipboardSync.Automatic();

    @Test public void clipboardDialogExpiresOnFirstDisplayReportAndSameIndexReplacement() throws Exception {
        Object session = new Object(), controls = new Object();
        RemoteDisplayResolutions displays = new RemoteDisplayResolutions();
        SessionTarget initial = new SessionTarget(session, controls, 0, "");
        SessionTarget second = new SessionTarget(session, controls, 1, "B");
        for (String key : new String[]{"B", "C"}) {
            JSONArray screens = new JSONArray();
            for (String name : new String[]{"A", key}) {
                screens.put(new JSONObject().put("display_id", screens.length()).put("display_key", name)
                        .put("width", 1920).put("height", 1080).put("modes", new JSONArray()));
            }
            displays.receive(new JSONObject().put("type", 3)
                    .put("host_info", new JSONObject().put("display_resolutions", screens)), display -> {});
            assertFalse(initial.matches(session, controls, 0, displays.display(0).key));
            assertEquals("B".equals(key), second.matches(session, controls, 1, displays.display(1).key));
        }
    }

    @Test public void queuedSendCannotResumeWithANewGrant() {
        automatic.start();
        var queued = automatic.capture();
        assertTrue(queued.getAsBoolean());
        automatic.stop();
        assertFalse(queued.getAsBoolean());
        automatic.start();
        assertFalse(queued.getAsBoolean());
        assertTrue(automatic.capture().getAsBoolean());
    }

    @Test public void incomingWhileOffOrUnfocusedCannotUseLaterPermission() {
        var beforeConsent = automatic.capture();
        automatic.start();
        assertFalse(beforeConsent.getAsBoolean());
        var beforePause = automatic.capture();
        automatic.stop();
        var duringPause = automatic.capture();
        automatic.start();
        assertFalse(beforePause.getAsBoolean());
        assertFalse(duringPause.getAsBoolean());
        assertTrue(automatic.capture().getAsBoolean());
    }

    @Test public void callbackAndRtcObserveTheSameRevocationAcrossThreads() throws Exception {
        automatic.start();
        var callback = new FutureTask<>(automatic::capture);
        new Thread(callback).start();
        var received = callback.get();
        automatic.stop();
        automatic.start();
        var rtc = new FutureTask<>(received::getAsBoolean);
        new Thread(rtc).start();
        assertFalse(rtc.get());
    }
}
