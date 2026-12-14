package cn.crossdesk.mobile;

import org.json.JSONObject;

/** 只决定当前会话是否需要自动开启；设备设置是唯一的偏好写入入口。 */
final class PrivacyScreenMemory {
    private boolean automaticFinished, hostKnown, windowsHost, firstFrame;
    // null 表示从未收到阶段报告；空字符串表示收到报告但无法确认阶段。
    private String interactiveStage;

    void hostInformation(String platform) {
        windowsHost = "windows".equals(platform);
        hostKnown = windowsHost || "linux".equals(platform) || "macos".equals(platform) ||
                "ios".equals(platform) || "android".equals(platform) || "harmonyos".equals(platform);
    }

    void interactiveStage(String stage) {
        interactiveStage = stage == null ? "" : stage;
    }

    boolean receiveServiceStatus(JSONObject event, RemotePrivacyScreen screen) {
        // 解锁回执只说明凭据已被接受，桌面切换以主机服务的阶段报告为准。
        if (event.optInt("type", -1) != 5) return false;
        JSONObject service = event.optJSONObject("service_status");
        interactiveStage(service == null ? "" : service.optString("interactive_stage", ""));
        screen.setInteractiveStage(interactiveStage);
        return true;
    }

    boolean canConfirmPending() {
        return hostKnown && (!windowsHost || "user-desktop".equals(interactiveStage));
    }

    void firstFrame() { firstFrame = true; }

    void observe(RemotePrivacyScreen screen, boolean locallyUnlocked, long now) {
        if (locallyUnlocked || screen.enabled(now)) finishRestoration();
    }

    boolean shouldRestore(Boolean saved, boolean connected, boolean viewOnly, RemotePrivacyScreen screen, long now) {
        if (automaticFinished || !Boolean.TRUE.equals(saved) || !connected || viewOnly || !hostKnown) return false;
        // Windows 必须确认当前交互桌面；未发送阶段报告的其他主机以首帧为证据。
        boolean interactive = "user-desktop".equals(interactiveStage) ||
                (!windowsHost && interactiveStage == null && firstFrame);
        return interactive && screen.desktopAvailable && !screen.pending && screen.fresh(now) &&
                screen.supported && screen.state == 1 && !screen.active();
    }

    void finishRestoration() { automaticFinished = true; }
}
