package cn.crossdesk.mobile;

import org.junit.Test;

import static cn.crossdesk.mobile.RelayFallbackPolicy.*;
import static org.junit.Assert.*;

public class RelayFallbackPolicyTest {
    private RelayFallbackPolicy established(boolean id, TurnMode mode, Path path) {
        RelayFallbackPolicy policy = new RelayFallbackPolicy(id, mode);
        policy.observePath(path, false, 1_000);
        policy.hostAdmitted();
        policy.observePath(path, true, 2_000);
        return policy;
    }

    @Test public void establishedDirectIceFailureCanRetryExactlyOnce() {
        RelayFallbackPolicy policy = established(true, TurnMode.AUTO, Path.DIRECT);
        policy.observePath(Path.UNKNOWN, false, 31_000);
        assertEquals(30_000, policy.selectedDuration(31_000));
        assertTrue(policy.onTerminal(FAILED));
        assertFalse(policy.onTerminal(DISCONNECTED));
    }

    @Test public void establishedDirectDisconnectionCanRetry() {
        assertTrue(established(true, TurnMode.AUTO, Path.DIRECT).onTerminal(DISCONNECTED));
    }

    @Test public void forcedRelayRetryAndFullProxyCannotRetryAgain() {
        assertFalse(established(true, TurnMode.RELAY_ONLY, Path.RELAY).onTerminal(FAILED));
        assertFalse(established(true, TurnMode.RELAY_ONLY, Path.DIRECT).onTerminal(DISCONNECTED));
    }

    @Test public void existingRelayNeverTriggersEvenIfItUpgradedToDirect() {
        assertFalse(established(true, TurnMode.AUTO, Path.RELAY).onTerminal(FAILED));
        RelayFallbackPolicy upgraded = established(true, TurnMode.AUTO, Path.RELAY);
        upgraded.observePath(Path.DIRECT, true, 10_000);
        assertFalse(upgraded.onTerminal(FAILED));
    }

    @Test public void manualCloseAndAuthenticationFailuresCannotTrigger() {
        for (int status : new int[]{CLOSED, 6, 7, 8, 9}) {
            RelayFallbackPolicy policy = established(true, TurnMode.AUTO, Path.DIRECT);
            assertFalse(policy.onTerminal(status));
            assertFalse(policy.onTerminal(FAILED));
        }
    }

    @Test public void datagramNegotiationOrDtlsFailureWithoutSecureAdmissionCannotRetry() {
        RelayFallbackPolicy noDtls = new RelayFallbackPolicy(true, TurnMode.AUTO);
        noDtls.observePath(Path.DIRECT, false, 1_000);
        noDtls.hostAdmitted();
        assertFalse(noDtls.onTerminal(FAILED));

        RelayFallbackPolicy noAdmission = new RelayFallbackPolicy(true, TurnMode.AUTO);
        noAdmission.observePath(Path.DIRECT, true, 1_000);
        assertFalse(noAdmission.onTerminal(FAILED));

        assertFalse(established(true, TurnMode.AUTO, Path.UNKNOWN).onTerminal(FAILED));
    }

    @Test public void lanOrDisabledRelayCannotRetry() {
        assertFalse(established(false, TurnMode.AUTO, Path.DIRECT).onTerminal(FAILED));
        assertFalse(established(true, TurnMode.DISABLED, Path.DIRECT).onTerminal(DISCONNECTED));
    }

    @Test public void onlyAConfiguredFullProxyOrRelayRetryDisablesAutoForIdSessions() {
        assertEquals(TurnMode.RELAY_ONLY, localTurnMode(true, false, true, "proxy:8080"));
        assertEquals(TurnMode.RELAY_ONLY, localTurnMode(true, true, false, ""));
        assertEquals(TurnMode.AUTO, localTurnMode(true, false, true, ""));
        assertEquals(TurnMode.AUTO, localTurnMode(true, false, false, "proxy:8080"));
        assertEquals(TurnMode.AUTO, localTurnMode(true, false, false, ""));
        assertEquals(TurnMode.DISABLED, localTurnMode(false, false, false, ""));
    }

    @Test public void aNewManualConnectionHasItsOwnAllowance() {
        assertTrue(established(true, TurnMode.AUTO, Path.DIRECT).onTerminal(FAILED));
        assertTrue(established(true, TurnMode.AUTO, Path.DIRECT).onTerminal(FAILED));
    }
}
