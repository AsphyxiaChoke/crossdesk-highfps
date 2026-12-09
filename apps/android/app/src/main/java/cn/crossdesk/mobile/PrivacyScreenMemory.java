package cn.crossdesk.mobile;

/** 仅跟踪当前远程会话的用户意图；由主线程访问。 */
final class PrivacyScreenMemory {
    static final String KEY = "privacyScreenEnabled";
    private static final long REQUEST_TIMEOUT_MS = 15000;
    private boolean automaticFinished, soleController;
    private boolean hostKnown, windowsHost, firstFrame;
    private String interactiveStage = "";
    private ManualRequest manual;

    private static final class ManualRequest {
        final long id, revision, unlockRevision, startedAt;
        final boolean enable;
        boolean submitted;

        ManualRequest(long id, boolean enable, RemotePrivacyScreen screen, long now) {
            this.id = id;
            this.enable = enable;
            revision = screen.revision;
            unlockRevision = screen.localUnlockRevision;
            startedAt = now;
        }
    }

    void hostInformation(String platform, boolean reportsControllerPolicy, boolean hasOtherControllers) {
        hostKnown = !platform.isEmpty();
        windowsHost = "windows".equals(platform);
        // 旧协议有锁屏策略字段才会报告控制端数量；单人时省略数量字段。
        soleController = reportsControllerPolicy && !hasOtherControllers;
        if (!soleController) manual = null;
    }

    void interactiveStage(String stage) {
        // 空状态不能解除已知的安全桌面状态。
        if (!stage.isEmpty()) interactiveStage = stage;
        if (knownNonInteractive()) manual = null;
    }

    private boolean knownNonInteractive() {
        return !interactiveStage.isEmpty() && !"user-desktop".equals(interactiveStage);
    }

    void firstFrame() { firstFrame = true; }

    void manualRequest(long id, Boolean enable, RemotePrivacyScreen screen, long now) {
        automaticFinished = true;
        manual = enable != null && soleController && !knownNonInteractive() ? new ManualRequest(id, enable, screen, now) : null;
    }

    void submitted(long id, boolean sent) {
        if (manual == null || manual.id != id) return;
        if (sent) manual.submitted = true;
        else manual = null;
    }

    void cancelManual() { manual = null; }

    void expire(long now) {
        if (manual != null && now - manual.startedAt >= REQUEST_TIMEOUT_MS) manual = null;
    }

    Boolean observe(RemotePrivacyScreen screen, boolean locallyUnlocked, boolean interactive, long now) {
        if (locallyUnlocked || screen.enabled(now)) automaticFinished = true;
        expire(now);
        ManualRequest request = manual;
        if (request == null) return null;
        if (locallyUnlocked || screen.localUnlockRevision != request.unlockRevision || !interactive || knownNonInteractive() ||
                !screen.fresh(now) || !screen.supported || screen.state == 5) {
            manual = null;
            return null;
        }
        if ((int)(screen.revision - request.revision) <= 0) return null;
        // RTC 同一队列先回报提交结果，再分发这次请求引发的状态。提前变化归属不明。
        if (!request.submitted) {
            manual = null;
            return null;
        }
        if (screen.state == 2 || screen.state == 4) {
            if ((screen.state == 2) != request.enable) manual = null;
            return null;
        }
        manual = null;
        if (request.enable ? screen.enabled(now) : screen.state == 1 && !screen.active()) return request.enable;
        return null;
    }

    boolean shouldRestore(Boolean saved, boolean connected, boolean viewOnly, RemotePrivacyScreen screen, long now) {
        if (automaticFinished || !Boolean.TRUE.equals(saved) || !connected || viewOnly || !hostKnown) return false;
        // Windows 等待主机确认真实交互桌面，其他主机没有阶段消息时以首帧为证据。
        boolean interactive = "user-desktop".equals(interactiveStage) ||
                (!windowsHost && interactiveStage.isEmpty() && firstFrame);
        return interactive && screen.desktopAvailable && !screen.pending && screen.fresh(now) &&
                screen.supported && screen.state == 1 && !screen.active();
    }

    void automaticRequested() { automaticFinished = true; }
}
