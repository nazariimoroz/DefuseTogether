# Defuse Together

Кооперативна онлайн-гра на двох гравців у браузері. Один створює кімнату й отримує 4-символьний код, другий приєднується за цим кодом. Мета — разом знешкодити бомбу до вибуху таймера. Бомба має чотири сторони-мінігри з асиметричною інформацією — жодну з них неможливо пройти соло.

> **Стан проєкту:** усі етапи (0-9) реалізовані. Прогресія сторін, win/lose, disconnect grace, unit-тести, npx tooling — все працює. Деталь у `C:\Users\Nazariy\.claude\plans\defuse-together-flickering-gizmo.md`.

## Сторони бомби

Послідовність активації: **3 → 1 → 2 → 4**. Глобальний таймер для всієї гри.

| № | Назва | Гравець A | Гравець B |
|---|---|---|---|
| 3 | Дроти | Бачить 6 кольорових дротів, ріже один | Бачить таблицю правил, диктує |
| 1 | Simon Says | Натискає послідовність, чергуючись з B | Те саме чергуванням; кнопки перетасовуються щораунду |
| 2 | Лабіринт зі стінами | Йде по сітці стрілками | Бачить *наступну* конфігурацію стін; кнопка «Перемкнути» |
| 4 | Квантовий лабіринт | Свій вимір, ходить коли аватар у його вимірі | Свій вимір. Портал передає керування партнеру |

Деталі асиметрії та анти-чіт-механіки: [docs/security.md](docs/security.md).

## Стек

