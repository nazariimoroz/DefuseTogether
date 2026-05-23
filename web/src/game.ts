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
import { renderSide3, type Side3View } from "./sides/side3.js";
import { renderSide1, type Side1View } from "./sides/side1.js";
import { renderSide2, unmountSide2, type Side2View } from "./sides/side2.js";
import { renderSide4, unmountSide4, type Side4View } from "./sides/side4.js";

const screens = {
    waiting: document.getElementById("screen-waiting") as HTMLElement,
    playing: document.getElementById("screen-playing") as HTMLElement,
    ended:   document.getElementById("screen-ended")   as HTMLElement,
};

const sideHost = document.getElementById("side-host") as HTMLElement;

const hud = {
    code:   document.getElementById("hud-code")   as HTMLElement,
    role:   document.getElementById("hud-role")   as HTMLElement,
    side:   document.getElementById("hud-side")   as HTMLElement,
    timer:  document.getElementById("hud-timer")  as HTMLElement,
    status: document.getElementById("hud-status") as HTMLElement,
};

const bigCode      = document.getElementById("big-code")     as HTMLElement;
const endTitle     = document.getElementById("end-title")    as HTMLElement;
const endReason    = document.getElementById("end-reason")   as HTMLElement;
const endDetail    = document.getElementById("end-detail")   as HTMLElement;
const btnNewGame   = document.getElementById("btn-new-game") as HTMLButtonElement;
const errorBox     = document.getElementById("error")        as HTMLElement;
const toast        = document.getElementById("toast")        as HTMLElement;
const disconnectOverlay   = document.getElementById("disconnect-overlay")   as HTMLElement;
const disconnectCountdown = document.getElementById("disconnect-countdown") as HTMLElement;

let toastTimer: number | null = null;
function showToast(message: string, kind: "ok" | "error" = "ok", durationMs = 3500): void {
    toast.textContent = message;
    toast.setAttribute("data-kind", kind);
    toast.hidden = false;
    if (toastTimer !== null) clearTimeout(toastTimer);
    toastTimer = window.setTimeout(() => {
        toast.hidden = true;
        toastTimer = null;
    }, durationMs);
}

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
        // For the first player to arrive, we keep showing the waiting screen
        // until state_update arrives with a side view to render.
    });

    ws.on("timer_tick", (p) => {
        hud.timer.textContent = fmtTimer(p.seconds_left);
    });

    ws.on("state_update", (p) => {
        hud.side.textContent = String(p.active_side);
        hud.timer.textContent = fmtTimer(p.timer_seconds_left);
        renderActiveSide(p.active_side, p.view);
        showScreen("playing");
    });

    ws.on("partner_view", (p) => {
        hud.side.textContent = String(p.active_side);
        renderActiveSide(p.active_side, p.view);
        showScreen("playing");
    });

    ws.on("side_complete", (p) => {
        const msg = p.next_side !== undefined
            ? `Сторону ${p.completed_side} знешкоджено! Далі — сторона ${p.next_side}.`
            : `Сторону ${p.completed_side} знешкоджено!`;
        showToast(msg, "ok", 4500);
        if (p.next_side !== undefined) {
            hud.side.textContent = String(p.next_side);
        }
    });

    function renderActiveSide(side: number, view: unknown): void {
        // Tear down arrow-key listeners owned by other sides when switching.
        if (side !== 2) unmountSide2();
        if (side !== 4) unmountSide4();
        if (side === 3 && isSide3View(view)) {
            renderSide3(view, sideHost, ws);
        } else if (side === 1 && isSide1View(view)) {
            renderSide1(view, sideHost, ws);
        } else if (side === 2 && isSide2View(view)) {
            renderSide2(view, sideHost, ws);
        } else if (side === 4 && isSide4View(view)) {
            renderSide4(view, sideHost, ws);
        } else {
            sideHost.innerHTML = `<p class="muted">Сторону ${side} ще не реалізовано.</p>`;
        }
    }

    ws.on("game_won", (p) => {
        unmountSide2();
        unmountSide4();
        disconnectOverlay.hidden = true;
        ws.close();
        endTitle.textContent = "Бомбу знешкоджено!";
        endReason.textContent = `Витрачено: ${fmtTimer(p.elapsed_seconds)}`;
        endDetail.textContent = "";
        showScreen("ended");
        clearCredentials();
    });

    ws.on("game_lost", (p) => {
        unmountSide2();
        unmountSide4();
        disconnectOverlay.hidden = true;
        ws.close();
        endTitle.textContent = "Бомба вибухнула";
        endReason.textContent =
            p.reason === "timer_expired"      ? "Час вийшов."
          : p.reason === "partner_disconnected" ? "Партнер відʼєднався і не повернувся вчасно."
          : `Причина: ${p.reason}`;
        endDetail.textContent = "";
        showScreen("ended");
        clearCredentials();
    });

    ws.on("error", (p) => {
        // For transient gameplay errors (wrong wire input etc.) prefer a
        // toast over the persistent error box at the bottom of the page.
        if (p.code === "invalid_input" || p.code === "wrong_side" || p.code === "not_your_turn") {
            showToast(p.message, "error", 3000);
        } else {
            showError(`${p.code}: ${p.message}`);
        }
    });

    let disconnectTimer: number | null = null;
    ws.on("partner_status", (p) => {
        if (p.connected) {
            disconnectOverlay.hidden = true;
            if (disconnectTimer !== null) {
                clearInterval(disconnectTimer);
                disconnectTimer = null;
            }
            showToast(`Гравець ${p.role} повернувся.`, "ok", 2500);
        } else {
            disconnectOverlay.hidden = false;
            let remaining = Math.max(0, p.grace_seconds_left);
            disconnectCountdown.textContent = String(remaining);
            if (disconnectTimer !== null) clearInterval(disconnectTimer);
            disconnectTimer = window.setInterval(() => {
                remaining = Math.max(0, remaining - 1);
                disconnectCountdown.textContent = String(remaining);
                if (remaining === 0) {
                    if (disconnectTimer !== null) {
                        clearInterval(disconnectTimer);
                        disconnectTimer = null;
                    }
                }
            }, 1000);
        }
    });

    ws.connect();
    // Send join_session immediately; WSClient buffers until the socket opens.
    ws.send("join_session", {
        session_id: creds.session_id,
        player_token: creds.player_token,
    });

    showScreen("waiting");
}

btnNewGame?.addEventListener("click", () => {
    clearCredentials();
    window.location.assign("/");
});

function isSide3View(v: unknown): v is Side3View {
    return typeof v === "object" && v !== null
        && (v as { side?: unknown }).side === 3
        && ((v as { role_in_side?: unknown }).role_in_side === "cutter"
            || (v as { role_in_side?: unknown }).role_in_side === "manual");
}

function isSide1View(v: unknown): v is Side1View {
    return typeof v === "object" && v !== null
        && (v as { side?: unknown }).side === 1
        && Array.isArray((v as { buttons?: unknown }).buttons)
        && Array.isArray((v as { sequence_to_show?: unknown }).sequence_to_show);
}

function isSide2View(v: unknown): v is Side2View {
    return typeof v === "object" && v !== null
        && (v as { side?: unknown }).side === 2
        && ((v as { role_in_side?: unknown }).role_in_side === "walker"
            || (v as { role_in_side?: unknown }).role_in_side === "switcher");
}

function isSide4View(v: unknown): v is Side4View {
    return typeof v === "object" && v !== null
        && (v as { side?: unknown }).side === 4
        && Array.isArray((v as { walls?: unknown }).walls)
        && Array.isArray((v as { portals?: unknown }).portals);
}

export {};
