package cn.crossdesk.mobile;

import android.app.Notification;
import androidx.test.ext.junit.runners.AndroidJUnit4;
import androidx.test.platform.app.InstrumentationRegistry;
import org.junit.Test;
import org.junit.runner.RunWith;

import static org.junit.Assert.*;

@RunWith(AndroidJUnit4.class)
public class RelayNotificationTest {
    @Test public void collapsedTextAndExpandedTextAreBothInTheNotification() {
        var context = InstrumentationRegistry.getInstrumentation().getTargetContext();
        var builder = new Notification.Builder(context, "remote_connection");
        RemoteSessionService.noticeText(true, true).applyTo(builder);
        var extras = builder.build().extras;
        assertEquals(L10n.tr("正在切换中继…"), extras.getCharSequence(Notification.EXTRA_TEXT).toString());
        assertEquals(L10n.relayRetryMessage(), extras.getCharSequence(Notification.EXTRA_BIG_TEXT).toString());
    }
}