| Шар | Технологія |
|---|---|
| Сервер | C++20, **MSVC 2026** (Visual Studio 2026), [Drogon](https://github.com/drogonframework/drogon) 1.9 |
| База даних | SQLite3 (`unofficial::sqlite3`) |
| JSON | nlohmann-json 3 |
| Тести | Catch2 v3 |
| Менеджер пакетів | vcpkg (manifest mode) |
| Збірка | CMake 4 (`CMakePresets.json`) |
| Клієнт | HTML + CSS + TypeScript (`tsc` + `esbuild`) |
| Реалтайм | WebSocket |

## Структура

```
DefuseTogether/
├── server/                  # C++ backend
│   ├── CMakeLists.txt
│   ├── CMakePresets.json
│   ├── vcpkg.json
│   ├── src/
│   │   ├── main.cpp
│   │   ├── controllers/     # HTTP + WS controllers
│   │   ├── db/              # SQLite wrapper + schema.sql
│   │   ├── game/            # Session, side machines, factory
│   │   ├── generators/      # Per-side random generators
│   │   └── protocol/        # Typed WS messages
│   └── tests/               # Catch2 unit tests (stages 1-3)
├── web/                     # Browser client
│   ├── index.html           # Landing (Create/Join)
│   ├── game.html            # Game screen
│   ├── package.json
│   ├── tsconfig.json
│   ├── src/                 # TypeScript sources
│   │   ├── api.ts
│   │   ├── ws-client.ts
│   │   ├── protocol.ts
│   │   ├── game.ts
│   │   └── sides/           # Per-side renderers
│   └── css/
└── docs/
    ├── protocol.md          # WebSocket contract
    ├── security.md          # Spoiler / per-side asymmetry audit
    └── nginx.conf.example   # Reverse proxy example
```

## Вимоги

- **Windows 11**
- **Visual Studio 2026** з C++ build tools (MSVC v144+)
- [**vcpkg**](https://github.com/microsoft/vcpkg) (клонований локально, `2026-04-08` або новіший)
- **CMake 3.25+** (іде в комплекті з VS 2026)
- **Node.js 20+** (для збірки клієнта)
- Змінна оточення `VCPKG_ROOT` вказує на корінь vcpkg

## Запуск з нуля — повна інструкція

### 1. Встановити vcpkg (якщо ще немає)

```powershell
git clone https://github.com/microsoft/vcpkg.git C:\vcpkg
C:\vcpkg\bootstrap-vcpkg.bat -disableMetrics
[Environment]::SetEnvironmentVariable("VCPKG_ROOT", "C:\vcpkg", "User")
# Перезапусти PowerShell щоб змінна підхопилась.
```

### 2. Склонувати репозиторій

```powershell
git clone <repo-url> d:\source\repos\DefuseTogether
cd d:\source\repos\DefuseTogether
```

### 3. Сконфігурувати CMake (vcpkg сам поставить залежності — це може зайняти 15-30 хвилин на першому запуску)

```powershell
cmake -S server -B build\msvc-2026-x64 `
      -G "Visual Studio 18 2026" -A x64 `
      -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_ROOT\scripts\buildsystems\vcpkg.cmake" `
      -DVCPKG_TARGET_TRIPLET=x64-windows
```

Або через CMake preset:

```powershell
cmake --preset msvc-2026-x64 -S server
```

### 4. Зібрати сервер

```powershell
cmake --build build\msvc-2026-x64 --config Debug --parallel
# Або Release:
cmake --build build\msvc-2026-x64 --config Release --parallel
```

Бінарники з'являться у `build\msvc-2026-x64\bin\Debug\`:
- `defuse_server.exe` — сам сервер
- `defuse_tests.exe` — юніт-тести

### 5. Зібрати фронтенд

```powershell
cd web
npm install     # один раз
npm run build   # → web\dist\main.js + game.js
cd ..
```

Альтернатива: `npm run watch` стежить за змінами.

### 6. Запустити сервер

```powershell
.\build\msvc-2026-x64\bin\Debug\defuse_server.exe
```

Запускати **з кореня репозиторію** — сервер шукає `web\` та `server\src\db\schema.sql` відносно поточної директорії.

Очікуваний вивід:

```
[defuse] serving static files from: D:\source\repos\DefuseTogether\web
[defuse] sqlite db: D:\source\repos\DefuseTogether\defuse.db (schema: ...)
[defuse] listening on http://0.0.0.0:8080
```

### 7. Зіграти

1. Відкрий **http://localhost:8080** у двох окремих вкладках (або в Chrome + Firefox).
2. У першій → **«Створити гру»**. Скопіюй 4-символьний код, що з'явився на екрані.
3. У другій → **«Приєднатися»**, введи код → **Приєднатися**.
4. Обидва клієнти автоматично переходять у гру: бачать HUD з кодом, роллю (A/B), номером сторони і таймером.
5. Передавайте інформацію голосом (Discord, телефон — поза скоупом гри). Без вербальної комунікації пройти неможливо.

## Запустити тести

```powershell
.\build\msvc-2026-x64\bin\Debug\defuse_tests.exe --reporter=compact
```

Очікуваний результат: `All tests passed (289 assertions in 31 test cases)`. Покрито:

- **Етап 1 — Протокол:** envelope round-trip, payload struct-and-back, optional fields, msg-type константи.
- **Етап 2 — Сесії:** Session.addPlayer/roleForToken/tryStart, SessionManager.create/joinByCode (happy + NotFound + Full), 50× уникальність 4-символьних кодів.
- **Етап 3 — Сторона 3 + генератор:** детермінізм по seed, computeCorrectIndex по всіх ConditionKind/ActionKind, Side3Wires правильний/помилковий різ, B відхиляється, double-cut no-op, viewFor не лікає correct_index.

Через CTest:

```powershell
ctest --test-dir build\msvc-2026-x64 -C Debug --output-on-failure
```

## Налаштування

- **Таймер бомби:** `POST /api/session` приймає опційне `{"timer_seconds": 600}` (60-1800 с).
- **Disconnect grace:** `Session::kDisconnectGraceSeconds = 30` ([session.h](server/src/game/session.h)).
- **Side 3 wrong-cut penalty:** 30 с ([side3_wires.h](server/src/game/side3_wires.h)).
- **Side 1 wrong-press penalty:** 15 с ([side1_simon.h](server/src/game/side1_simon.h)).
- **Side 2/4 wall-bump penalty:** 5 с.

## Деплой через nginx (опційно)

Приклад VirtualHost для відповідності вимогам лабораторної — див. [docs/nginx.conf.example](docs/nginx.conf.example).

## Розробка

- Стиль коду C++: `.clang-format` (LLVM-based, 4 spaces). Перед комітом — `clang-format -i` на змінені файли.
- TS: `npm run typecheck` має проходити без помилок. ESM-модулі, `strict: true`, `exactOptionalPropertyTypes`.
- Конвенція комітів: `feat(scope):` / `fix(scope):` / `chore:` / `docs:`. Один пункт плану = один коміт.
- Логи Drogon ідуть у stdout; за потреби можна перенаправити у файл.

## Скоуп

**Реалізовано:**
- 4 сторони бомби (3 — Wires, 1 — Simon, 2 — Wall maze, 4 — Quantum maze) з прогресією `3 → 1 → 2 → 4`.
- Сесійна модель з 4-символьними кодами кімнат, токенами гравців.
- WebSocket-протокол v1 (envelope + типізовані повідомлення).
- Глобальний таймер з win/lose, штрафи за помилки.
- Disconnect grace period (30 с) з broadcast `partner_status`.
- SQLite audit log сесій.
- 289 юніт-тестів (Catch2 v3) для етапів 1-3.

**Поза скоупом:**
- Side 4 (детектив) — пропущено за рішенням розробника.
- Мобільна / тач-адаптація (тільки десктоп).
- Акаунти, матчмейкінг, лідерборд.
- IE та legacy-браузери (Chrome / Firefox / Edge сучасних версій).

## Ліцензія

TBD.
