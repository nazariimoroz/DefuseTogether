// Defuse Together — game.html entry point.
//
// Loads stashed credentials from sessionStorage, opens the WebSocket,
// sends join_session, then drives the on-screen state machine:
// waiting -> playing -> ended. Side-specific UI lands in later stages.

import { clearCredentials, loadCredentials } from "./api.js";
import {
    WSClient,
    defaultWsUrl,
    type WSStatus,
} from "./ws-client.js";

const screens = {
    waiting: document.getElementById("screen-waiting") as HTMLElement,
    playing: document.getElementById("screen-playing") as HTMLElement,
    ended:   document.getElementById("screen-ended")   as HTMLElement,
};

const hud = {
    code:   document.getElementById("hud-code")   as HTMLElement,
    role:   document.getElementById("hud-role")   as HTMLElement,
    side:   document.getElementById("hud-side")   as HTMLElement,
    timer:  document.getElementById("hud-timer")  as HTMLElement,
    status: document.getElementById("hud-status") as HTMLElement,
};

const bigCode      = document.getElementById("big-code")    as HTMLElement;
const playingSide  = document.getElementById("playing-side") as HTMLElement;
const endTitle     = document.getElementById("end-title")   as HTMLElement;
const endReason    = document.getElementById("end-reason")  as HTMLElement;
const errorBox     = document.getElementById("error")       as HTMLElement;

type Screen = keyof typeof screens;

function showScreen(name: Screen): void {
    for (const key of Object.keys(screens) as Screen[]) {
        screens[key].classList.toggle("hidden", key !== name);
    }
}

function showError(msg: string): void {
    errorBox.textContent = msg;
    errorBox.hidden = false;
}

function fmtTimer(seconds: number): string {
    const m = Math.floor(seconds / 60);
    const s = seconds % 60;
    return `${String(m).padStart(2, "0")}:${String(s).padStart(2, "0")}`;
}

function setStatus(status: WSStatus): void {
    hud.status.textContent = status;
    hud.status.setAttribute("data-state", status);
}

// --- bootstrap -----------------------------------------------------------

const creds = loadCredentials();
const urlParams = new URLSearchParams(window.location.search);
const codeFromUrl = urlParams.get("code") ?? "";

if (!creds) {
    showError("Немає активної сесії. Створи нову гру з головної.");
    showScreen("ended");
    endTitle.textContent = "Сесію не знайдено";
} else {
    hud.code.textContent = creds.code ?? codeFromUrl ?? "----";
    hud.role.textContent = creds.role;
    hud.side.textContent = "—";
    hud.timer.textContent = fmtTimer(creds.timer_seconds);
    bigCode.textContent = creds.code ?? codeFromUrl ?? "----";

    const ws = new WSClient({
        url: defaultWsUrl("/ws/game"),
        onStatusChange: setStatus,
    });

    ws.on("session_started", (p) => {
        hud.role.textContent = p.role;
        hud.side.textContent = String(p.active_side);
        hud.timer.textContent = fmtTimer(p.timer_seconds_left);
        playingSide.textContent = String(p.active_side);
        showScreen("playing");
    });

    ws.on("timer_tick", (p) => {
        hud.timer.textContent = fmtTimer(p.seconds_left);
    });

    ws.on("state_update", (p) => {
        hud.side.textContent = String(p.active_side);
        hud.timer.textContent = fmtTimer(p.timer_seconds_left);
    });

    ws.on("side_complete", (p) => {
        if (p.next_side !== undefined) {
            hud.side.textContent = String(p.next_side);
            playingSide.textContent = String(p.next_side);
        }
    });

    ws.on("game_won", (p) => {
        endTitle.textContent = "Бомбу знешкоджено!";
        endReason.textContent = `Час, який залишився після завершення: ${fmtTimer(p.elapsed_seconds)}`;
        showScreen("ended");
        clearCredentials();
    });

    ws.on("game_lost", (p) => {
        endTitle.textContent = "Бомба вибухнула";
        endReason.textContent = p.reason === "timer_expired"
            ? "Час вийшов."
            : `Причина: ${p.reason}`;
        showScreen("ended");
        clearCredentials();
    });

    ws.on("error", (p) => {
        showError(`${p.code}: ${p.message}`);
    });

    ws.connect();
    // Send join_session immediately; WSClient buffers until the socket opens.
    ws.send("join_session", {
        session_id: creds.session_id,
        player_token: creds.player_token,
    });

    showScreen("waiting");
}

export {};
