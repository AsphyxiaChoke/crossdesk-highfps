package cn.crossdesk.mobile;

import android.content.SharedPreferences;

/**
 * 设置页和会话菜单共用虚拟鼠标显隐偏好，独立于指针模式。
 */
final class VirtualMousePreference {
    static final String KEY = "virtualMouseVisible";
    private final SharedPreferences preferences;

    VirtualMousePreference(SharedPreferences preferences) {
        this.preferences = preferences;
    }

    /** 未保存过偏好时延续原有的默认显示行为。 */
    boolean visible() {
        return preferences.getBoolean(KEY, true);
    }

    void setVisible(boolean value) {
        preferences.edit().putBoolean(KEY, value).apply();
    }

    /** 保存本次切换，让后续连接沿用该选择。 */
    boolean toggle() {
        boolean next = !visible();
        setVisible(next);
        return next;
    }

    /** 游戏、原生触控、画中画和连接等待只影响当前显示。 */
    static boolean shown(boolean preference, boolean gameMode, boolean nativeTouch,
                         boolean pictureInPicture, boolean waiting) {
        return preference && !gameMode && !nativeTouch && !pictureInPicture && !waiting;
    }
}
