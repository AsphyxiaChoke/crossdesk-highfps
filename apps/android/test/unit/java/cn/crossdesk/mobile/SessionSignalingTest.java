package cn.crossdesk.mobile;

import org.json.JSONObject;
import org.junit.Test;

import static org.junit.Assert.*;

public class SessionSignalingTest {
    @Test public void identityFailureEndsAnInitialConnectionThatStillNeedsAnId() {
        var activity = new SessionListener(SessionSignaling.initial(false, false, false).withIdentity(""));
        SessionSignaling.IDENTITY.reportFailure(activity, "identity failure");
        assertEquals("identity failure", activity.identityError);
        assertEquals("identity failure", activity.endedReason);
    }

    @Test public void identityFailureDoesNotEndInitialControlAfterIdentitySubmission() {
        var activity = new SessionListener(SessionSignaling.initial(false, false, false).withIdentity("local"));
        SessionSignaling.IDENTITY.reportFailure(activity, "identity failure");
        assertEquals("identity failure", activity.identityError);
        assertNull(activity.endedReason);
    }

    @Test public void relayRetryIgnoresIdentityFailureButReportsItsOwnFailure() {
        SessionSignaling retry = SessionSignaling.initial(false, false, true);
        var activity = new SessionListener(retry);
        assertSame(retry, retry.withIdentity("different"));
        SessionSignaling.IDENTITY.reportFailure(activity, "identity failure");
        assertEquals("identity failure", activity.identityError);
        assertNull(activity.endedReason);

        retry.reportFailure(activity, "relay control failure");
        assertEquals("identity failure", activity.identityError);
        assertEquals("relay control failure", activity.endedReason);
    }

    @Test public void reconnectingIdentityCannotRestartOrCancelAnIndependentPeer() {
        for (SessionSignaling control : new SessionSignaling[]{
                SessionSignaling.initial(false, false, false).withIdentity("local"),
                SessionSignaling.initial(false, false, true),
                SessionSignaling.initial(false, true, false)}) {
            var activity = new SessionListener(control);
            for (String identity : new String[]{"", "local", "replacement"}) {
                SessionSignaling.IDENTITY.reportFailure(activity, "identity offline");
                assertNull(activity.endedReason);
                assertSame(control, control.withIdentity(identity));
            }
            control.reportFailure(activity, "control offline");
            assertEquals("control offline", activity.endedReason);
        }
    }

    private static final class SessionListener implements NativeSession.Listener {
        private final SessionSignaling session;
        String identityError, endedReason;

        SessionListener(SessionSignaling session) { this.session = session; }

        @Override public void signalingEnded(String reason) {
            identityError = reason;
            if (session.waitsForIdentity()) ended(reason);
        }
        @Override public void ended(String reason) { endedReason = reason; }
        @Override public void status(String message) {}
        @Override public void connected() {}
        @Override public void data(JSONObject message) {}
        @Override public void videoSize(int width, int height) {}
        @Override public void clipboard(String text) {}
        @Override public void statistics(RemoteNetworkStatistics.Snapshot value) {}
    }
}
