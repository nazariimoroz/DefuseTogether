# Defuse Together — WebSocket Protocol

Версія: **v1**.

Усі повідомлення — JSON в обох напрямках. Сервер — єдине джерело правди; клієнт не валідує бізнес-логіку, тільки рендерить отриманий стан і шле наміри гравця.

## Envelope

Кожне повідомлення (і від клієнта, і від сервера) має одну й ту ж зовнішню оболонку:

```jsonc
{
    "v": 1,                  // версія протоколу
    "type": "wire_cut",      // дискримінатор; визначає схему payload
    "payload": { /* ... */ } // тип-специфічні дані
}
```

- `v` — ціле, поточна версія `1`. Якщо сервер отримує `v` ≠ підтримуваним, відповідає `error { code: "unsupported_version" }`.
- `type` — `snake_case` ідентифікатор повідомлення.
- `payload` — об'єкт. Якщо повідомлення без даних, `payload: {}`.

## Endpoint

- HTTP (несе сесію): `POST /api/session`, `POST /api/session/join` — див. розділ нижче.
- WebSocket: `GET /ws/game` (Upgrade). Перше повідомлення від клієнта — `join_session`.

---

## HTTP endpoints (поза WebSocket)

### `POST /api/session`

Створити нову сесію.

Запит: пусте тіло або `{ "timer_seconds": 600 }` (опц.).

Відповідь:

```json
{
    "session_id": "8f3a2e1b-...",
    "code": "7B3K",
    "player_token": "abc...",
    "role": "A",
    "timer_seconds": 600
}
```

### `POST /api/session/join`

Приєднатися до існуючої сесії за кодом.

Запит:

```json
{ "code": "7B3K" }
```

Відповідь:

```json
{
    "session_id": "8f3a2e1b-...",
    "player_token": "xyz...",
    "role": "B",
    "timer_seconds": 600
}
```

Помилки HTTP: `404 { "error": "session_not_found" }`, `409 { "error": "session_full" }`, `410 { "error": "session_already_started" }`.

---

## Клієнт → Сервер

### `join_session`

Перше повідомлення після відкриття WS. Привʼязує сокет до сесії.

```json
{
    "v": 1,
    "type": "join_session",
    "payload": {
        "session_id": "8f3a2e1b-...",
        "player_token": "abc..."
    }
}
```

Сервер відповідає або `session_started` (коли обидва підключені), або `state_update` з поточним станом (якщо це переєднання).

### `wire_cut` — сторона 3

```json
{ "v": 1, "type": "wire_cut", "payload": { "wire_index": 2 } }
```

- `wire_index`: 0-5.

### `simon_press` — сторона 1

```json
{ "v": 1, "type": "simon_press", "payload": { "button_index": 1 } }
```

- `button_index`: 0-3 (в поточному відображенні гравця; перетасовка — на сервері).

### `maze_move` — сторони 2 і 5

```json
{ "v": 1, "type": "maze_move", "payload": { "direction": "up" } }
```

- `direction`: `"up" | "down" | "left" | "right"`.

### `wall_toggle` — сторона 2

Без payload (за фактом натискання).

```json
{ "v": 1, "type": "wall_toggle", "payload": {} }
```

### `clue_inspect` — сторона 4

```json
{ "v": 1, "type": "clue_inspect", "payload": { "clue_id": "footprint_north" } }
```

### `date_submit` — сторона 4

```json
{ "v": 1, "type": "date_submit", "payload": { "day": 17, "month": 3, "year": 1986 } }
```

### `side_select` — навігація між сторонами (інформаційне)

Поки прогресія `3 → 4 → 1 → 2 → 5` жорстко керована сервером, це повідомлення — намір гравця "подивитись" сторону (наприклад, оглянути комнату на стороні 4 поки партнер думає над дротами). Сервер відповідає `state_update` з відповідним `partner_view`.

```json
{ "v": 1, "type": "side_select", "payload": { "side_id": 4 } }
```

- `side_id`: 1-5.

---

## Сервер → Клієнт

### `session_started`

Обидва гравці підключені, гра починається.

```json
{
    "v": 1,
    "type": "session_started",
    "payload": {
        "role": "A",
        "active_side": 3,
        "timer_seconds_left": 600
    }
}
```

### `state_update`

Повний поточний стан гри для цього гравця. Сервер шле, коли стан змінюється не з ініціативи цього гравця, або як відповідь на дію.

```json
{
    "v": 1,
    "type": "state_update",
    "payload": {
        "active_side": 3,
        "timer_seconds_left": 587,
        "sides_completed": [],
        "view": { /* див. partner_view */ }
    }
}
```

### `partner_view`

Дельта-апдейт перегляду саме цього гравця (роль-специфічна частина стану). Може приходити окремо або вкладена у `state_update.view`.

Поле `view` залежить від `active_side` та `role` гравця:

#### Сторона 1 (Simon) — обом

```json
{
    "side": 1,
    "round": 3,
    "buttons": [
        { "id": 0, "color": "red" },
        { "id": 1, "color": "green" },
        { "id": 2, "color": "blue" },
        { "id": 3, "color": "yellow" }
    ],
    "sequence_to_show": ["red", "blue", "green"],
    "your_turn": true,
    "presses_done": 0
}
```

`buttons[i].id` — індекс для відправки `simon_press`; `color` — поточний рендер. На наступному раунді мапінг id→color змінюється на сервері незалежно для кожного гравця.

#### Сторона 2 (Лабіринт) — A: гравець, B: перемикач

