// Defuse Together — HTTP controller for session lifecycle.
//
// Two endpoints:
//   POST /api/session       — create a new session, return code + token
//   POST /api/session/join  — second player joins by code
//
// On success the client uses the returned session_id + player_token to
// open a WebSocket at /ws/game and send `join_session`.

#pragma once

#include <drogon/HttpController.h>

namespace defuse::controllers {

class SessionController : public drogon::HttpController<SessionController> {
public:
    METHOD_LIST_BEGIN
    ADD_METHOD_TO(SessionController::create, "/api/session",      drogon::Post, drogon::Options);
    ADD_METHOD_TO(SessionController::join,   "/api/session/join", drogon::Post, drogon::Options);
    METHOD_LIST_END

    void create(const drogon::HttpRequestPtr& req,
                std::function<void(const drogon::HttpResponsePtr&)>&& callback);

    void join(const drogon::HttpRequestPtr& req,
              std::function<void(const drogon::HttpResponsePtr&)>&& callback);
};

}  // namespace defuse::controllers
