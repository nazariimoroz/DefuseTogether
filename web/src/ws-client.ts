// Defuse Together — WebSocket client wrapper.
//
// Thin layer over the browser WebSocket: typed send(), per-type handler
// registration, and exponential-backoff auto-reconnect. UI code subscribes
// to message types; the client owns the socket lifecycle.

import {
    PROTOCOL_VERSION,
    type ClientPayloads,
    type Envelope,
    type ServerEnvelope,
    type ServerMessageType,
    type ServerPayloads,
} from "./protocol.js";

export type WSStatus = "idle" | "connecting" | "open" | "closed" | "reconnecting";

export interface WSClientOptions {
    url: string;
    autoReconnect?: boolean;
    initialBackoffMs?: number;
    maxBackoffMs?: number;
    onStatusChange?: (status: WSStatus) => void;
}

type Handler<K extends ServerMessageType> = (payload: ServerPayloads[K]) => void;
type AnyHandler = (env: ServerEnvelope) => void;

interface ResolvedOptions {
    url: string;
    autoReconnect: boolean;
    initialBackoffMs: number;
    maxBackoffMs: number;
    onStatusChange: ((status: WSStatus) => void) | undefined;
}

export class WSClient {
    private readonly opts: ResolvedOptions;
    private socket: WebSocket | null = null;
    private status: WSStatus = "idle";
    private backoffMs: number;
    private reconnectTimer: number | null = null;
    private readonly handlers = new Map<ServerMessageType, Set<Handler<ServerMessageType>>>();
    private readonly anyHandlers = new Set<AnyHandler>();
    private outbox: string[] = [];

    constructor(options: WSClientOptions) {
        this.opts = {
            url: options.url,
            autoReconnect: options.autoReconnect ?? true,
            initialBackoffMs: options.initialBackoffMs ?? 500,
            maxBackoffMs: options.maxBackoffMs ?? 15_000,
            onStatusChange: options.onStatusChange,
        };
        this.backoffMs = this.opts.initialBackoffMs;
    }

    connect(): void {
        if (this.socket && (this.status === "open" || this.status === "connecting")) {
            return;
        }
        this.setStatus("connecting");
        const sock = new WebSocket(this.opts.url);
        this.socket = sock;

        sock.addEventListener("open", () => {
            this.backoffMs = this.opts.initialBackoffMs;
            this.setStatus("open");
            // Flush any messages queued while disconnected.
            const queued = this.outbox;
            this.outbox = [];
            for (const frame of queued) {
                sock.send(frame);
            }
        });

        sock.addEventListener("message", (event) => {
            this.handleRawMessage(event.data);
        });

        sock.addEventListener("close", () => {
            this.socket = null;
            if (this.opts.autoReconnect) {
                this.setStatus("reconnecting");
                this.scheduleReconnect();
            } else {
                this.setStatus("closed");
            }
        });

        sock.addEventListener("error", () => {
            // `close` fires after `error`; let the close handler manage state.
        });
    }

    close(): void {
        this.opts.autoReconnect = false;
        if (this.reconnectTimer !== null) {
            clearTimeout(this.reconnectTimer);
            this.reconnectTimer = null;
        }
        this.socket?.close();
        this.socket = null;
        this.setStatus("closed");
    }

    send<K extends keyof ClientPayloads>(type: K, payload: ClientPayloads[K]): void {
        const env: Envelope<K & string, ClientPayloads[K]> = {
            v: PROTOCOL_VERSION,
            type: type as K & string,
            payload,
        };
        const frame = JSON.stringify(env);
        if (this.socket && this.status === "open") {
            this.socket.send(frame);
        } else {
            this.outbox.push(frame);
        }
    }

    on<K extends ServerMessageType>(type: K, handler: Handler<K>): () => void {
        let set = this.handlers.get(type);
        if (!set) {
            set = new Set();
            this.handlers.set(type, set);
        }
        set.add(handler as Handler<ServerMessageType>);
        return () => {
            set!.delete(handler as Handler<ServerMessageType>);
        };
    }

    onAny(handler: AnyHandler): () => void {
        this.anyHandlers.add(handler);
        return () => {
            this.anyHandlers.delete(handler);
        };
    }

    getStatus(): WSStatus {
        return this.status;
    }

    private setStatus(next: WSStatus): void {
        if (this.status === next) return;
        this.status = next;
        this.opts.onStatusChange?.(next);
    }

    private handleRawMessage(raw: unknown): void {
        if (typeof raw !== "string") {
            console.warn("[ws] non-string frame", raw);
            return;
        }
        let parsed: unknown;
        try {
            parsed = JSON.parse(raw);
        } catch (err) {
            console.warn("[ws] bad JSON", err, raw);
            return;
        }
        if (!isEnvelope(parsed)) {
            console.warn("[ws] envelope shape mismatch", parsed);
            return;
        }
        const env = parsed as ServerEnvelope;

        for (const h of this.anyHandlers) {
            h(env);
        }
        const set = this.handlers.get(env.type);
        if (!set) return;
        for (const h of set) {
            try {
                (h as Handler<typeof env.type>)(env.payload as never);
            } catch (err) {
                console.error(`[ws] handler for ${env.type} threw`, err);
            }
        }
    }

    private scheduleReconnect(): void {
        if (this.reconnectTimer !== null) return;
        const delay = this.backoffMs;
        this.backoffMs = Math.min(this.backoffMs * 2, this.opts.maxBackoffMs);
        this.reconnectTimer = window.setTimeout(() => {
            this.reconnectTimer = null;
            this.connect();
        }, delay);
    }
}

function isEnvelope(x: unknown): x is Envelope {
    return (
        typeof x === "object" &&
        x !== null &&
        "v" in x &&
        "type" in x &&
        "payload" in x &&
        typeof (x as Record<string, unknown>).type === "string"
    );
}

// Build the default WS URL from the current page location.
// Drogon listens on the same host:port that serves the static page.
export function defaultWsUrl(path = "/ws/game"): string {
    const proto = window.location.protocol === "https:" ? "wss:" : "ws:";
    return `${proto}//${window.location.host}${path}`;
}
