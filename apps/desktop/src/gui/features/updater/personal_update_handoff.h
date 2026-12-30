#pragma once

#include <cstddef>
#include <cstdint>
#include <optional>
#include <set>
#include <string>
#include <vector>

#include "personal_update_core.h"

namespace crossdesk::personal_update {

enum class PreflightBlockReason {
  None,
  PortableChannel,
  NoVerifiedDownload,
  TransferOrFileSession,
  ConnectionTransitioning,
  DesktopLockedOrUnavailable,
  HostOrInstallUnavailable,
  DisconnectLockRequired,
};

enum class PreflightAction {
  Blocked,
  InstallIdle,
  NeedConfirm,
};

enum class SessionDirection {
  None,
  Inbound,
  Outbound,
  Both,
};

enum class OutboundSessionOtaClass {
  Ignore,
  SteadyOutbound,
  TransferOrFile,
  Transitioning,
};

struct OutboundSessionOtaState {
  bool closing = false;
  bool files_only = false;
  bool was_connected = false;
  bool connected = false;
  bool polling_join = false;
  bool has_active_cleanup = false;
  bool in_recovery = false;
  bool lan_unquiesced = false;
};

inline OutboundSessionOtaClass ClassifyOutboundSessionForOta(
    const OutboundSessionOtaState& state) {
  if (state.closing) {
    return (state.has_active_cleanup || state.in_recovery ||
            state.lan_unquiesced)
               ? OutboundSessionOtaClass::Transitioning
               : OutboundSessionOtaClass::Ignore;
  }
  if (state.files_only) {
    return OutboundSessionOtaClass::TransferOrFile;
  }
  if (state.was_connected && state.connected && !state.polling_join) {
    return OutboundSessionOtaClass::SteadyOutbound;
  }
  return OutboundSessionOtaClass::Transitioning;
}

struct SessionSideSnapshot {
  std::vector<std::string> inbound_keys;
  std::vector<std::string> outbound_keys;
  bool transfer_or_file = false;
  bool transitioning = false;
  bool desktop_locked = false;
  bool privacy_recovery = false;
  bool will_lock_on_disconnect = false;
  bool host_or_install_unavailable = false;
};

struct PreflightDecision {
  PreflightAction action = PreflightAction::Blocked;
  PreflightBlockReason block_reason = PreflightBlockReason::None;
  SessionDirection direction = SessionDirection::None;
  size_t inbound_count = 0;
  size_t outbound_count = 0;
  size_t total_count = 0;
  std::string session_token;
};

struct ConfirmationBinding {
  std::string artifact_sha256;
  std::string session_token;
  uint64_t pipe_generation = 0;
  SessionDirection direction = SessionDirection::None;
  size_t total_count = 0;
};

enum class ConfirmReverifyOutcome {
  Rejected,
  InstallIdle,
  InstallAfterDisconnect,
};

inline PreflightDecision EvaluatePreflight(
    Channel channel,
    bool has_verified_download,
    const SessionSideSnapshot& frontend,
    const std::optional<SessionSideSnapshot>& host = std::nullopt) {
  PreflightDecision decision;
  if (channel == Channel::Portable) {
    decision.block_reason = PreflightBlockReason::PortableChannel;
    return decision;
  }
  if (!has_verified_download) {
    decision.block_reason = PreflightBlockReason::NoVerifiedDownload;
    return decision;
  }
  if (frontend.host_or_install_unavailable ||
      (host && host->host_or_install_unavailable)) {
    decision.block_reason = PreflightBlockReason::HostOrInstallUnavailable;
    return decision;
  }
  if (frontend.desktop_locked || (host && host->desktop_locked)) {
    decision.block_reason = PreflightBlockReason::DesktopLockedOrUnavailable;
    return decision;
  }
  if (frontend.transfer_or_file || (host && host->transfer_or_file)) {
    decision.block_reason = PreflightBlockReason::TransferOrFileSession;
    return decision;
  }
  if (frontend.transitioning || (host && host->transitioning) ||
      frontend.privacy_recovery || (host && host->privacy_recovery)) {
    decision.block_reason = PreflightBlockReason::ConnectionTransitioning;
    return decision;
  }

  std::set<std::string> inbound(frontend.inbound_keys.begin(),
                                frontend.inbound_keys.end());
  std::set<std::string> outbound(frontend.outbound_keys.begin(),
                                 frontend.outbound_keys.end());
  if (host) {
    inbound.insert(host->inbound_keys.begin(), host->inbound_keys.end());
    outbound.insert(host->outbound_keys.begin(), host->outbound_keys.end());
  }

  decision.inbound_count = inbound.size();
  decision.outbound_count = outbound.size();
  decision.total_count = decision.inbound_count + decision.outbound_count;

  for (const auto& key : inbound) {
    if (!decision.session_token.empty()) decision.session_token.push_back('\n');
    decision.session_token.append(key);
  }
  for (const auto& key : outbound) {
    if (!decision.session_token.empty()) decision.session_token.push_back('\n');
    decision.session_token.append(key);
  }

  if (decision.total_count == 0) {
    decision.action = PreflightAction::InstallIdle;
    decision.block_reason = PreflightBlockReason::None;
    return decision;
  }

  // Only inbound sessions on this machine can trigger local disconnect-lock.
  if (decision.inbound_count > 0 &&
      (frontend.will_lock_on_disconnect ||
       (host && host->will_lock_on_disconnect))) {
    decision.block_reason = PreflightBlockReason::DisconnectLockRequired;
    return decision;
  }

  decision.action = PreflightAction::NeedConfirm;
  decision.block_reason = PreflightBlockReason::None;
  if (decision.inbound_count > 0 && decision.outbound_count > 0) {
    decision.direction = SessionDirection::Both;
  } else if (decision.inbound_count > 0) {
    decision.direction = SessionDirection::Inbound;
  } else {
    decision.direction = SessionDirection::Outbound;
  }
  return decision;
}

inline ConfirmReverifyOutcome EvaluateConfirmReverify(
    const ConfirmationBinding& binding,
    const std::string& current_artifact_sha256,
    uint64_t current_pipe_generation,
    const PreflightDecision& current) {
  if (binding.artifact_sha256.empty() ||
      binding.artifact_sha256 != current_artifact_sha256 ||
      binding.pipe_generation != current_pipe_generation) {
    return ConfirmReverifyOutcome::Rejected;
  }
  if (current.action == PreflightAction::Blocked) {
    return ConfirmReverifyOutcome::Rejected;
  }
  if (current.action == PreflightAction::InstallIdle) {
    return ConfirmReverifyOutcome::InstallIdle;
  }
  if (current.action == PreflightAction::NeedConfirm &&
      current.session_token == binding.session_token) {
    return ConfirmReverifyOutcome::InstallAfterDisconnect;
  }
  return ConfirmReverifyOutcome::Rejected;
}

struct PostReadyDecision {
  ConfirmReverifyOutcome outcome = ConfirmReverifyOutcome::Rejected;
  PreflightBlockReason block_reason = PreflightBlockReason::None;
};

inline PostReadyDecision EvaluatePostReadyHandoff(
    bool pipe_detached_during_launch,
    const std::optional<ConfirmationBinding>& binding,
    const std::string& current_artifact_sha256,
    uint64_t current_pipe_generation,
    Channel channel,
    bool has_verified_download,
    const SessionSideSnapshot& frontend,
    const std::optional<SessionSideSnapshot>& host = std::nullopt) {
  if (pipe_detached_during_launch || !binding) {
    return {ConfirmReverifyOutcome::Rejected,
            PreflightBlockReason::HostOrInstallUnavailable};
  }
  const auto decision =
      EvaluatePreflight(channel, has_verified_download, frontend, host);
  if (decision.action == PreflightAction::Blocked) {
    return {ConfirmReverifyOutcome::Rejected, decision.block_reason};
  }
  if (binding->artifact_sha256.empty() ||
      binding->artifact_sha256 != current_artifact_sha256 ||
      binding->pipe_generation != current_pipe_generation) {
    return {ConfirmReverifyOutcome::Rejected,
            PreflightBlockReason::HostOrInstallUnavailable};
  }
  if (decision.action == PreflightAction::InstallIdle) {
    return {ConfirmReverifyOutcome::InstallIdle, PreflightBlockReason::None};
  }
  if (decision.action == PreflightAction::NeedConfirm &&
      decision.session_token == binding->session_token) {
    return {ConfirmReverifyOutcome::InstallAfterDisconnect,
            PreflightBlockReason::None};
  }
  return {ConfirmReverifyOutcome::Rejected,
          PreflightBlockReason::ConnectionTransitioning};
}

inline bool IsServiceRegistrationAllowedForOta(
    bool managed,
    bool service_not_installed,
    bool service_stopped,
    bool service_running,
    bool reg_current,
    bool reg_repair_required,
    bool matches_binary,
    bool start_type_disabled) {
  if (managed) {
    return service_running && reg_current;
  }
  if (service_not_installed) {
    return true;
  }
  if (service_stopped) {
    return reg_current ||
           (reg_repair_required && matches_binary && start_type_disabled);
  }
  if (service_running) {
    return reg_current;
  }
  return false;
}

}  // namespace crossdesk::personal_update
