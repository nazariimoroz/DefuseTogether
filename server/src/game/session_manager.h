// Defuse Together — global session registry.
//
// Process-wide singleton mapping codes -> Session, plus a token index for
// fast lookup from a WebSocket join_session message. Sessions are owned
// here via shared_ptr; controllers retain weak_ptr only.

#pragma once

#include "session.h"

#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <unordered_map>
#include <variant>

namespace defuse::game {

class SessionManager {
public:
    static SessionManager& instance();

    struct Created {
        std::shared_ptr<Session> session;
        Role role;
        std::string token;
    };
    Created create(int timer_seconds);

    struct Joined {
        std::shared_ptr<Session> session;
        Role role;
        std::string token;
    };
    // Joins the session identified by `code` as the second player.
    // Returns nullopt if no such code, or "session_full" / "already_started".
    enum class JoinError {
        NotFound,
        Full,
        AlreadyStarted,
    };
    std::variant<Joined, JoinError> joinByCode(const std::string& code);

    // Lookup by code (HTTP layer) — does not modify.
    std::shared_ptr<Session> findByCode(const std::string& code) const;

    // Lookup by player token (WS layer).
    struct ByTokenResult {
        std::shared_ptr<Session> session;
        Role role;
    };
    std::optional<ByTokenResult> findByToken(const std::string& token) const;

    // Drive timers for every in-progress session: decrement by 1s, broadcast
    // timer_tick, and on expiry broadcast game_lost(reason="timer_expired").
    // Called from the Drogon event loop every second.
    void tickAll();

private:
    SessionManager() = default;

    // Persist a row to the audit DB. Best-effort; logs but does not throw
    // on DB errors so a transient DB issue cannot crash session creation.
    void persistNewSession(const Session& s);

    static std::string generateCode();
    static std::string generateId();  // UUID-ish

    mutable std::mutex mu_;
    std::unordered_map<std::string, std::shared_ptr<Session>> by_code_;
    std::unordered_map<std::string, std::weak_ptr<Session>> by_token_;
    std::unordered_map<std::string, Role> token_role_;
};

}  // namespace defuse::game
