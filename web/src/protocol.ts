// Defuse Together — WebSocket protocol types (v1).
// Mirrors docs/protocol.md and server/src/protocol/messages.h.
//
// Payload shapes are intentionally loose for the side-specific `view`
// blob: each side module narrows it where it consumes the data.

export const PROTOCOL_VERSION = 1 as const;

export type Role = "A" | "B";

// --- Client -> Server message types --------------------------------------

export type ClientMessageType =
    | "join_session"
    | "wire_cut"
    | "simon_press"
    | "maze_move"
    | "wall_toggle"
    | "clue_inspect"
    | "date_submit"
    | "side_select";

export interface JoinSessionPayload {
    session_id: string;
    player_token: string;
}

export interface WireCutPayload {
    wire_index: number;
}

export interface SimonPressPayload {
    button_index: number;
}

export type Direction = "up" | "down" | "left" | "right";

export interface MazeMovePayload {
    direction: Direction;
}

export type WallTogglePayload = Record<string, never>;

export interface ClueInspectPayload {
    clue_id: string;
}

export interface DateSubmitPayload {
    day: number;
    month: number;
    year: number;
}

export interface SideSelectPayload {
    side_id: number;
}

// Map message type → payload type for compile-time type safety on send.
export interface ClientPayloads {
    join_session: JoinSessionPayload;
    wire_cut: WireCutPayload;
    simon_press: SimonPressPayload;
    maze_move: MazeMovePayload;
    wall_toggle: WallTogglePayload;
    clue_inspect: ClueInspectPayload;
    date_submit: DateSubmitPayload;
    side_select: SideSelectPayload;
}

// --- Server -> Client message types --------------------------------------

export type ServerMessageType =
    | "session_started"
    | "state_update"
    | "partner_view"
    | "timer_tick"
    | "side_complete"
    | "game_won"
    | "game_lost"
    | "partner_status"
    | "error";

export interface SessionStartedPayload {
    role: Role;
    active_side: number;
    timer_seconds_left: number;
}

export interface StateUpdatePayload {
    active_side: number;
    timer_seconds_left: number;
    sides_completed: number[];
    view: unknown;  // narrowed in side modules
}

export interface PartnerViewPayload {
    active_side: number;
    view: unknown;
}

export interface TimerTickPayload {
    seconds_left: number;
}

export interface SideCompletePayload {
    completed_side: number;
    next_side?: number;
}

export interface GameWonPayload {
    elapsed_seconds: number;
}

export interface GameLostPayload {
    reason: "timer_expired" | "partner_disconnected" | "fatal_mistake" | string;
}

export interface PartnerStatusPayload {
    role: Role;
    connected: boolean;
    grace_seconds_left: number;
}

export interface ErrorPayload {
    code: string;
    message: string;
    context?: unknown;
}

export interface ServerPayloads {
    session_started: SessionStartedPayload;
    state_update: StateUpdatePayload;
    partner_view: PartnerViewPayload;
    timer_tick: TimerTickPayload;
    side_complete: SideCompletePayload;
    game_won: GameWonPayload;
    game_lost: GameLostPayload;
    partner_status: PartnerStatusPayload;
    error: ErrorPayload;
}

// --- Envelope ------------------------------------------------------------

export interface Envelope<T extends string = string, P = unknown> {
    v: number;
    type: T;
    payload: P;
}

export type ServerEnvelope = {
    [K in ServerMessageType]: Envelope<K, ServerPayloads[K]>;
}[ServerMessageType];
