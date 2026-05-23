// Defuse Together — WebSocket controller for the live game.
//
// Path: /ws/game. The first message a client sends MUST be `join_session`
// with a valid session_id + player_token. Until then the connection is in
// "pending" state and any other message is rejected with an `error` reply.
//
// We tag each connection with the bound Role + Session via setContext()
// so subsequent messages can route to the right session without another
// lookup.

#pragma once

#include <drogon/WebSocketController.h>

namespace defuse::controllers {

class GameWsController : public drogon::WebSocketController<GameWsController> {
public:
    WS_PATH_LIST_BEGIN
    WS_PATH_ADD("/ws/game", drogon::Get);
    WS_PATH_LIST_END

    void handleNewMessage(const drogon::WebSocketConnectionPtr& conn,
                          std::string&& message,
                          const drogon::WebSocketMessageType& type) override;

    void handleNewConnection(const drogon::HttpRequestPtr& req,
                             const drogon::WebSocketConnectionPtr& conn) override;

    void handleConnectionClosed(const drogon::WebSocketConnectionPtr& conn) override;
};

}  // namespace defuse::controllers
