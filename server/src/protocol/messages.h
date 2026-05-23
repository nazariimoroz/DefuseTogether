// Defuse Together — WebSocket message types (v1).
// Single source of truth on the C++ side. Mirrors docs/protocol.md.
//
// Conventions:
//   - All payload structs use snake_case fields matching the JSON wire format.
//   - Each struct defines NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE so it round-trips
//     to/from nlohmann::json without an external mapping table.
//   - Optional fields use std::optional<T>; absent → not emitted.
//   - Discriminator is the outer Envelope::type string; parsers switch on it.
//
// The Envelope is intentionally non-templated: the server reads `type` first,
// then deserializes payload into the matching struct. Keeps the parser simple
// and avoids dragging variants into header-only includes.

#pragma once

#include <nlohmann/json.hpp>

#include <cstdint>
#include <optional>
#include <string>
#include <vector>

namespace defuse::protocol {

inline constexpr int kProtocolVersion = 1;

// ---------------------------------------------------------------------------
// Envelope
// ---------------------------------------------------------------------------

struct Envelope {
    int v = kProtocolVersion;
    std::string type;
    nlohmann::json payload = nlohmann::json::object();
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(Envelope, v, type, payload)

// ---------------------------------------------------------------------------
// Message-type string constants
// ---------------------------------------------------------------------------

namespace msg {

// Client -> Server
inline constexpr const char* kJoinSession = "join_session";
inline constexpr const char* kWireCut     = "wire_cut";
inline constexpr const char* kSimonPress  = "simon_press";
inline constexpr const char* kMazeMove    = "maze_move";
inline constexpr const char* kWallToggle  = "wall_toggle";
inline constexpr const char* kClueInspect = "clue_inspect";
inline constexpr const char* kDateSubmit  = "date_submit";
inline constexpr const char* kSideSelect  = "side_select";

// Server -> Client
inline constexpr const char* kSessionStarted = "session_started";
inline constexpr const char* kStateUpdate    = "state_update";
inline constexpr const char* kPartnerView    = "partner_view";
inline constexpr const char* kTimerTick      = "timer_tick";
inline constexpr const char* kSideComplete   = "side_complete";
inline constexpr const char* kGameWon        = "game_won";
inline constexpr const char* kGameLost       = "game_lost";
inline constexpr const char* kPartnerStatus  = "partner_status";
inline constexpr const char* kError          = "error";

}  // namespace msg

// ---------------------------------------------------------------------------
// Client -> Server payloads
// ---------------------------------------------------------------------------

struct JoinSession {
    std::string session_id;
    std::string player_token;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(JoinSession, session_id, player_token)

struct WireCut {
    int wire_index;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(WireCut, wire_index)

struct SimonPress {
    int button_index;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SimonPress, button_index)

struct MazeMove {
    std::string direction;  // "up" | "down" | "left" | "right"
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(MazeMove, direction)

struct WallToggle {
    // intentionally empty
};
inline void to_json(nlohmann::json& j, const WallToggle&)   { j = nlohmann::json::object(); }
inline void from_json(const nlohmann::json&, WallToggle&)   {}

struct ClueInspect {
    std::string clue_id;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(ClueInspect, clue_id)

struct DateSubmit {
    int day;
    int month;
    int year;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(DateSubmit, day, month, year)

struct SideSelect {
    int side_id;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SideSelect, side_id)

// ---------------------------------------------------------------------------
// Server -> Client payloads
// ---------------------------------------------------------------------------

struct SessionStarted {
    std::string role;  // "A" or "B"
    int active_side;
    int timer_seconds_left;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(SessionStarted, role, active_side, timer_seconds_left)

struct StateUpdate {
    int active_side;
    int timer_seconds_left;
    std::vector<int> sides_completed;
    nlohmann::json view;  // role/side-specific blob — shape is documented per side
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(StateUpdate, active_side, timer_seconds_left, sides_completed, view)

struct PartnerView {
    int active_side;
    nlohmann::json view;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PartnerView, active_side, view)

struct TimerTick {
    int seconds_left;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(TimerTick, seconds_left)

struct SideComplete {
    int completed_side;
    std::optional<int> next_side;  // absent on final side
};
inline void to_json(nlohmann::json& j, const SideComplete& m) {
    j = nlohmann::json{{"completed_side", m.completed_side}};
    if (m.next_side) j["next_side"] = *m.next_side;
}
inline void from_json(const nlohmann::json& j, SideComplete& m) {
    j.at("completed_side").get_to(m.completed_side);
    if (auto it = j.find("next_side"); it != j.end() && !it->is_null()) {
        m.next_side = it->get<int>();
    } else {
        m.next_side.reset();
    }
}

struct GameWon {
    int elapsed_seconds;
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GameWon, elapsed_seconds)

struct GameLost {
    std::string reason;  // "timer_expired" | "partner_disconnected" | "fatal_mistake"
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(GameLost, reason)

struct PartnerStatus {
    std::string role;          // role that disconnected / reconnected ("A" or "B")
    bool connected;
    int grace_seconds_left;    // 0 when connected; remaining grace window otherwise
};
NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE(PartnerStatus, role, connected, grace_seconds_left)

struct Error {
    std::string code;
    std::string message;
    nlohmann::json context = nlohmann::json::object();
};
inline void to_json(nlohmann::json& j, const Error& m) {
    j = nlohmann::json{{"code", m.code}, {"message", m.message}};
    if (!m.context.is_null() && !(m.context.is_object() && m.context.empty())) {
        j["context"] = m.context;
    }
}
inline void from_json(const nlohmann::json& j, Error& m) {
    j.at("code").get_to(m.code);
    j.at("message").get_to(m.message);
    if (auto it = j.find("context"); it != j.end()) {
        m.context = *it;
    } else {
        m.context = nlohmann::json::object();
    }
}

// ---------------------------------------------------------------------------
// Helpers
// ---------------------------------------------------------------------------

// Wrap any payload struct into an Envelope JSON ready to send.
template <typename Payload>
inline nlohmann::json makeEnvelope(const char* type, const Payload& payload) {
    return nlohmann::json{
        {"v", kProtocolVersion},
        {"type", type},
        {"payload", nlohmann::json(payload)},
    };
}

inline nlohmann::json makeEnvelope(const char* type, nlohmann::json payload) {
    return nlohmann::json{
        {"v", kProtocolVersion},
        {"type", type},
        {"payload", std::move(payload)},
    };
}

}  // namespace defuse::protocol
