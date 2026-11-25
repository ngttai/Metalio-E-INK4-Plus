#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

#include "reader/download_gate.h"

namespace workbuddy {

/** @brief A single displayable message returned by the raw API. */
struct LocalMessage {
    std::string id; // Real upstream message ID, not used as a pagination cursor
    bool mine = false; // user is me, assistant is the assistant
    std::string text; // All text elements merged, keeping body line breaks
};

/** @brief Wait for the network in background slices; ends on page leave or standby, respecting the user's Wi-Fi switch */
bool EnsureNetworkReady(DownloadGate& gate);

/** @brief Result of one Java voice or text conversation round; the error message can be shown directly on the page. */
struct TurnResult {
    bool ok = false;
    bool authorization_required = false;
    bool permission_required = false;
    int error_code = 0;
    std::string transcript;
    std::string reply;
    std::string error;
    std::string execution_mode;
    std::string message_id;
    std::string status;
    std::vector<LocalMessage> messages; // Individual messages from manual sync, ordered oldest to newest
};

/** @brief Device authorization status returned by Java; the credential is used only in HTTP request headers and local NVS. */
struct AuthorizationStatus {
    bool ok = false;
    bool authorized = false;
    std::string status;
    std::string error;
};

/** @brief PC assistant status actually verified by Tencent; offline, insufficient permission and invalid token are not interchangeable. */
struct LocalAssistantStatus {
    bool ok = false;
    bool online = false;
    int code = 0;
    std::string error;
};

/**
 * @brief Query the PC assistant in the background with the saved device credential; saved authorization does not mean the PC is connected.
 * @param gate Cancellable request gate owned by the page.
 * @return Online status reported by Tencent or an explicit error; read-only, sends no PC commands.
 */
LocalAssistantStatus GetLocalStatus(DownloadGate& gate);

/** @brief Scan session; the QR code encodes only verification_url; device_token must never be shown or logged. */
struct AuthorizationSession {
    bool ok = false;
    bool account_switch_allowed = false;
    std::string session_id;
    std::string device_token;
    std::string verification_url;
    int expires_in = 600;
    int poll_interval = 3;
    std::string error;
};

/**
 * @brief Check with the locally saved device credential whether the current device has completed user authorization.
 * @param gate Cancellable network gate owned by the page.
 * @return Authorization status or user-readable error; call from a worker task.
 */
AuthorizationStatus GetAuthorization(DownloadGate& gate);

/**
 * @brief Read an unfinished scan session so authorization can continue to be awaited after re-entering the app or power loss.
 * @return ok is true only if the session ID, device credential and scan URL all exist.
 */
AuthorizationSession LoadPendingSession();

/**
 * @brief Create a scan session with Java; on explicit rebind, prove device authorization with the current credential, and save the pending credential first.
 * @param gate Cancellable network gate owned by the page.
 * @param switch_account Whether this scan may change the bound account; by default only normal re-authorization.
 * @return Displayable scan URL; returns an error if local save fails, preventing credential loss after authorization.
 */
AuthorizationSession CreateAuthorizationSession(DownloadGate& gate, bool switch_account = false);

/**
 * @brief Poll the scan session with the device-specific token; clear the local pending marker after authorization succeeds.
 * @param session Scan session created by the current device.
 * @param gate Cancellable network gate owned by the page.
 * @return pending, authorizing, authorized, expired or failed status.
 */
AuthorizationStatus PollAuthorizationSession(const AuthorizationSession& session, DownloadGate& gate);

/**
 * @brief Send text directly to Java using local device authorization, skipping recording and speech recognition.
 * @param text UTF-8 question, at most 2000 bytes after trimming; empty content or embedded null characters are not allowed.
 * @param gate Cancellation gate owned by the page; leaving the page aborts the request, no automatic retry.
 * @return Original question, answer or user-readable error; must be called from a network worker task.
 */
TurnResult PostText(const std::string& text, DownloadGate& gate);

/**
 * @brief Read raw messages of the default history page, keeping roles and real message IDs; sends no commands.
 * @param gate Cancellable request gate; leaving the page aborts this query.
 * @return Individual user and assistant text messages; an empty list does not mean the PC task is done.
 */
TurnResult GetLocalMessages(DownloadGate& gate);

/**
 * @brief Read only new replies after this command; waiting means an empty reply, not a network fault or task failure.
 * @param message_id Message ID returned after this POST succeeded; must not be empty.
 * @param gate Page cancellation gate.
 * @param timeout_ms Per-request budget, limited to 1 to 35 seconds, covering Java's longest 30-second local request.
 * @return waiting or a new assistant message; sends no PC commands and does not fall back to history.
 */
TurnResult GetLocalReply(const std::string& message_id, DownloadGate& gate, int timeout_ms = 35000);

}  // namespace workbuddy
