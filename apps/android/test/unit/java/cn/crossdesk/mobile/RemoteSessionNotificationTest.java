package cn.crossdesk.mobile;

import org.junit.Test;

import java.io.File;
import java.nio.charset.StandardCharsets;
import java.security.MessageDigest;
import java.util.HashMap;
import java.util.HashSet;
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

    @Test public void allFourteenLocalesFitCollapsedRetryAtLargeFontAndKeepExpandedText() throws Exception {
        File resources = new File("src/main/res");
        if (!resources.isDirectory()) resources = new File("apps/android/app/src/main/res");
        File[] locales = resources.listFiles(dir -> new File(dir, "strings.xml").isFile());
        assertNotNull(locales);
        assertEquals(14, locales.length);
        var localeDirs = new HashSet<String>();
        var notice = RemoteSessionService.noticeText(true, true);
        var parser = DocumentBuilderFactory.newInstance().newDocumentBuilder();
        for (File locale : locales) {
            localeDirs.add(locale.getName());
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
            for (int size : new int[]{22, 26}) {
                double dp = widthDp(summary, size);
                assertTrue(locale.getName() + " " + summary + ": " + dp + "dp", dp <= 212);
            }
        }
        assertTrue("values-ar must be included", localeDirs.contains("values-ar"));
    }

    @Test public void previousLongSummariesExceedTheCollapsedWidth() {
        assertTrue(widthDp("Retransmissão: reconectando…", 22) > 212);
        assertTrue(widthDp("Переход на ретранслятор…", 22) > 212);
        assertTrue(widthDp("Switching to relay…", 22) <= 212);
        assertTrue(widthDp("Switching to relay…", 26) > 212);
    }

    private static double widthDp(String text, int size) {
        // Roboto 拉丁和西里尔、Arial 希伯来、微软雅黑及 Malgun Gothic 的实测前进宽度。
        // 同字符取最大值，按 1/1000 em 计并向上取整到 25 的倍数；中日韩、阿拉伯语及表外字符按全角计。
        int width = 0;
        for (int i = 0; i < text.length(); i++) {
            width += switch (text.charAt(i)) {
                case ':', 'i', 'l', 'ו' -> 250;
                case '-' -> 300;
                case 'r', 't' -> 350;
                case ' ' -> 375;
                case '/' -> 425;
                case 'y', 'ל' -> 475;
                case 'z', 'т', 'х' -> 500;
                case 'c', 'k', 's', 'ç', 'ş', 'с', 'ר' -> 525;
                case 'a', 'e', 'ã', 'é', 'а', 'е', 'я', 'ב', 'ע' -> 550;
                case 'b', 'd', 'g', 'h', 'n', 'o', 'p', 'u', 'о', 'р', 'ס' -> 575;
                case 'S', 'T', 'л', 'н' -> 600;
                case 'R', 'д', 'מ' -> 625;
                case 'P', 'ת' -> 650;
                case 'A', 'C' -> 675;
                case 'ש' -> 700;
                case 'П' -> 725;
                case 'w' -> 775;
                case 'W', 'm' -> 900;
                default -> 1000;
            };
        }
        return width * size / 1000.0;
    }

    private static String resourceKey(String text) throws Exception {
        // 与本地化生成器保持相同的资源键规则，直接检查实际通知使用的两条文案。
        byte[] digest = MessageDigest.getInstance("SHA-256").digest(text.getBytes(StandardCharsets.UTF_8));
        return "text_" + HexFormat.of().formatHex(digest, 0, 8);
    }
}
