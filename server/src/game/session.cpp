#include "session.h"

#include "side_factory.h"
#include "../protocol/messages.h"

#include <drogon/drogon.h>

#include <algorithm>
#include <random>
#include <stdexcept>
#include <utility>

namespace defuse::game {

namespace {

// 32-char URL-safe token from random_device + mt19937.
std::string randomToken() {
    static thread_local std::random_device rd;
    static thread_local std::mt19937_64 gen(rd());
    static constexpr char kAlphabet[] =
        "abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789";
    std::uniform_int_distribution<int> dist(0, sizeof(kAlphabet) - 2);
    std::string out;
    out.reserve(32);
    for (int i = 0; i < 32; ++i) out += kAlphabet[dist(gen)];
    return out;
}

}  // namespace

Session::Session(std::string id, std::string code, int timer_seconds)
    : id_(std::move(id)),
      code_(std::move(code)),
      initial_timer_seconds_(timer_seconds),
      timer_seconds_left_(timer_seconds) {}

Session::JoinResult Session::addPlayer() {
    std::lock_guard lock(mu_);
    for (std::size_t i = 0; i < players_.size(); ++i) {
        auto& slot = players_[i];
        if (slot.token.empty()) {
            slot.token = randomToken();
            return {static_cast<Role>(i), slot.token};
        }
    }
    throw std::runtime_error("session full");
}

std::optional<Role> Session::roleForToken(const std::string& token) const {
    std::lock_guard lock(mu_);
    for (std::size_t i = 0; i < players_.size(); ++i) {
        if (players_[i].token == token) return static_cast<Role>(i);
    }
    return std::nullopt;
}

bool Session::bindWebSocket(const std::string& token,
                            const std::shared_ptr<drogon::WebSocketConnection>& conn) {
    std::lock_guard lock(mu_);
    for (auto& slot : players_) {
        if (slot.token == token) {
            slot.conn = conn;
            slot.connected = true;
            slot.ever_connected = true;
            slot.disconnected_at = {};
            return true;
        }
    }
    return false;
}

void Session::onWebSocketClosed(Role role) {
    std::lock_guard lock(mu_);
    auto& slot = players_[static_cast<std::size_t>(role)];
    slot.conn.reset();
    slot.connected = false;
    // Only record a disconnect timestamp if the player had been part of
    // the session previously — fresh slots that never connected don't
    // count as a "mid-game disconnect".
    if (slot.ever_connected && state_ == SessionState::InProgress) {
        slot.disconnected_at = std::chrono::steady_clock::now();
    }
}

bool Session::isPaused() const {
    std::lock_guard lock(mu_);
    if (state_ != SessionState::InProgress) return false;
    for (const auto& slot : players_) {
        if (slot.ever_connected && !slot.connected) return true;
    }
    return false;
}

int Session::graceSecondsLeft() const {
    std::lock_guard lock(mu_);
    if (state_ != SessionState::InProgress) return -1;
    auto oldest = std::chrono::steady_clock::time_point{};
    bool any = false;
    for (const auto& slot : players_) {
        if (slot.ever_connected && !slot.connected) {
            if (!any || slot.disconnected_at < oldest) {
                oldest = slot.disconnected_at;
                any = true;
            }
        }
    }
    if (!any) return -1;
    const auto elapsed = std::chrono::duration_cast<std::chrono::seconds>(
        std::chrono::steady_clock::now() - oldest).count();
    const int remaining = kDisconnectGraceSeconds - static_cast<int>(elapsed);
    return std::max(0, remaining);
}

SessionState Session::state() const {
    std::lock_guard lock(mu_);
    return state_;
}

int Session::timerSecondsLeft() const {
    std::lock_guard lock(mu_);
    return timer_seconds_left_;
}

int Session::activeSide() const {
    std::lock_guard lock(mu_);
    return active_side_;
}

bool Session::bothPlayersConnected() const {
    std::lock_guard lock(mu_);
    return players_[0].connected && players_[1].connected;
}

bool Session::tryStart() {
    std::shared_ptr<ActiveSide> first;
    int first_id = 0;
    {
        std::lock_guard lock(mu_);
        if (state_ != SessionState::WaitingForPlayers) return false;
        if (!(players_[0].connected && players_[1].connected)) return false;
        state_ = SessionState::InProgress;
        progression_index_ = 0;
        first_id = sideProgression().front();
        active_side_ = first_id;
    }
    // Build the first side outside the lock — factory may take time.
    first = createSide(first_id);
    {
        std::lock_guard lock(mu_);
        active_side_obj_ = std::move(first);
    }
    return true;
}

int Session::tickTimer() {
    std::lock_guard lock(mu_);
    if (state_ != SessionState::InProgress) return timer_seconds_left_;
    // Pause the clock while either player is in the disconnect grace
    // window; the manager broadcasts game_lost(partner_disconnected) if
    // the grace expires before they come back.
    for (const auto& slot : players_) {
        if (slot.ever_connected && !slot.connected) return timer_seconds_left_;
    }
    if (timer_seconds_left_ > 0) --timer_seconds_left_;
    if (timer_seconds_left_ == 0) {
        state_ = SessionState::Lost;
        active_side_obj_.reset();
    }
    return timer_seconds_left_;
}

void Session::endLost(const std::string& /*reason*/) {
    std::lock_guard lock(mu_);
    if (state_ != SessionState::InProgress) return;
    state_ = SessionState::Lost;
    active_side_obj_.reset();
}

int Session::applyTimerPenalty(int seconds) {
    if (seconds <= 0) return timerSecondsLeft();
    std::lock_guard lock(mu_);
    if (state_ != SessionState::InProgress) return timer_seconds_left_;
    timer_seconds_left_ = std::max(0, timer_seconds_left_ - seconds);
    if (timer_seconds_left_ == 0) {
        state_ = SessionState::Lost;
        active_side_obj_.reset();
    }
    return timer_seconds_left_;
}

void Session::setActiveSide(std::shared_ptr<ActiveSide> side) {
    std::lock_guard lock(mu_);
    active_side_obj_ = std::move(side);
    if (active_side_obj_) active_side_ = active_side_obj_->sideId();
}

std::shared_ptr<ActiveSide> Session::activeSidePtr() const {
    std::lock_guard lock(mu_);
    return active_side_obj_;
}

const std::vector<int>& Session::sidesCompleted() const {
    std::lock_guard lock(mu_);
    return sides_completed_;
}

nlohmann::json Session::buildStateUpdate(Role role) const {
    namespace proto = defuse::protocol;
    nlohmann::json view = nlohmann::json::object();
    std::shared_ptr<ActiveSide> side;
    int active_side, timer;
    std::vector<int> completed_snap;
    {
        std::lock_guard lock(mu_);
        side = active_side_obj_;
        active_side = active_side_;
        timer = timer_seconds_left_;
        completed_snap = sides_completed_;
    }
    if (side) view = side->viewFor(role);
    return proto::makeEnvelope(proto::msg::kStateUpdate, nlohmann::json{
        {"active_side",        active_side},
        {"timer_seconds_left", timer},
        {"sides_completed",    completed_snap},
        {"view",               view},
    });
}

void Session::broadcastPerRoleState() const {
    sendTo(Role::A, buildStateUpdate(Role::A));
    sendTo(Role::B, buildStateUpdate(Role::B));
}

bool Session::dispatchClientMessage(Role role,
                                    const std::string& type,
                                    const nlohmann::json& payload) {
    namespace proto = defuse::protocol;
    std::shared_ptr<ActiveSide> side;
    {
        std::lock_guard lock(mu_);
        if (state_ != SessionState::InProgress) return false;
        side = active_side_obj_;
    }
    if (!side) return false;

    auto outcome = side->handleMessage(role, type, payload);
    if (!outcome) return false;

    if (outcome->extra_broadcast) {
        // Some side errors target only the originating player; the side
        // builds a full envelope. Send it to the role that triggered the
        // message — both for errors and any future per-role feedback.
        sendTo(role, *outcome->extra_broadcast);
    }

    if (outcome->timer_penalty_seconds > 0) {
        const int new_timer = applyTimerPenalty(outcome->timer_penalty_seconds);
        broadcast(proto::makeEnvelope(proto::msg::kTimerTick,
                                      proto::TimerTick{ .seconds_left = new_timer }));
        if (state() == SessionState::Lost) {
            broadcast(proto::makeEnvelope(proto::msg::kGameLost,
                                          proto::GameLost{ .reason = "timer_expired" }));
        }
    }

    if (outcome->changed) {
        broadcastPerRoleState();
    }

    if (outcome->completed) {
        int completed_id = 0;
        int next_id = 0;
        std::shared_ptr<ActiveSide> next_side;
        bool game_over = false;
        int elapsed = 0;
        {
            std::lock_guard lock(mu_);
            completed_id = active_side_;
            sides_completed_.push_back(active_side_);
            ++progression_index_;
            if (progression_index_ < sideProgression().size()) {
                next_id = sideProgression()[progression_index_];
                active_side_ = next_id;
            } else {
                state_ = SessionState::Won;
                game_over = true;
                elapsed = initial_timer_seconds_ - timer_seconds_left_;
            }
        }
        if (next_id != 0) {
            // Build the next side outside the lock and swap it in.
            next_side = createSide(next_id);
            {
                std::lock_guard lock(mu_);
                active_side_obj_ = std::move(next_side);
            }
        } else {
            std::lock_guard lock(mu_);
            active_side_obj_.reset();
        }

        nlohmann::json sc{{"completed_side", completed_id}};
        if (next_id != 0) sc["next_side"] = next_id;
        broadcast(proto::makeEnvelope(proto::msg::kSideComplete, sc));

        if (game_over) {
            broadcast(proto::makeEnvelope(proto::msg::kGameWon,
                                          proto::GameWon{ .elapsed_seconds = elapsed }));
            LOG_INFO << "session won code=" << code_
                     << " elapsed=" << elapsed << "s";
        } else {
            // Send the freshly-attached side's view to each player.
            broadcastPerRoleState();
            LOG_INFO << "session advance code=" << code_
                     << " " << completed_id << " -> " << next_id;
        }
    }
    return true;
}

void Session::sendTo(Role role, const nlohmann::json& envelope) const {
    std::shared_ptr<drogon::WebSocketConnection> conn;
    {
        std::lock_guard lock(mu_);
        conn = players_[static_cast<std::size_t>(role)].conn.lock();
    }
    if (conn && conn->connected()) {
        conn->send(envelope.dump());
    }
}

void Session::broadcast(const nlohmann::json& envelope) const {
    std::array<std::shared_ptr<drogon::WebSocketConnection>, 2> snap;
    {
        std::lock_guard lock(mu_);
        snap[0] = players_[0].conn.lock();
        snap[1] = players_[1].conn.lock();
    }
    const auto frame = envelope.dump();
    for (auto& c : snap) {
        if (c && c->connected()) c->send(frame);
    }
}

}  // namespace defuse::game