A:
```json
{
    "side": 2,
    "role_in_side": "walker",
    "grid": { "w": 8, "h": 8 },
    "player_pos": { "x": 0, "y": 0 },
    "goal_pos": { "x": 7, "y": 7 },
    "walls_current": [[0,1],[3,2], "..."]
}
```

B:
```json
{
    "side": 2,
    "role_in_side": "switcher",
    "grid": { "w": 8, "h": 8 },
    "walls_next": [[1,1],[4,2], "..."]
}
```

#### Сторона 3 (Дроти) — A: дроти, B: правила

A:
```json
{
    "side": 3,
    "role_in_side": "cutter",
    "wires": [
        { "index": 0, "color": "red", "cut": false },
        { "index": 1, "color": "blue", "cut": false },
        "..."
    ]
}
```

B:
```json
{
    "side": 3,
    "role_in_side": "manual",
    "rules": [
        { "id": 1, "if": "red_count >= 2", "then": "cut_third_from_top" },
        { "id": 2, "if": "more_blue_than_red", "then": "cut_last_blue" }
    ],
    "rules_order": "evaluate top-to-bottom; first match wins"
}
```

Жоден з гравців не отримує `correct_index` — він обчислюється сервером.

#### Сторона 4 (Детектив) — A: кімната, B: досьє

A:
```json
{
    "side": 4,
    "role_in_side": "investigator",
    "clues": [
        { "id": "footprint_north", "label": "Слід черевика біля вікна", "inspected": false },
        { "id": "cigarette_butt",  "label": "Недопалок на підвіконні",   "inspected": false }
    ],
    "inspected_details": {
        "footprint_north": { "text": "розмір 43, з невеликим нахилом всередину" }
    }
}
```

B:
```json
{
    "side": 4,
    "role_in_side": "analyst",
    "suspects": [
        {
            "id": "s1",
            "name": "Микола Бровко",
            "photo": "/assets/suspects/s1.png",
            "birth": { "day": 17, "month": 3, "year": 1986 },
            "traits": {
                "height_cm": 182,
                "shoe_size": 43,
                "smokes": "Marlboro",
                "handedness": "right",
                "tattoo": null,
                "profession": "механік"
            }
        },
        "..."
    ]
}
```

#### Сторона 5 (Квантовий лабіринт) — асиметрично

Обидва:
```json
{
    "side": 5,
    "active_dimension": "A",
    "controlled_by": "A",
    "your_dimension": "A",
    "grid": { "w": 10, "h": 10 },
    "walls": [[1,2],"..."],
    "portals": [{ "id": "p1", "pos": [3,4] }],
    "start_pos": [0,0],
    "goal_pos_in_dimension_B": [9,9],
    "player_pos_if_visible": [2,3]
}
```

Поле `player_pos_if_visible` присутнє лише якщо гравець керує і знаходиться у *цьому* вимірі. Інакше — `null` або відсутнє.

### `timer_tick`

Раз на секунду.

```json
{ "v": 1, "type": "timer_tick", "payload": { "seconds_left": 587 } }
```

### `side_complete`

```json
{
    "v": 1,
    "type": "side_complete",
    "payload": {
        "completed_side": 3,
        "next_side": 4
    }
}
```

Після цього сервер шле `state_update` з новим `partner_view` під наступну сторону.

### `partner_status`

Sent to the *remaining* player when their partner disconnects, and to
the rejoining player's partner (both ways) when a player comes back.
Hosted on the same envelope as everything else; clients can drive a
visible countdown locally from `grace_seconds_left`.

```json
{
    "v": 1,
    "type": "partner_status",
    "payload": {
        "role": "B",
        "connected": false,
        "grace_seconds_left": 30
    }
}
```

`role` is the player whose state changed, not the recipient. If the
session is not in progress this message is not sent. The grace window
defaults to 30 s; the server side ends the game with
`game_lost(reason="partner_disconnected")` if the player does not
reconnect in time.

### `game_won` / `game_lost`

```json
{ "v": 1, "type": "game_won",  "payload": { "elapsed_seconds": 412 } }
{ "v": 1, "type": "game_lost", "payload": { "reason": "timer_expired" } }
```

`reason`: `"timer_expired" | "partner_disconnected" | "fatal_mistake"` (на майбутнє).

### `error`

```json
{
    "v": 1,
    "type": "error",
    "payload": {
        "code": "invalid_input",
        "message": "wire_index out of range",
        "context": { "wire_index": 99 }
    }
}
```

Коди помилок:
- `unsupported_version`
- `unauthorized` — невірний `player_token`
- `session_not_found`
- `not_your_turn`
- `invalid_input`
- `wrong_side` — дія на неактивній стороні
- `internal_error`

Помилка не закриває WS — клієнт показує повідомлення і чекає на наступний `state_update`.

---

## Часові гарантії

- Heartbeat: не потрібен на v1 — Drogon тримає WS-з'єднання, браузер ловить close. На дисконект — сервер ставить сесію на паузу на N секунд (Етап 8.4) і чекає переєднання з тим же `player_token`.
- Порядок: повідомлення в одному напрямку доставляються по порядку (TCP-гарантії WS).
- Ack: на v1 не використовуємо. Клієнт довіряє сервену; якщо `state_update` не приходить впродовж 2 с після дії — рендерити "очікування".

## Версіонування

Несумісні зміни payload → збільшити `v` і вести два паралельні набори (тимчасово). Сумісні (нові опційні поля) — лишити `v: 1`.

## Розширення на майбутнє

- `request_id` у envelope (для матчингу запит↔відповідь).
- `chat` повідомлення (текстовий чат всередині сесії).
- `spectator_join` для глядача.
