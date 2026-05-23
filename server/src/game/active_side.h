// Defuse Together — polymorphic interface for a currently active bomb side.
//
// Session holds one ActiveSide at a time. WebSocket client messages are
// dispatched to it; the returned Outcome tells the Session what to broadcast
// and whether to advance progression.

#pragma once

#include <nlohmann/json.hpp>

#include <optional>
#include <string>

namespace defuse::game {

enum class Role;  // forward-declared from session.h

class ActiveSide {
public:
    virtual ~ActiveSide() = default;

    // The bomb side number this object implements (1-5).
    virtual int sideId() const = 0;

    // Side-specific view payload for partner_view / state_update.view.
    // Must be safe to call from any thread that holds no extra locks.
    virtual nlohmann::json viewFor(Role role) const = 0;

    struct Outcome {
        bool changed = false;             // resend state_update / partner_view
        bool completed = false;            // schedule side_complete
        int  timer_penalty_seconds = 0;    // subtract from session timer
        std::optional<nlohmann::json> extra_broadcast;  // optional envelope to broadcast in addition
    };

    // Handle a client message. Return nullopt if the message type is not
    // relevant to this side; the caller will reply with an error.
    virtual std::optional<Outcome> handleMessage(Role role,
                                                 const std::string& type,
                                                 const nlohmann::json& payload) = 0;
};

}  // namespace defuse::game
