package cn.crossdesk.mobile;

final class RelayFallbackPolicy {
    enum TurnMode { AUTO, RELAY_ONLY, DISABLED }
    enum Path { UNKNOWN, DIRECT, RELAY }

    // 与 MiniRtcConnectionStatus 一致；关闭与鉴权拒绝也结束本次机会。
    static final int DISCONNECTED = 3, FAILED = 4, CLOSED = 5;

    private final boolean autoId;
    private Path path = Path.UNKNOWN;
    private long pathSince;
    private boolean dtlsReady, hostAdmitted, usedRelay, ended;

    static TurnMode localTurnMode(boolean idSession, boolean relayRetry, boolean proxyRemoteSession,
                                 String signalingProxy) {
        if (!idSession) return TurnMode.DISABLED;
        // 有地址的全量代理由 MiniRTC 强制使用 TURN/TCP；仅代理信令不改变 ICE 模式。
        if (relayRetry || (proxyRemoteSession && !signalingProxy.isEmpty())) return TurnMode.RELAY_ONLY;
        return TurnMode.AUTO;
    }

    RelayFallbackPolicy(boolean idSession, TurnMode turnMode) {
        autoId = idSession && turnMode == TurnMode.AUTO;
    }

    boolean eligible() { return autoId; }

    void observePath(Path observed, boolean srtpActive, long now) {
        if (observed != Path.UNKNOWN && observed != path) {
            path = observed;
            pathSince = now;
        }
        if (observed == Path.RELAY) usedRelay = true;
        // 断线后的统计可能不再显示 SRTP，仍需保留此前的安全建链证据。
        if (srtpActive) dtlsReady = true;
    }

    void hostAdmitted() { hostAdmitted = true; }

    long selectedDuration(long now) { return Math.max(0, now - pathSince); }

    boolean onTerminal(int status) {
        if (ended) return false;
        ended = true;
        return autoId && (status == FAILED || status == DISCONNECTED)
                && path == Path.DIRECT && !usedRelay && dtlsReady && hostAdmitted;
    }
}
