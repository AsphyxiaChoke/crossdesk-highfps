package cn.crossdesk.mobile;

import org.json.JSONException;
import org.json.JSONObject;
import java.nio.charset.StandardCharsets;
import java.util.concurrent.TimeUnit;
import java.util.concurrent.atomic.AtomicBoolean;
import java.util.function.BiConsumer;

/** 只决定当前会话是否需要自动开启；设备设置是唯一的偏好写入入口。 */
final class PrivacyScreenMemory {
    private boolean automaticFinished, hostKnown, windowsHost, firstFrame;
    // null 表示从未收到阶段报告；空字符串表示收到报告但无法确认阶段。
    private String interactiveStage;
    private long appliedReport, statusArrivedNanos;
    private Restoration queued;

    // 纳秒时间用于发送前核对；毫秒时间与界面其余状态共用 elapsedRealtime 时钟。
    record Report(long generation, long arrivedNanos, long elapsedMs) { }

    // 以会话为单位串行登记和投递报告。发送认领也走这把锁，返回后才能调用 JNI。
    static final class Inbox {
        private long latest;

        synchronized void submit(byte[] bytes, long arrivedNanos, long elapsedMs,
                                 BiConsumer<JSONObject, Report> enqueue) {
            JSONObject event;
            try {
                event = new JSONObject(new String(bytes, StandardCharsets.UTF_8));
            } catch (JSONException ignored) { return; }
            int type = event.optInt("type", -1);
            Report report = null;
            if (type == 5 || type == 10 || (type != 14 && event.optJSONObject("host_info") != null)) {
                report = new Report(++latest, arrivedNanos, elapsedMs);
            }
            enqueue.accept(event, report);
        }

        synchronized boolean claim(Restoration request, long now) {
            long ageNanos = System.nanoTime() - request.statusArrivedNanos;
            return ageNanos <= TimeUnit.MILLISECONDS.toNanos(RemotePrivacyScreen.FRESH_MS) && request.claim(latest, now);
        }
    }

    // RTC 只核对不可变的入队证据；主线程撤销和 RTC 发送只能有一方取得请求。
    static final class Restoration {
        final long id;
        private final long report, receivedAt, statusArrivedNanos;
        private final AtomicBoolean waiting = new AtomicBoolean(true);

        Restoration(long request, long report, long receivedAt, long statusArrivedNanos) {
            this.id = request;
            this.report = report;
            this.receivedAt = receivedAt;
            this.statusArrivedNanos = statusArrivedNanos;
        }

        boolean claim(long latestReport, long now) {
            return report == latestReport && now - receivedAt <= RemotePrivacyScreen.FRESH_MS &&
                    waiting.compareAndSet(true, false);
        }
    }

    void applyReport(long report, RemotePrivacyScreen screen) {
        appliedReport = report;
        cancelRestoration(screen);
    }

    Restoration queue(RemotePrivacyScreen screen, long now) {
        long request = screen.begin(now);
        if (request < 0) return null;
        queued = new Restoration(request, appliedReport, screen.receivedAt, statusArrivedNanos);
        return queued;
    }

    void cancelRestoration(RemotePrivacyScreen screen) {
        if (queued == null || !queued.waiting.compareAndSet(true, false)) return;
        if (screen.requestId == queued.id) screen.pending = false;
        queued = null;
    }

    void complete(Restoration request, boolean attempted, RemotePrivacyScreen screen) {
        if (queued != request) return;
        if (attempted) finishRestoration();
        else cancelRestoration(screen);
    }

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

    boolean receivePrivacy(JSONObject event, Report report, RemotePrivacyScreen screen, long now) {
        boolean hadStatus = screen.received;
        long unlock = screen.localUnlockRevision;
        if (!screen.receive(event, report.elapsedMs(), canConfirmPending())) return false;
        // 阶段报告和未采纳的旧状态都不能延长最近一次有效隐私状态的寿命。
        statusArrivedNanos = report.arrivedNanos();
        boolean locallyUnlocked = hadStatus && (int)(screen.localUnlockRevision - unlock) > 0;
        if (locallyUnlocked || screen.enabled(now)) finishRestoration();
        return true;
    }

    boolean shouldRestore(Boolean saved, boolean connected, boolean viewOnly, RemotePrivacyScreen screen, long now) {
        if (automaticFinished || queued != null || !Boolean.TRUE.equals(saved) || !connected || viewOnly || !hostKnown) return false;
        // Windows 必须确认当前交互桌面；未发送阶段报告的其他主机以首帧为证据。
        boolean interactive = "user-desktop".equals(interactiveStage) ||
                (!windowsHost && interactiveStage == null && firstFrame);
        return interactive && screen.desktopAvailable() && !screen.pending && screen.fresh(now) &&
                screen.supported && screen.state == 1 && !screen.active();
    }

    void finishRestoration() {
        queued = null;
        automaticFinished = true;
    }
}
