// Defuse Together — game session.
//
// Owns the canonical game state for one room: two players, the active bomb
// side, the global timer. WebSocket connections are bound via shared_ptr;
// disconnects null the binding but keep the slot so a player can rejoin
// with the same token.
//
// Thread-safety: all mutating methods take the internal mutex. WebSocket
// callbacks (from Drogon event loop threads) call into Session directly.

#pragma once

#include "active_side.h"

#include <drogon/WebSocketConnection.h>
#include <nlohmann/json.hpp>

#include <array>
#include <chrono>
#include <cstdint>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

namespace defuse::game {

enum class SessionState {
    WaitingForPlayers,
    InProgress,
    Won,
    Lost,
};

enum class Role {
    A = 0,
    B = 1,
};

constexpr const char* toString(SessionState s) {
    switch (s) {
        case SessionState::WaitingForPlayers: return "waiting_for_players";
        case SessionState::InProgress:        return "in_progress";
        case SessionState::Won:               return "won";
        case SessionState::Lost:              return "lost";
    }
    return "unknown";
}

constexpr const char* toString(Role r) {
    return r == Role::A ? "A" : "B";
}

struct PlayerSlot {
    std::string token;          // empty if slot is free
    std::weak_ptr<drogon::WebSocketConnection> conn;
    bool connected = false;
    bool ever_connected = false;
    std::chrono::steady_clock::time_point disconnected_at{};
};

class Session {
public:
    Session(std::string id, std::string code, int timer_seconds);

    // --- identity -------------------------------------------------------
    const std::string& id() const { return id_; }
    const std::string& code() const { return code_; }

    // --- player management ----------------------------------------------
    // Adds the first available role. Returns role + token. Throws if full.
    struct JoinResult {
        Role role;
        std::string token;
    };
    JoinResult addPlayer();

    // Look up role by token; nullopt if unknown.
    std::optional<Role> roleForToken(const std::string& token) const;

    // Bind a WS connection to a known token. Returns false if token unknown.
    bool bindWebSocket(const std::string& token,
                       const std::shared_ptr<drogon::WebSocketConnection>& conn);

    // Mark the connection for `role` as closed. Records the disconnect
    // timestamp if both players had previously connected (i.e. mid-game).
    void onWebSocketClosed(Role role);

    // True if any slot that was previously connected is currently in a
    // grace-period waiting-for-reconnect state.
    bool isPaused() const;

    // Seconds remaining in the longest-outstanding grace window; -1 if
    // not paused. Once this hits 0 the session must transition to Lost.
    int graceSecondsLeft() const;

    static constexpr int kDisconnectGraceSeconds = 30;

    // --- state ----------------------------------------------------------
    SessionState state() const;
    int timerSecondsLeft() const;
    int activeSide() const;
    bool bothPlayersConnected() const;

    // Move to InProgress if both players are connected and we are still
    // waiting. Returns true if the transition happened.
    bool tryStart();

    // Decrement the timer by one second. Returns the new value. If it
    // reaches zero, state becomes Lost.
    int tickTimer();

    // Apply a one-shot timer penalty in seconds (e.g. wrong wire cut).
    // Returns the new timer value. If it reaches zero, state becomes Lost.
    int applyTimerPenalty(int seconds);

    // Force-end the session as Lost (e.g. grace window expired). Idempotent:
    // calling on an already-finished session is a no-op.
    void endLost(const std::string& /*reason*/);

    // --- active side ----------------------------------------------------
    void setActiveSide(std::shared_ptr<ActiveSide> side);
    std::shared_ptr<ActiveSide> activeSidePtr() const;
    const std::vector<int>& sidesCompleted() const;

    // Dispatch a client message to the active side and broadcast the
    // resulting state changes. Returns true if the message was handled
    // (false → unknown / out-of-band; caller should send an error).
    bool dispatchClientMessage(Role role,
                               const std::string& type,
                               const nlohmann::json& payload);

    // Build the per-role state_update envelope (active_side, timer, view).
    nlohmann::json buildStateUpdate(Role role) const;

    // --- messaging ------------------------------------------------------
    void sendTo(Role role, const nlohmann::json& envelope) const;
    void broadcast(const nlohmann::json& envelope) const;
    // Send the appropriate state_update to each player based on their role.
    void broadcastPerRoleState() const;

private:
    mutable std::mutex mu_;
    std::string id_;
    std::string code_;
    SessionState state_ = SessionState::WaitingForPlayers;
    int initial_timer_seconds_;
    int timer_seconds_left_;
    int active_side_ = 3;  // progression starts at side 3 per game design
    std::size_t progression_index_ = 0;
    std::array<PlayerSlot, 2> players_{};
    std::shared_ptr<ActiveSide> active_side_obj_;
    std::vector<int> sides_completed_;
    std::chrono::steady_clock::time_point created_at_ = std::chrono::steady_clock::now();
};

}  // namespace defuse::game
