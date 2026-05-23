// Stage 1 — protocol envelope and message round-trips.

#include "protocol/messages.h"

#include <catch2/catch_test_macros.hpp>
#include <nlohmann/json.hpp>

using nlohmann::json;
namespace proto = defuse::protocol;

TEST_CASE("Envelope round-trips through JSON", "[protocol]") {
    proto::Envelope env;
    env.type = "wire_cut";
    env.payload = json{{"wire_index", 3}};

    const json j = env;
    CHECK(j["v"] == proto::kProtocolVersion);
    CHECK(j["type"] == "wire_cut");
    CHECK(j["payload"]["wire_index"] == 3);

    const auto parsed = j.get<proto::Envelope>();
    CHECK(parsed.v == proto::kProtocolVersion);
    CHECK(parsed.type == "wire_cut");
    CHECK(parsed.payload["wire_index"].get<int>() == 3);
}

TEST_CASE("JoinSession payload round-trip", "[protocol]") {
    proto::JoinSession in{"sess-id-123", "tok-456"};
    const json j = in;
    CHECK(j["session_id"] == "sess-id-123");
    CHECK(j["player_token"] == "tok-456");

    const auto out = j.get<proto::JoinSession>();
    CHECK(out.session_id == "sess-id-123");
    CHECK(out.player_token == "tok-456");
}

TEST_CASE("WireCut, SimonPress and DateSubmit payloads round-trip", "[protocol]") {
    const json wc = proto::WireCut{4};
    CHECK(wc["wire_index"] == 4);
    CHECK(wc.get<proto::WireCut>().wire_index == 4);

    const json sp = proto::SimonPress{2};
    CHECK(sp["button_index"] == 2);
    CHECK(sp.get<proto::SimonPress>().button_index == 2);

    const json ds = proto::DateSubmit{17, 3, 1986};
    CHECK(ds["day"] == 17);
    CHECK(ds["month"] == 3);
    CHECK(ds["year"] == 1986);
    const auto out = ds.get<proto::DateSubmit>();
    CHECK(out.day == 17);
    CHECK(out.month == 3);
    CHECK(out.year == 1986);
}

TEST_CASE("SideComplete encodes next_side only when present", "[protocol]") {
    SECTION("with next_side") {
        proto::SideComplete sc;
        sc.completed_side = 3;
        sc.next_side = 4;
        const json j = sc;
        CHECK(j["completed_side"] == 3);
        CHECK(j["next_side"] == 4);
        const auto out = j.get<proto::SideComplete>();
        CHECK(out.completed_side == 3);
        REQUIRE(out.next_side.has_value());
        CHECK(*out.next_side == 4);
    }
    SECTION("without next_side") {
        proto::SideComplete sc;
        sc.completed_side = 5;
        const json j = sc;
        CHECK(j["completed_side"] == 5);
        CHECK_FALSE(j.contains("next_side"));
        const auto out = j.get<proto::SideComplete>();
        CHECK_FALSE(out.next_side.has_value());
    }
}

TEST_CASE("Error encodes context only when non-empty", "[protocol]") {
    SECTION("bare error has no context field on the wire") {
        proto::Error e{"invalid_input", "wire_index out of range", json::object()};
        const json j = e;
        CHECK(j["code"] == "invalid_input");
        CHECK(j["message"] == "wire_index out of range");
        CHECK_FALSE(j.contains("context"));
    }
    SECTION("context survives the round-trip") {
        proto::Error e{"invalid_input", "bad", json{{"wire_index", 99}}};
        const json j = e;
        REQUIRE(j.contains("context"));
        CHECK(j["context"]["wire_index"] == 99);
        const auto out = j.get<proto::Error>();
        CHECK(out.code == "invalid_input");
        CHECK(out.context["wire_index"] == 99);
    }
}

TEST_CASE("makeEnvelope wraps payloads uniformly", "[protocol]") {
    const json env = proto::makeEnvelope(proto::msg::kWireCut, proto::WireCut{1});
    CHECK(env["v"] == proto::kProtocolVersion);
    CHECK(env["type"] == "wire_cut");
    CHECK(env["payload"]["wire_index"] == 1);
}

TEST_CASE("message type string constants match the protocol doc", "[protocol]") {
    CHECK(std::string(proto::msg::kJoinSession)    == "join_session");
    CHECK(std::string(proto::msg::kWireCut)        == "wire_cut");
    CHECK(std::string(proto::msg::kSimonPress)     == "simon_press");
    CHECK(std::string(proto::msg::kMazeMove)       == "maze_move");
    CHECK(std::string(proto::msg::kWallToggle)     == "wall_toggle");
    CHECK(std::string(proto::msg::kClueInspect)    == "clue_inspect");
    CHECK(std::string(proto::msg::kDateSubmit)     == "date_submit");
    CHECK(std::string(proto::msg::kSideSelect)     == "side_select");

    CHECK(std::string(proto::msg::kSessionStarted) == "session_started");
    CHECK(std::string(proto::msg::kStateUpdate)    == "state_update");
    CHECK(std::string(proto::msg::kPartnerView)    == "partner_view");
    CHECK(std::string(proto::msg::kTimerTick)      == "timer_tick");
    CHECK(std::string(proto::msg::kSideComplete)   == "side_complete");
    CHECK(std::string(proto::msg::kGameWon)        == "game_won");
    CHECK(std::string(proto::msg::kGameLost)       == "game_lost");
    CHECK(std::string(proto::msg::kError)          == "error");
}
