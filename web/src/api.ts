// Defuse Together — HTTP API client for session lifecycle.
// Mirrors the endpoints documented in docs/protocol.md.

import type { Role } from "./protocol.js";

export interface SessionCredentials {
    session_id: string;
    player_token: string;
    role: Role;
    timer_seconds: number;
}

export interface CreateSessionResponse extends SessionCredentials {
    code: string;
}

export interface ApiError {
    error: string;
}

async function postJson<T>(path: string, body: unknown): Promise<T> {
    const res = await fetch(path, {
        method: "POST",
        headers: { "Content-Type": "application/json" },
        body: JSON.stringify(body ?? {}),
    });
    const text = await res.text();
    let parsed: unknown = null;
    if (text) {
        try { parsed = JSON.parse(text); } catch { /* fall through */ }
    }
    if (!res.ok) {
        const code = (parsed && typeof parsed === "object" && "error" in (parsed as ApiError))
            ? (parsed as ApiError).error
            : `http_${res.status}`;
        throw new ApiCallError(code, res.status);
    }
    return parsed as T;
}

export class ApiCallError extends Error {
    constructor(public readonly code: string, public readonly status: number) {
        super(code);
        this.name = "ApiCallError";
    }
}

export function createSession(timer_seconds?: number): Promise<CreateSessionResponse> {
    return postJson<CreateSessionResponse>("/api/session",
        timer_seconds ? { timer_seconds } : {});
}

export function joinSession(code: string): Promise<SessionCredentials> {
    return postJson<SessionCredentials>("/api/session/join", { code });
}

// Persist credentials across the landing -> game.html navigation.
const STORAGE_KEY = "defuse.session";

export function storeCredentials(c: SessionCredentials & { code?: string }): void {
    sessionStorage.setItem(STORAGE_KEY, JSON.stringify(c));
}

export function loadCredentials(): (SessionCredentials & { code?: string }) | null {
    const raw = sessionStorage.getItem(STORAGE_KEY);
    if (!raw) return null;
    try { return JSON.parse(raw); } catch { return null; }
}

export function clearCredentials(): void {
    sessionStorage.removeItem(STORAGE_KEY);
}
