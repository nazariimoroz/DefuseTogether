#include "session.h"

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
    std::lock_guard lock(mu_);
    if (state_ != SessionState::WaitingForPlayers) return false;
    if (!(players_[0].connected && players_[1].connected)) return false;
    state_ = SessionState::InProgress;
    return true;
}

int Session::tickTimer() {
    std::lock_guard lock(mu_);
    if (state_ != SessionState::InProgress) return timer_seconds_left_;
    if (timer_seconds_left_ > 0) --timer_seconds_left_;
    if (timer_seconds_left_ == 0) state_ = SessionState::Lost;
    return timer_seconds_left_;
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
