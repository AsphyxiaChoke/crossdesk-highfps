package cn.crossdesk.mobile;

import org.junit.Test;

import java.awt.Font;
import java.awt.font.FontRenderContext;
import java.io.File;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.HashMap;
import java.util.HexFormat;
import javax.xml.parsers.DocumentBuilderFactory;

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

    @Test public void allTwelveLocalesFitCollapsedRetryAtLargeFontAndKeepExpandedText() throws Exception {
        File resources = new File("src/main/res");
        if (!resources.isDirectory()) resources = new File("apps/android/app/src/main/res");
        File[] locales = resources.listFiles(dir -> new File(dir, "strings.xml").isFile());
        assertNotNull(locales);
        assertEquals(12, locales.length);
        var notice = RemoteSessionService.noticeText(true, true);
        var parser = DocumentBuilderFactory.newInstance().newDocumentBuilder();
        Font font = new Font(Font.SANS_SERIF, Font.PLAIN, 1000);
        FontRenderContext context = new FontRenderContext(null, true, true);
        for (File locale : locales) {
            var entries = parser.parse(new File(locale, "strings.xml")).getElementsByTagName("string");
            var strings = new HashMap<String, String>();
            for (int i = 0; i < entries.getLength(); i++) {
                var entry = entries.item(i);
                strings.put(entry.getAttributes().getNamedItem("name").getNodeValue(), entry.getTextContent());
            }
            String summary = strings.get(resourceKey(notice.summary()));
            String expanded = strings.get(resourceKey(notice.expanded()));
            assertNotNull(locale.getName(), summary);
            assertNotNull(locale.getName(), expanded);
            summary = summary.replace("\"", "");
            assertFalse(locale.getName(), summary.isBlank());
            assertTrue(locale.getName(), summary.length() < expanded.length());
            // 320dp 设备扣除通知边距、图标和展开按钮，折叠正文剩余 212dp。
            // 用本机无衬线字形的实际前进宽度；缺少对应字库时按一个全角字计。
            double width = 0;
            for (int i = 0; i < summary.length(); i++) {
                width += font.canDisplay(summary.charAt(i))
                        ? font.getStringBounds(summary, i, i + 1, context).getWidth() : font.getSize();
            }
            for (int size : new int[]{22, 26}) {
                double dp = width * size / font.getSize();
                assertTrue(locale.getName() + " " + summary + ": " + dp + "dp", dp <= 212);
            }
        }
    }

    private static String resourceKey(String text) throws Exception {
        // 与本地化生成器保持相同的资源键规则，直接检查实际通知使用的两条文案。
        byte[] digest = MessageDigest.getInstance("SHA-256").digest(text.getBytes(StandardCharsets.UTF_8));
        return "text_" + HexFormat.of().formatHex(digest, 0, 8);
    }
}
