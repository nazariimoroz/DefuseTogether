// Defuse Together — Side 4 (Quantum maze) renderer.
//
// Each player always sees their own dimension's maze (walls + portals).
// The avatar marker is visible only on whichever dimension currently
// holds the avatar; the other player sees an empty board and has to
// rely on their partner's voice to know what's happening. Arrow keys
// (or WASD) send maze_move and only register when the server says
// `controls: true`.

import type { WSClient } from "../ws-client.js";
import type { Direction } from "../protocol.js";

type WallDir = "up" | "right" | "down" | "left";

interface WallDto { x: number; y: number; dir: WallDir; }
interface PortalDto { id: string; pos: [number, number]; }

export interface Side4View {
    side: 4;
    grid: { w: number; h: number };
    your_dimension: "A" | "B";
    avatar_dimension: "A" | "B";
    controlled_by: "A" | "B";
    controls: boolean;
    walls: WallDto[];
    portals: PortalDto[];
    start_pos: [number, number];
    goal_dimension: "A" | "B";
    goal_pos: [number, number];
    player_pos: [number, number] | null;
    completed: boolean;
}

const CELL_PX = 52;
const GAP_PX  = 2;

let activeKeyHandler: ((ev: KeyboardEvent) => void) | null = null;

function keyToDirection(key: string): Direction | null {
    switch (key) {
        case "ArrowUp":    case "w": case "W": return "up";
        case "ArrowDown":  case "s": case "S": return "down";
        case "ArrowLeft":  case "a": case "A": return "left";
        case "ArrowRight": case "d": case "D": return "right";
        default: return null;
    }
}

export function renderSide4(view: Side4View, host: HTMLElement, ws: WSClient): void {
    host.innerHTML = "";
    unmountSide4();

    const root = document.createElement("div");
    root.className = "side4";

    const title = document.createElement("h2");
    title.textContent = `Сторона 4 — Квантовий лабіринт (вимір ${view.your_dimension})`;
    root.appendChild(title);

    const status = document.createElement("p");
    status.className = "side4-status muted";
    if (view.controls) {
        status.textContent = "Аватар у твоєму вимірі. Стрілки рухають.";
    } else {
        status.textContent =
            `Аватар у вимірі ${view.avatar_dimension}. `
            + "Партнер керує — описуй, що бачиш.";
    }
    root.appendChild(status);

    const board = buildBoard(view);
    root.appendChild(board);

    const legend = document.createElement("p");
    legend.className = "side4-legend muted";
    const goalHere = view.your_dimension === view.goal_dimension;
    legend.textContent =
        (goalHere ? "★ — вихід (тут, у твоєму вимірі)." : "★ — вихід (у іншому вимірі).")
        + ` ◎ — портал (${view.portals.length}).`;
    root.appendChild(legend);

    if (view.completed) {
        const banner = document.createElement("div");
        banner.className = "side-banner side-banner-ok";
        banner.textContent = "Сторону знешкоджено ✓";
        root.appendChild(banner);
    }

    if (view.controls && !view.completed) {
        activeKeyHandler = (ev: KeyboardEvent) => {
            const dir = keyToDirection(ev.key);
            if (!dir) return;
            ev.preventDefault();
            ws.send("maze_move", { direction: dir });
        };
        window.addEventListener("keydown", activeKeyHandler);
    }

    host.appendChild(root);
}

function buildBoard(view: Side4View): HTMLElement {
    const { w, h } = view.grid;
    const board = document.createElement("div");
    board.className = "side4-board";
    board.style.gridTemplateColumns = `repeat(${w}, ${CELL_PX}px)`;
    board.style.gap = `${GAP_PX}px`;

    const wallSet = new Set(view.walls.map((wl) => `${wl.x},${wl.y},${wl.dir}`));
    const portalSet = new Set(view.portals.map((p) => `${p.pos[0]},${p.pos[1]}`));

    const goalHere = view.your_dimension === view.goal_dimension;

    for (let y = 0; y < h; ++y) {
        for (let x = 0; x < w; ++x) {
            const cell = document.createElement("div");
            cell.className = "side4-cell";

            if (wallSet.has(`${x},${y},up`))    cell.classList.add("wall-up");
            if (wallSet.has(`${x},${y},right`)) cell.classList.add("wall-right");
            if (wallSet.has(`${x},${y},down`))  cell.classList.add("wall-down");
            if (wallSet.has(`${x},${y},left`))  cell.classList.add("wall-left");

            if (view.your_dimension === "A"
                && x === view.start_pos[0]
                && y === view.start_pos[1]) {
                cell.classList.add("start");
            }
            if (goalHere
                && x === view.goal_pos[0]
                && y === view.goal_pos[1]) {
                cell.classList.add("goal");
                const flag = document.createElement("span");
                flag.className = "marker marker-goal";
                flag.textContent = "★";
                cell.appendChild(flag);
            }
            if (portalSet.has(`${x},${y}`)) {
                cell.classList.add("portal");
                const ring = document.createElement("span");
                ring.className = "marker marker-portal";
                ring.textContent = "◎";
                cell.appendChild(ring);
            }
            if (view.player_pos
                && x === view.player_pos[0]
                && y === view.player_pos[1]) {
                const dot = document.createElement("span");
                dot.className = "marker marker-player";
                cell.appendChild(dot);
            }
            board.appendChild(cell);
        }
    }
    return board;
}

export function unmountSide4(): void {
    if (activeKeyHandler) {
        window.removeEventListener("keydown", activeKeyHandler);
        activeKeyHandler = null;
    }
}
