// Defuse Together — landing page entry point.
// Wires the Create / Join forms to the HTTP API and redirects to game.html
// on success.

import { ApiCallError, createSession, joinSession, storeCredentials } from "./api.js";

const btnCreate    = document.getElementById("btn-create")    as HTMLButtonElement | null;
const formJoin     = document.getElementById("form-join")     as HTMLFormElement   | null;
const inputCode    = document.getElementById("input-code")    as HTMLInputElement  | null;
const errorBox     = document.getElementById("error")         as HTMLParagraphElement | null;

function showError(msg: string): void {
    if (!errorBox) return;
    errorBox.textContent = msg;
    errorBox.hidden = false;
}

function clearError(): void {
    if (!errorBox) return;
    errorBox.hidden = true;
    errorBox.textContent = "";
}

function humanizeApiError(code: string): string {
    switch (code) {
        case "session_not_found":      return "Кімнату з таким кодом не знайдено.";
        case "session_full":           return "Кімната вже заповнена.";
        case "session_already_started": return "У цій кімнаті вже триває гра.";
        case "invalid_code":           return "Код має бути з 4 символів.";
        case "invalid_json":           return "Неправильний формат запиту.";
        case "invalid_timer_seconds":  return "Невірний таймер.";
        default:                       return `Помилка: ${code}`;
    }
}

function goToGame(code?: string): void {
    const url = code ? `/game.html?code=${encodeURIComponent(code)}` : "/game.html";
    window.location.assign(url);
}

btnCreate?.addEventListener("click", async () => {
    clearError();
    btnCreate.disabled = true;
    try {
        const res = await createSession();
        storeCredentials({ ...res, code: res.code });
        goToGame(res.code);
    } catch (err) {
        const code = err instanceof ApiCallError ? err.code : "network_error";
        showError(humanizeApiError(code));
        btnCreate.disabled = false;
    }
});

formJoin?.addEventListener("submit", async (event) => {
    event.preventDefault();
    clearError();
    if (!inputCode) return;
    const code = inputCode.value.trim().toUpperCase();
    if (code.length !== 4) {
        showError(humanizeApiError("invalid_code"));
        return;
    }
    const submitBtn = formJoin.querySelector('button[type="submit"]') as HTMLButtonElement | null;
    if (submitBtn) submitBtn.disabled = true;
    try {
        const res = await joinSession(code);
        storeCredentials({ ...res, code });
        goToGame(code);
    } catch (err) {
        const errCode = err instanceof ApiCallError ? err.code : "network_error";
        showError(humanizeApiError(errCode));
        if (submitBtn) submitBtn.disabled = false;
    }
});

// Force uppercase on the code input as the user types.
inputCode?.addEventListener("input", () => {
    const v = inputCode.value.toUpperCase();
    if (v !== inputCode.value) inputCode.value = v;
});

export {};
