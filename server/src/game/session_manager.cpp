#include "session_manager.h"

#include "../db/database.h"
#include "../protocol/messages.h"

#include <drogon/drogon.h>

#include <array>
#include <random>
#include <sstream>
#include <stdexcept>
#include <variant>
#include <vector>

namespace defuse::game {

namespace {

inline constexpr int kDefaultTimerSeconds = 600;

}  // namespace

SessionManager& SessionManager::instance() {
    static SessionManager m;
    return m;
}

std::string SessionManager::generateCode() {
    // 4-char code from an unambiguous alphabet (no 0/O, 1/I).
    static thread_local std::random_device rd;
    static thread_local std::mt19937 gen(rd());
    static constexpr char kAlphabet[] = "23456789ABCDEFGHJKLMNPQRSTUVWXYZ";
    std::uniform_int_distribution<int> dist(0, sizeof(kAlphabet) - 2);
    std::string out;
    out.reserve(4);
    for (int i = 0; i < 4; ++i) out += kAlphabet[dist(gen)];
    return out;
}

std::string SessionManager::generateId() {
    // 16-byte random rendered as hex; not a real UUID but unique enough.
    static thread_local std::random_device rd;
    static thread_local std::mt19937_64 gen(rd());
    std::uniform_int_distribution<std::uint64_t> dist;
    const std::uint64_t hi = dist(gen);
    const std::uint64_t lo = dist(gen);
    std::ostringstream os;
    os << std::hex << std::nouppercase;
    os.width(16); os.fill('0'); os << hi;
    os.width(16); os.fill('0'); os << lo;
    return os.str();
}

void SessionManager::persistNewSession(const Session& s) {
    // Allow unit tests / early bootstrap to run without a Database.
    if (!db::Database::isInitialized()) return;
    try {
        auto& db = db::Database::instance();
        const std::string created = std::to_string(db.now());
        db.execute(
            "INSERT INTO sessions(id, code, state, timer_seconds, created_at) "
            "VALUES (?, ?, ?, ?, ?)",
            {s.id(), s.code(), toString(SessionState::WaitingForPlayers),
             std::to_string(s.timerSecondsLeft()), created});
    } catch (const std::exception& e) {
        LOG_ERROR << "persistNewSession failed: " << e.what();
    }
}

SessionManager::Created SessionManager::create(int timer_seconds) {
    if (timer_seconds <= 0) timer_seconds = kDefaultTimerSeconds;

    // Allocate a unique code under the lock.
    std::string code;
    std::shared_ptr<Session> session;
    {
        std::lock_guard lock(mu_);
        for (int attempt = 0; attempt < 100; ++attempt) {
            auto candidate = generateCode();
            if (!by_code_.contains(candidate)) {
                code = std::move(candidate);
                break;
            }
        }
        if (code.empty()) throw std::runtime_error("could not allocate session code");

        const auto id = generateId();
        session = std::make_shared<Session>(id, code, timer_seconds);
        by_code_.emplace(code, session);
    }

    // First player slot.
    auto first = session->addPlayer();
    {
        std::lock_guard lock(mu_);
        by_token_[first.token] = session;
        token_role_[first.token] = first.role;
    }

    persistNewSession(*session);
    LOG_INFO << "session created code=" << session->code() << " id=" << session->id();
    return {session, first.role, first.token};
}

std::variant<SessionManager::Joined, SessionManager::JoinError>
SessionManager::joinByCode(const std::string& code) {
    std::shared_ptr<Session> session;
    {
        std::lock_guard lock(mu_);
        auto it = by_code_.find(code);
        if (it == by_code_.end()) return JoinError::NotFound;
        session = it->second;
    }

    if (session->state() != SessionState::WaitingForPlayers) {
        return JoinError::AlreadyStarted;
    }

    Session::JoinResult res;
    try {
        res = session->addPlayer();
    } catch (...) {
        return JoinError::Full;
    }
    {
        std::lock_guard lock(mu_);
        by_token_[res.token] = session;
        token_role_[res.token] = res.role;
    }
    LOG_INFO << "session joined code=" << session->code() << " role=" << toString(res.role);
    return Joined{session, res.role, res.token};
}

std::shared_ptr<Session> SessionManager::findByCode(const std::string& code) const {
    std::lock_guard lock(mu_);
    auto it = by_code_.find(code);
    return it == by_code_.end() ? nullptr : it->second;
}

std::optional<SessionManager::ByTokenResult>
SessionManager::findByToken(const std::string& token) const {
    std::lock_guard lock(mu_);
    auto it = by_token_.find(token);
    if (it == by_token_.end()) return std::nullopt;
    auto session = it->second.lock();
    if (!session) return std::nullopt;
    auto role_it = token_role_.find(token);
    if (role_it == token_role_.end()) return std::nullopt;
    return ByTokenResult{session, role_it->second};
}

void SessionManager::tickAll() {
    // Snapshot to avoid holding the manager lock while broadcasting.
    std::vector<std::shared_ptr<Session>> snap;
    {
        std::lock_guard lock(mu_);
        snap.reserve(by_code_.size());
        for (auto& [code, s] : by_code_) snap.push_back(s);
    }

    namespace proto = defuse::protocol;
    for (auto& s : snap) {
        if (s->state() != SessionState::InProgress) continue;

        // If a player is mid-disconnect, freeze the timer and watch the
        // grace window instead of decrementing.
        const int grace = s->graceSecondsLeft();
        if (grace > 0) {
            continue;  // still within grace; clients run their own countdown
        }
        if (grace == 0) {
            s->endLost("partner_disconnected");
            s->broadcast(proto::makeEnvelope(proto::msg::kGameLost,
                proto::GameLost{ .reason = "partner_disconnected" }));
            LOG_INFO << "session lost (partner_disconnected) code=" << s->code();
            continue;
        }

        const int prev = s->timerSecondsLeft();
        const int now  = s->tickTimer();
        if (now == prev) continue;  // already at 0

        const proto::TimerTick tick{ .seconds_left = now };
        s->broadcast(proto::makeEnvelope(proto::msg::kTimerTick, tick));

        if (s->state() == SessionState::Lost) {
            const proto::GameLost lost{ .reason = "timer_expired" };
            s->broadcast(proto::makeEnvelope(proto::msg::kGameLost, lost));
            LOG_INFO << "session lost (timer_expired) code=" << s->code();
        }
    }
}

}  // namespace defuse::game
