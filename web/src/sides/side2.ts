// Defuse Together — Side 2 (Wall-toggle maze) renderer.
//
// Player A (walker) sees walls_current + their position; arrow keys move
// them. Player B (switcher) sees walls_next (what walls *would* be there
// after a toggle) and a button to apply the toggle. Neither view shows
// the other player's perspective.

import type { WSClient } from "../ws-client.js";
import type { Direction } from "../protocol.js";

type WallDir = "up" | "right" | "down" | "left";

interface WallDto {
    x: number;
    y: number;
    dir: WallDir;
}

export interface Side2View {
    side: 2;
    role_in_side: "walker" | "switcher";
    grid: { w: number; h: number };
    start_pos: [number, number];
    goal_pos: [number, number];
    completed: boolean;
    player_pos?: [number, number];
    walls_current?: WallDto[];
    walls_next?: WallDto[];
    config_count?: number;
}

const CELL_PX = 56;
const GAP_PX  = 2;

// One arrow-key listener at a time — make sure we tear it down on
// every re-render so an old view doesn't keep responding.
let activeKeyHandler: ((ev: KeyboardEvent) => void) | null = null;

export function renderSide2(view: Side2View, host: HTMLElement, ws: WSClient): void {
    host.innerHTML = "";

    if (activeKeyHandler) {
        window.removeEventListener("keydown", activeKeyHandler);
        activeKeyHandler = null;
    }

    const root = document.createElement("div");
    root.className = "side2";

    const title = document.createElement("h2");
    title.textContent = view.role_in_side === "walker"
        ? "Сторона 2 — Лабіринт (ти йдеш)"
        : "Сторона 2 — Лабіринт (ти перемикаєш стіни)";
    root.appendChild(title);

    const status = document.createElement("p");
    status.className = "side2-status muted";
    status.textContent = view.role_in_side === "walker"
        ? "Стрілки рухають. Партнер бачить, які стіни будуть після перемикання."
        : `Ти бачиш наступну конфігурацію (одну з ${view.config_count ?? "?"}). `
          + "Натисни Перемкнути, коли партнер скаже.";
    root.appendChild(status);

    const board = buildBoard(view);
    root.appendChild(board);

    if (view.role_in_side === "switcher") {
        const toggle = document.createElement("button");
        toggle.type = "button";
        toggle.className = "side2-toggle";
        toggle.textContent = "Перемкнути стіни";
        toggle.disabled = view.completed;
        toggle.addEventListener("click", () => {
            if (toggle.disabled) return;
            ws.send("wall_toggle", {});
        });
        root.appendChild(toggle);
    }

    if (view.completed) {
        const banner = document.createElement("div");
        banner.className = "side-banner side-banner-ok";
        banner.textContent = "Сторону знешкоджено ✓";
        root.appendChild(banner);
    }

    if (view.role_in_side === "walker" && !view.completed) {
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

function keyToDirection(key: string): Direction | null {
    switch (key) {
        case "ArrowUp":    case "w": case "W": return "up";
        case "ArrowDown":  case "s": case "S": return "down";
        case "ArrowLeft":  case "a": case "A": return "left";
        case "ArrowRight": case "d": case "D": return "right";
        default: return null;
    }
}

function buildBoard(view: Side2View): HTMLElement {
    const { w, h } = view.grid;
    const board = document.createElement("div");
    board.className = "side2-board";
    board.style.gridTemplateColumns = `repeat(${w}, ${CELL_PX}px)`;
    board.style.gap = `${GAP_PX}px`;

    const walls = (view.role_in_side === "walker"
        ? view.walls_current
        : view.walls_next) ?? [];
    const wallSet = new Set(walls.map((w) => `${w.x},${w.y},${w.dir}`));

    for (let y = 0; y < h; ++y) {
        for (let x = 0; x < w; ++x) {
            const cell = document.createElement("div");
            cell.className = "side2-cell";

            if (wallSet.has(`${x},${y},up`))    cell.classList.add("wall-up");
            if (wallSet.has(`${x},${y},right`)) cell.classList.add("wall-right");
            if (wallSet.has(`${x},${y},down`))  cell.classList.add("wall-down");
            if (wallSet.has(`${x},${y},left`))  cell.classList.add("wall-left");

            if (x === view.start_pos[0] && y === view.start_pos[1]) {
                cell.classList.add("start");
            }
            if (x === view.goal_pos[0] && y === view.goal_pos[1]) {
                cell.classList.add("goal");
                const flag = document.createElement("span");
                flag.className = "marker marker-goal";
                flag.textContent = "★";
                cell.appendChild(flag);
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

// Exported so game.ts can tear down the listener on screen transitions
// (game won/lost, switching sides).
export function unmountSide2(): void {
    if (activeKeyHandler) {
        window.removeEventListener("keydown", activeKeyHandler);
        activeKeyHandler = null;
    }
}
