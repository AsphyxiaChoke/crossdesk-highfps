package cn.crossdesk.mobile;

import android.content.Context;
import android.content.SharedPreferences;
import org.json.JSONArray;
import org.json.JSONObject;
import java.io.File;
import java.util.UUID;

/** Main-thread session state; never retains a stopped Activity or its Views. */
final class BackgroundSession implements NativeSession.Listener {
    final Context context;
    NativeSession session;
    // Own the identity connection only while the Activity is stopped.
    NativeSession signaling;
    final String token = UUID.randomUUID().toString();
    final String host, remote;
    final int port;
    NativeSession.Listener view;
    String identity = "", platform = "", clipboard = "", fileStatus = "", endReason = "";
    JSONArray displays = new JSONArray();
    RemoteVideoSettings videoSettings;
    RemoteDisplayResolutions displayResolutions=new RemoteDisplayResolutions();
    int signalState, selectedDisplay, width, height;
    boolean muted, remoteServiceAvailable, background, ended, retrying;
    private final SharedPreferences defaults;
    File receivedFile;

    BackgroundSession(Context context, NativeSession session, String host, int port, String remote,
                      SharedPreferences defaults) {
        this.context = context.getApplicationContext();
        this.session = session; this.host = host; this.port = port; this.remote = remote;
        this.defaults = defaults;
    }
    void attach(NativeSession.Listener listener) { view = listener; }
    void detach(NativeSession.Listener listener) { if (view == listener) view = null; }
    void setBackground(boolean value) {
        if (background == value || ended) return;
        background = value;
        // With no visible window, release rendering buffers and stop remote
        // audio. The RTC/control connection and file transfers remain alive.
        if (value) session.surface(null);
        session.control(2, value || muted ? 0 : 1);
        RemoteSessionService.refresh(this);
    }
    void finish(String reason) {
        if (ended) return;
        ended = true; endReason = reason; clipboard = "";
        session.close();
        if (signaling != null) { signaling.close(); signaling = null; }
        RemoteSessionService.release(context, this);
        NativeSession.Listener listener = view; view = null;
        if (listener != null) listener.ended(reason);
    }
    @Override public void disconnectLockChanged() { if (view != null) view.disconnectLockChanged(); }
    @Override public void ended(String reason) { finish(reason); }
    @Override public void signalingEnded(String reason) {
        signaling = null; signalState = -1; identity = "";
    }
    @Override public void passwordRejected() { finish(L10n.tr("远端访问密码已失效，请重新连接")); }
    @Override public boolean reconnecting(NativeSession old, NativeSession replacement) {
        if (ended || session != old || (view != null && !view.reconnecting(old, replacement))) return false;
        session = replacement;
        retrying = true;
        platform = clipboard = fileStatus = "";
        width = height = selectedDisplay = 0;
        displays = new JSONArray();
        receivedFile = null;
        remoteServiceAvailable = false;
        var metrics = context.getResources().getDisplayMetrics();
        videoSettings = new RemoteVideoSettings(defaults, Math.max(metrics.widthPixels, metrics.heightPixels));
        displayResolutions = new RemoteDisplayResolutions();
        RemoteSessionService.refresh(this);
        return true;
    }
    @Override public void connected() {
        if (!retrying) return;
        retrying = false;
        if (background || muted) session.control(2, 0);
        if (view != null) view.connected();
        RemoteSessionService.refresh(this);
    }
    @Override public void status(String message) { if (view != null) view.status(message); }
    @Override public void signaling(int state, String id) {
        signalState = state; identity = id;
        if (view != null) view.signaling(state, id);
    }
    @Override public void cursorChanged(int shape, RemoteCursorBitmap bitmap) { if (view != null) view.cursorChanged(shape, bitmap); }
    @Override public void data(JSONObject message) {
        if (view != null) { view.data(message); return; }
        RemoteDisplayResolutions.Display confirmed=displayResolutions.receive(message);
        if(confirmed!=null)session.rememberDisplayResolution(confirmed);
        if (message.optInt("type", -1) == 12 && videoSettings != null) videoSettings.receive(message);
        if (message.optInt("type", -1) == 5) {
            JSONObject service = message.optJSONObject("service_status");
            remoteServiceAvailable = service != null && service.optBoolean("available", false);
        }
        JSONObject info = message.optJSONObject("host_info");
        if (info != null) {
            platform = info.optString("platform", "");
            JSONArray values = info.optJSONArray("displays"); if (values != null) displays = values;
            if (videoSettings != null) videoSettings.setSupported(info.optBoolean("supports_video_settings", false), info.optBoolean("supports_high_frame_rate", false));
        }
    }
    @Override public void videoSize(int w, int h) {
        width = w; height = h;
        if (view != null) view.videoSize(w, h);
    }
    @Override public void clipboard(String text) { clipboard = text; if (view != null) view.clipboard(text); }
    @Override public void statistics(RemoteNetworkStatistics.Snapshot value) { if (view != null) view.statistics(value); }
    @Override public void fileTransfer(String name, double progress, boolean sending, File received) {
        if (received != null) receivedFile = received;
        fileStatus = progress < 0 ? L10n.format("{0} 传输失败", name) : (sending ? L10n.tr("发送 ") : L10n.tr("接收 ")) + name
                + (progress >= 1 ? L10n.tr(" · 已完成") : " · " + (int)(progress * 100) + "%");
        if (view != null) view.fileTransfer(name, progress, sending, received);
    }
    @Override public void controlFeedback(String text) { if (view != null) view.controlFeedback(text); }
    @Override public void displayResolutionFailed(long requestId) { if(view!=null)view.displayResolutionFailed(requestId);else displayResolutions.expire(requestId); }
    @Override public void microphoneChanged() { if (view != null) view.microphoneChanged(); }
    @Override public void privacyChanged() { if (view != null) view.privacyChanged(); }
    @Override public void presence(JSONObject message) { if (view != null) view.presence(message); }
}
