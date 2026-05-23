// Defuse Together — web client entry point.
// Wires up the WSClient stub. Real UI (create/join, sides) lands in Stage 2+.

import { WSClient, defaultWsUrl } from "./ws-client.js";

const ws = new WSClient({
    url: defaultWsUrl(),
    autoReconnect: false,  // landing page should not auto-connect yet
    onStatusChange: (s) => console.log("[ws] status:", s),
});

// Expose for ad-hoc DevTools poking until proper UI exists.
(window as unknown as { __defuse?: { ws: WSClient } }).__defuse = { ws };

console.log("Defuse Together client loaded");

export {};
