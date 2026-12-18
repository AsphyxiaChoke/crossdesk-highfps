package cn.crossdesk.mobile;

/** 会话和控件只按实例比较；重连到同一台电脑也不能沿用旧操作。 */
record SessionTarget(Object session, Object controls, int displayId, String displayKey) {
    static boolean ownsSession(Object owner, Object current, Object retained, boolean closed) {
        return owner != null && !closed && owner == current && (retained == null || owner == retained);
    }

    boolean matches(Object current, Object panel, int selected, String key) {
        return session == current && controls == panel && displayId == selected && displayKey.equals(key);
    }
}
