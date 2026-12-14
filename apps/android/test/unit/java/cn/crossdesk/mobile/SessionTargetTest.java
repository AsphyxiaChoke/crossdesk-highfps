package cn.crossdesk.mobile;

import org.junit.Test;

import static org.junit.Assert.*;

public class SessionTargetTest {
    private final Object first = new Object(), retry = new Object(), controls = new Object();

    @Test public void sameRemoteAndSameModesDoNotTransferDialogOwnership() {
        SessionTarget secondary = new SessionTarget(first, controls, 1, "B");
        assertTrue(secondary.matches(first, controls, 1, "B"));
        assertFalse(secondary.matches(retry, controls, 1, "B"));
        assertFalse(secondary.matches(first, new Object(), 1, "B"));
        assertFalse(secondary.matches(first, controls, 0, "B"));
        assertFalse(secondary.matches(first, controls, 1, "replacement"));
        Object rebuilt = new Object();
        assertFalse(secondary.matches(retry, rebuilt, 0, "A"));
        SessionTarget primary = new SessionTarget(retry, rebuilt, 0, "A");
        assertTrue(primary.matches(retry, rebuilt, 0, "A"));
    }

    @Test public void detachedActivityCannotEndTheNewRetainedConnectionOrSubmitAnOldFile() {
        // 后台替换后，Activity 的 session 与文件选择记录可能仍然同时指向旧对象。
        assertFalse(SessionTarget.ownsSession(first, first, retry, true));
        assertFalse(SessionTarget.ownsSession(first, first, retry, false));
        assertFalse(SessionTarget.ownsSession(first, first, first, true));
        assertFalse(SessionTarget.ownsSession(first, retry, retry, false));
        assertTrue(SessionTarget.ownsSession(retry, retry, retry, false));
    }

    @Test public void originalDocumentOwnerKeepsTimeoutWithAndWithoutBackgroundService() {
        assertTrue(SessionTarget.ownsSession(first, first, null, false));
        assertTrue(SessionTarget.ownsSession(first, first, first, false));
        assertFalse(SessionTarget.ownsSession(first, first, null, true));
        assertFalse(SessionTarget.ownsSession(first, null, null, false));
    }
}
