// Defuse Together — Side 3 (Wires) renderer.
//
// Two views:
//   - Player A ("cutter"): six wires shown vertically, clickable.
//   - Player B ("manual"): ordered rules table.

import type { WSClient } from "../ws-client.js";

export type WireColor = "red" | "blue" | "yellow" | "green" | "white" | "black";

interface WireDto {
    index: number;
    color: WireColor;
    cut: boolean;
}

interface RuleDto {
    id: number;
    if: string;
    then: string;
}

export interface Side3View {
    side: 3;
    role_in_side: "cutter" | "manual";
    completed: boolean;
    wires?: WireDto[];
    rules?: RuleDto[];
    rules_order?: string;
}

const COLOR_CSS: Record<WireColor, string> = {
    red:    "#e74c3c",
    blue:   "#3498db",
    yellow: "#f1c40f",
    green:  "#2ecc71",
    white:  "#ecf0f1",
    black:  "#1a1a1a",
};

export function renderSide3(view: Side3View, host: HTMLElement, ws: WSClient): void {
    host.innerHTML = "";

    const root = document.createElement("div");
    root.className = "side3";

    const title = document.createElement("h2");
    title.textContent = view.role_in_side === "cutter"
        ? "Сторона 3 — Дроти (ти ріжеш)"
        : "Сторона 3 — Дроти (ти читаєш правила)";
    root.appendChild(title);

    if (view.role_in_side === "cutter") {
        root.appendChild(renderCutter(view, ws));
    } else {
        root.appendChild(renderManual(view));
    }

    if (view.completed) {
        const banner = document.createElement("div");
        banner.className = "side-banner side-banner-ok";
        banner.textContent = "Сторону знешкоджено ✓";
        root.appendChild(banner);
    }

    host.appendChild(root);
}

function renderCutter(view: Side3View, ws: WSClient): HTMLElement {
    const wrap = document.createElement("div");
    wrap.className = "wires";

    const wires = view.wires ?? [];
    for (const wire of wires) {
        const row = document.createElement("button");
        row.type = "button";
        row.className = "wire";
        row.disabled = wire.cut || view.completed;
        row.setAttribute("data-color", wire.color);
        row.style.setProperty("--wire-color", COLOR_CSS[wire.color]);

        const num = document.createElement("span");
        num.className = "wire-num";
        num.textContent = `#${wire.index + 1}`;
        row.appendChild(num);

        const line = document.createElement("span");
        line.className = "wire-line";
        if (wire.cut) line.classList.add("wire-line-cut");
        row.appendChild(line);

        const label = document.createElement("span");
        label.className = "wire-label";
        label.textContent = wire.cut ? "перерізано" : wire.color;
        row.appendChild(label);

        row.addEventListener("click", () => {
            if (row.disabled) return;
            row.disabled = true;
            ws.send("wire_cut", { wire_index: wire.index });
        });

        wrap.appendChild(row);
    }
    return wrap;
}

function renderManual(view: Side3View): HTMLElement {
    const wrap = document.createElement("div");
    wrap.className = "rules";

    const note = document.createElement("p");
    note.className = "muted";
    note.textContent = view.rules_order ?? "Перевіряй правила по черзі. Перше відповідне виграє.";
    wrap.appendChild(note);

    const list = document.createElement("ol");
    list.className = "rules-list";
    for (const r of view.rules ?? []) {
        const li = document.createElement("li");
        const ifBlock = document.createElement("span");
        ifBlock.className = "rule-if";
        ifBlock.textContent = `Якщо ${r.if}`;
        const arrow = document.createElement("span");
        arrow.className = "rule-arrow";
        arrow.textContent = " → ";
        const thenBlock = document.createElement("span");
        thenBlock.className = "rule-then";
        thenBlock.textContent = r.then;
        li.append(ifBlock, arrow, thenBlock);
        list.appendChild(li);
    }
    wrap.appendChild(list);

    return wrap;
}
