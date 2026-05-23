// Defuse Together — Side 1 (Simon Says) renderer.
//
// Plays back the canonical sequence with a colored-button animation,
// then accepts presses from the active player. Buttons are arranged in
// a 2x2 grid; the local id -> color mapping comes from the server and
// reshuffles every round so position is never a stable cue.

import type { WSClient } from "../ws-client.js";

export type SimonColor = "red" | "green" | "blue" | "yellow";

interface ButtonDto {
    id: number;
    color: SimonColor;
}

export interface Side1View {
    side: 1;
    round: number;
    target_rounds: number;
    buttons: ButtonDto[];
    sequence_to_show: SimonColor[];
    your_turn: boolean;
    active_role: "A" | "B";
    turn_role: "A" | "B";
    presses_done: number;
    completed: boolean;
}

const COLOR_CSS: Record<SimonColor, string> = {
    red:    "#e74c3c",
    green:  "#2ecc71",
    blue:   "#3498db",
    yellow: "#f1c40f",
};

const FLASH_ON_MS  = 420;
const FLASH_OFF_MS = 160;

// Track the last sequence we already animated so re-renders (e.g. after a
// state_update following our own press) don't re-flash the whole list.
const animatedKey = (v: Side1View): string =>
    `${v.round}|${v.sequence_to_show.join(",")}|${v.turn_role}`;

let lastAnimatedKey = "";
let inFlight: number[] = [];

function cancelFlashes(): void {
    for (const t of inFlight) clearTimeout(t);
    inFlight = [];
}

export function renderSide1(view: Side1View, host: HTMLElement, ws: WSClient): void {
    host.innerHTML = "";
    cancelFlashes();

    const root = document.createElement("div");
    root.className = "side1";

    const title = document.createElement("h2");
    title.textContent = "Сторона 1 — Simon Says";
    root.appendChild(title);

    const status = document.createElement("p");
    status.className = "side1-status";
    const turnLabel = view.your_turn
        ? "твій хід"
        : `хід гравця ${view.turn_role}`;
    status.textContent =
        `Раунд ${view.round}/${view.target_rounds} · ${turnLabel} · `
        + `послідовність ${view.sequence_to_show.length}`;
    root.appendChild(status);

    const grid = document.createElement("div");
    grid.className = "simon-grid";

    const buttonNodes: HTMLButtonElement[] = [];
    for (const b of view.buttons) {
        const btn = document.createElement("button");
        btn.type = "button";
        btn.className = "simon-btn";
        btn.dataset["color"] = b.color;
        btn.dataset["id"] = String(b.id);
        btn.style.setProperty("--btn-color", COLOR_CSS[b.color]);
        btn.disabled = !view.your_turn || view.completed;
        btn.addEventListener("click", () => {
            if (btn.disabled) return;
            ws.send("simon_press", { button_index: b.id });
            flashButton(btn);
        });
        grid.appendChild(btn);
        buttonNodes.push(btn);
    }
    root.appendChild(grid);

    if (view.completed) {
        const banner = document.createElement("div");
        banner.className = "side-banner side-banner-ok";
        banner.textContent = "Сторону знешкоджено ✓";
        root.appendChild(banner);
    }

    host.appendChild(root);

    // Animate the sequence once at the start of each new round (key change).
    // While the sequence flashes, buttons are disabled even for the active
    // player so they can't input out of order.
    const key = animatedKey(view);
    if (key !== lastAnimatedKey && !view.completed && view.presses_done === 0) {
        lastAnimatedKey = key;
        animateSequence(view, buttonNodes);
    }
}

function flashButton(btn: HTMLButtonElement): void {
    btn.classList.add("simon-flash");
    const t = window.setTimeout(() => btn.classList.remove("simon-flash"), 220);
    inFlight.push(t);
}

function animateSequence(view: Side1View, buttons: HTMLButtonElement[]): void {
    // Map canonical color -> the button node that currently displays that
    // color in this client's view (mappings differ between A and B).
    const byColor = new Map<SimonColor, HTMLButtonElement>();
    for (const b of buttons) {
        const c = b.dataset["color"] as SimonColor;
        byColor.set(c, b);
    }

    // Disable input during playback.
    const wasEnabled = buttons.map((b) => !b.disabled);
    for (const b of buttons) b.disabled = true;

    let t = 0;
    view.sequence_to_show.forEach((color, i) => {
        const target = byColor.get(color);
        if (!target) return;
        inFlight.push(window.setTimeout(() => target.classList.add("simon-flash"), t));
        t += FLASH_ON_MS;
        inFlight.push(window.setTimeout(() => target.classList.remove("simon-flash"), t));
        t += FLASH_OFF_MS;
        // After the last flash, restore input state.
        if (i === view.sequence_to_show.length - 1) {
            inFlight.push(window.setTimeout(() => {
                buttons.forEach((b, idx) => { b.disabled = !wasEnabled[idx]; });
            }, t));
        }
    });
}
