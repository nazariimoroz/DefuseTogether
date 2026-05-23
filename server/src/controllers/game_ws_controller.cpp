#include "game_ws_controller.h"

#include "../game/session.h"
#include "../game/session_manager.h"
#include "../protocol/messages.h"

#include <drogon/drogon.h>
#include <nlohmann/json.hpp>

#include <array>
#include <exception>
#include <memory>
#include <string>

namespace defuse::controllers {

using nlohmann::json;
using drogon::WebSocketConnectionPtr;
using drogon::WebSocketMessageType;

namespace proto = defuse::protocol;

namespace {

// Per-connection state — attached via conn->setContext().
struct ConnContext {
    std::weak_ptr<game::Session> session;
    game::Role role{game::Role::A};
    bool joined = false;
};

void sendError(const WebSocketConnectionPtr& conn, std::string code, std::string message) {
    proto::Error err{std::move(code), std::move(message), {}};
    const auto env = proto::makeEnvelope(proto::msg::kError, err);
    conn->send(env.dump());
}

}  // namespace

void GameWsController::handleNewConnection(const drogon::HttpRequestPtr& /*req*/,
                                           const WebSocketConnectionPtr& conn) {
    conn->setContext(std::make_shared<ConnContext>());
    LOG_INFO << "ws: new connection from " << conn->peerAddr().toIpPort();
}

void GameWsController::handleConnectionClosed(const WebSocketConnectionPtr& conn) {
    auto ctx = conn->getContext<ConnContext>();
    if (!ctx) return;
    if (auto session = ctx->session.lock(); session && ctx->joined) {
        session->onWebSocketClosed(ctx->role);
        if (session->state() == game::SessionState::InProgress) {
            // Broadcast partner_status to the other player (this one is gone).
            proto::PartnerStatus status{
                .role = game::toString(ctx->role),
                .connected = false,
                .grace_seconds_left = game::Session::kDisconnectGraceSeconds,
            };
            session->broadcast(proto::makeEnvelope(proto::msg::kPartnerStatus, status));
        }
        LOG_INFO << "ws: connection closed for session=" << session->code()
                 << " role=" << game::toString(ctx->role);
    }
}

void GameWsController::handleNewMessage(const WebSocketConnectionPtr& conn,
                                        std::string&& message,
                                        const WebSocketMessageType& type) {
    if (type != WebSocketMessageType::Text) {
        sendError(conn, "invalid_input", "only text frames accepted");
        return;
    }

    json env;
    try {
        env = json::parse(message);
    } catch (const std::exception& e) {
        sendError(conn, "invalid_input", std::string("bad json: ") + e.what());
        return;
    }

    if (!env.is_object() || !env.contains("type") || !env["type"].is_string()) {
        sendError(conn, "invalid_input", "envelope missing 'type'");
        return;
    }
    if (auto it = env.find("v"); it != env.end() && it->is_number_integer()) {
        if (it->get<int>() != proto::kProtocolVersion) {
            sendError(conn, "unsupported_version", "expected v=1");
            return;
        }
    }

    const auto msg_type = env["type"].get<std::string>();
    const json payload = env.value("payload", json::object());

    auto ctx = conn->getContext<ConnContext>();
    if (!ctx) {
        sendError(conn, "internal_error", "no connection context");
        return;
    }

    // --- join_session ---------------------------------------------------
    if (msg_type == proto::msg::kJoinSession) {
        std::string session_id, token;
        try {
            session_id = payload.at("session_id").get<std::string>();
            token      = payload.at("player_token").get<std::string>();
        } catch (const std::exception&) {
            sendError(conn, "invalid_input", "join_session payload missing fields");
            return;
        }

        auto found = game::SessionManager::instance().findByToken(token);
        if (!found || found->session->id() != session_id) {
            sendError(conn, "unauthorized", "unknown token or session_id mismatch");
            return;
        }
        if (!found->session->bindWebSocket(token, conn)) {
            sendError(conn, "unauthorized", "could not bind token");
            return;
        }
        const bool was_in_progress =
            (found->session->state() == game::SessionState::InProgress);
        ctx->session = found->session;
        ctx->role    = found->role;
        ctx->joined  = true;

        // If this is a reconnect into an already-running session, notify
        // the partner and resync the rejoiner with the current state.
        if (was_in_progress) {
            proto::PartnerStatus status{
                .role = game::toString(ctx->role),
                .connected = true,
                .grace_seconds_left = 0,
            };
            found->session->broadcast(
                proto::makeEnvelope(proto::msg::kPartnerStatus, status));
            conn->send(found->session->buildStateUpdate(ctx->role).dump());
            LOG_INFO << "ws: reconnect code=" << found->session->code()
                     << " role=" << game::toString(ctx->role);
            return;
        }

        // If both players are now connected, start the session.
        // tryStart() attaches the first side internally via the factory.
        if (found->session->tryStart()) {
            proto::SessionStarted started_for_a{
                .role               = game::toString(game::Role::A),
                .active_side        = found->session->activeSide(),
                .timer_seconds_left = found->session->timerSecondsLeft(),
            };
            proto::SessionStarted started_for_b = started_for_a;
            started_for_b.role = game::toString(game::Role::B);
            found->session->sendTo(game::Role::A,
                proto::makeEnvelope(proto::msg::kSessionStarted, started_for_a));
            found->session->sendTo(game::Role::B,
                proto::makeEnvelope(proto::msg::kSessionStarted, started_for_b));

            // Initial per-role state_update so each client has its side view.
            found->session->broadcastPerRoleState();
            LOG_INFO << "ws: session_started code=" << found->session->code();
        } else {
            // First player to arrive: acknowledge the join so the UI can
            // show the waiting screen with the right role + timer.
            proto::SessionStarted started{
                .role               = game::toString(ctx->role),
                .active_side        = found->session->activeSide(),
                .timer_seconds_left = found->session->timerSecondsLeft(),
            };
            const auto envelope = proto::makeEnvelope(proto::msg::kSessionStarted, started);
            conn->send(envelope.dump());
        }
        return;
    }

    // --- everything else requires an established session ---------------
    if (!ctx->joined) {
        sendError(conn, "unauthorized", "send join_session first");
        return;
    }
    auto session = ctx->session.lock();
    if (!session) {
        sendError(conn, "session_not_found", "session expired");
        return;
    }

    static const std::array kKnown = {
        proto::msg::kWireCut,    proto::msg::kSimonPress,
        proto::msg::kMazeMove,   proto::msg::kWallToggle,
        proto::msg::kClueInspect, proto::msg::kDateSubmit,
        proto::msg::kSideSelect,
    };
    bool known = false;
    for (const auto* k : kKnown) {
        if (msg_type == k) { known = true; break; }
    }
    if (!known) {
        sendError(conn, "invalid_input", "unknown message type: " + msg_type);
        return;
    }

    // side_select is informational under the fixed-progression model
    // (the server, not the client, decides which side is active).
    // clue_inspect / date_submit target the detective side, which was
    // dropped from this build. Treat all three as silent no-ops so we
    // don't surface a "wrong_side" error for messages that simply have
    // no handler.
    if (msg_type == proto::msg::kSideSelect
        || msg_type == proto::msg::kClueInspect
        || msg_type == proto::msg::kDateSubmit) {
        return;
    }

    const bool handled = session->dispatchClientMessage(ctx->role, msg_type, payload);
    if (!handled) {
        sendError(conn, "wrong_side", "message not applicable to the current side");
    }
}

}  // namespace defuse::controllers
