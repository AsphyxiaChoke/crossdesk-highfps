package cn.crossdesk.mobile;

import org.junit.Test;

import static org.junit.Assert.*;

public class RemoteSessionNotificationTest {
    @Test public void retryUsesShortLocalizedSummaryAndFullExplanation() {
        for (boolean background : new boolean[]{false, true}) {
            var text = RemoteSessionService.noticeText(true, background);
            assertEquals("正在切换中继…", text.summary());
            assertEquals(L10n.relayRetryMessage(), text.expanded());
            assertTrue(text.summary().length() < text.expanded().length());
            assertNotNull(LocalizationKeys.IDS.get(text.summary()));
            assertNotNull(LocalizationKeys.IDS.get(text.expanded()));
        }
    }

    @Test public void ordinaryNoticesKeepTheirForegroundAndBackgroundText() {
        var foreground = RemoteSessionService.noticeText(false, false);
        var background = RemoteSessionService.noticeText(false, true);
        assertEquals("已启用后台保活，切换应用可继续保持连接", foreground.summary());
        assertEquals("后台保持连接，点按返回远程桌面", background.summary());
        assertNull(foreground.expanded());
        assertNull(background.expanded());
    }
}
