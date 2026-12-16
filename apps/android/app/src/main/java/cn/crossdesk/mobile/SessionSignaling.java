package cn.crossdesk.mobile;

enum SessionSignaling {
    IDENTITY, WAITING_FOR_IDENTITY, CONTROL;

    static SessionSignaling initial(boolean identityPeer, boolean direct, boolean relayRetry) {
        if (identityPeer) return IDENTITY;
        if (direct || relayRetry) return CONTROL;
        return WAITING_FOR_IDENTITY;
    }

    boolean waitsForIdentity() { return this == WAITING_FOR_IDENTITY; }

    SessionSignaling withIdentity(String deviceId) {
        if (waitsForIdentity() && !deviceId.isEmpty()) return CONTROL;
        return this;
    }

    void reportFailure(NativeSession.Listener listener, String reason) {
        if (this == IDENTITY) listener.signalingEnded(reason);
        else listener.ended(reason);
    }
}
