#include "session_controller.h"

#include "../game/session_manager.h"

#include <nlohmann/json.hpp>

#include <exception>
#include <string>
#include <variant>

namespace defuse::controllers {

namespace {

using nlohmann::json;
using drogon::HttpResponse;
using drogon::HttpRequestPtr;
using drogon::HttpResponsePtr;

HttpResponsePtr jsonResponse(drogon::HttpStatusCode code, json body) {
    auto resp = HttpResponse::newHttpResponse();
    resp->setStatusCode(code);
    resp->setContentTypeCode(drogon::CT_APPLICATION_JSON);
    resp->setBody(body.dump());
    return resp;
}

}  // namespace

void SessionController::create(const HttpRequestPtr& req,
                               std::function<void(const HttpResponsePtr&)>&& callback) {
    int timer_seconds = 600;
    try {
        const auto body = req->getBody();
        if (!body.empty()) {
            auto parsed = json::parse(body);
            if (auto it = parsed.find("timer_seconds"); it != parsed.end() && it->is_number_integer()) {
                timer_seconds = it->get<int>();
            }
        }
    } catch (const std::exception&) {
        // Body was non-empty but not JSON — fall back to default.
    }

    if (timer_seconds < 60 || timer_seconds > 1800) {
        callback(jsonResponse(drogon::k400BadRequest,
                              json{{"error", "invalid_timer_seconds"}}));
        return;
    }

    try {
        auto created = game::SessionManager::instance().create(timer_seconds);
        callback(jsonResponse(drogon::k200OK, json{
            {"session_id",   created.session->id()},
            {"code",         created.session->code()},
            {"player_token", created.token},
            {"role",         game::toString(created.role)},
            {"timer_seconds", created.session->timerSecondsLeft()},
        }));
    } catch (const std::exception& e) {
        LOG_ERROR << "create session failed: " << e.what();
        callback(jsonResponse(drogon::k500InternalServerError,
                              json{{"error", "internal_error"}}));
    }
}

void SessionController::join(const HttpRequestPtr& req,
                             std::function<void(const HttpResponsePtr&)>&& callback) {
    std::string code;
    try {
        const auto parsed = json::parse(req->getBody());
        if (auto it = parsed.find("code"); it != parsed.end() && it->is_string()) {
            code = it->get<std::string>();
        }
    } catch (const std::exception&) {
        callback(jsonResponse(drogon::k400BadRequest,
                              json{{"error", "invalid_json"}}));
        return;
    }

    // Codes are uppercase in the generator; normalize so users can type lowercase.
    for (auto& c : code) {
        if (c >= 'a' && c <= 'z') c = static_cast<char>(c - 'a' + 'A');
    }
    if (code.size() != 4) {
        callback(jsonResponse(drogon::k400BadRequest,
                              json{{"error", "invalid_code"}}));
        return;
    }

    auto outcome = game::SessionManager::instance().joinByCode(code);
    if (auto* err = std::get_if<game::SessionManager::JoinError>(&outcome)) {
        switch (*err) {
            case game::SessionManager::JoinError::NotFound:
                callback(jsonResponse(drogon::k404NotFound,
                                      json{{"error", "session_not_found"}}));
                return;
            case game::SessionManager::JoinError::Full:
                callback(jsonResponse(drogon::k409Conflict,
                                      json{{"error", "session_full"}}));
                return;
            case game::SessionManager::JoinError::AlreadyStarted:
                callback(jsonResponse(drogon::k410Gone,
                                      json{{"error", "session_already_started"}}));
                return;
        }
    }

    auto& joined = std::get<game::SessionManager::Joined>(outcome);
    callback(jsonResponse(drogon::k200OK, json{
        {"session_id",   joined.session->id()},
        {"player_token", joined.token},
        {"role",         game::toString(joined.role)},
        {"timer_seconds", joined.session->timerSecondsLeft()},
    }));
}

}  // namespace defuse::controllers
