# Defuse Together

Кооперативна онлайн-гра на двох гравців у браузері. Обидва гравці підключаються до однієї сесії через WebSocket, бомба має 5 сторін — кожна окрема міні-гра з асиметричною інформацією між клієнтами. Мета — знешкодити бомбу до вибуху таймера.

> **Стан проєкту:** ранній скоуп. Етап 0 (інфраструктура) — ✅. Етапи 1–9 (протокол, сесії, сторони бомби) — в роботі. Див. план у `C:\Users\Nazariy\.claude\plans\defuse-together-flickering-gizmo.md`.

## Стек

| Шар | Технологія |
|---|---|
| Сервер | C++20, **MSVC 2026** (Visual Studio 2026), [Drogon](https://github.com/drogonframework/drogon) |
| База даних | SQLite3 |
| JSON | nlohmann-json |
| Менеджер пакетів | vcpkg (manifest mode) |
| Збірка | CMake 3.20+ (з `CMakePresets.json`) |
| Клієнт | HTML + CSS + TypeScript (`esbuild` + `tsc`) |
| Реалтайм | WebSocket |

## Структура

```
DefuseTogether/
├── server/                  # C++ backend
│   ├── CMakeLists.txt
│   ├── CMakePresets.json
│   ├── vcpkg.json
│   ├── data/                # суспекти, конфіги
│   └── src/
│       ├── main.cpp
│       ├── controllers/     # Drogon HTTP/WS handlers
│       ├── game/            # session + сторони бомби
│       ├── generators/      # рандомні генератори
│       ├── db/              # SQLite-обгортки
│       └── protocol/        # WebSocket-повідомлення
├── web/                     # клієнт
│   ├── index.html
│   ├── package.json
│   ├── tsconfig.json
│   ├── css/
│   ├── src/                 # TypeScript
│   └── assets/
└── docs/
    └── protocol.md          # WebSocket-контракт (Етап 1)
```

## Вимоги

- Windows 11 + **Visual Studio 2026** (з C++ build tools, MSVC v144+)
- [vcpkg](https://github.com/microsoft/vcpkg) (клоновано локально, змінна `VCPKG_ROOT` вказує на його корінь)
- CMake 3.25+ (іде в комплекті з VS, або встановлюється окремо)
- Node.js 20+ (для збірки клієнта)

## Збірка сервера

```powershell
# 1. Один раз: переконатися, що VCPKG_ROOT виставлено
$env:VCPKG_ROOT = "C:\path\to\vcpkg"

# 2. Конфігурація (vcpkg сам підтягне Drogon, nlohmann-json, sqlite3 з vcpkg.json)
cmake --preset msvc-2026-x64 -S server

# 3. Збірка
cmake --build --preset msvc-2026-x64-debug
# або релізна:
cmake --build --preset msvc-2026-x64-release
```

Альтернативно — пресет `msvc-2026-x64-ninja` для швидшої інкрементальної збірки (потрібен `Developer Command Prompt for VS 2026` або інша оболонка з підвантаженими `vcvars`).

Бінарник: `build/msvc-2026-x64/bin/{Debug|Release}/defuse_server.exe`.

## Збірка клієнта

```powershell
cd web
npm install
npm run build      # одноразовий build → web/dist/main.js
# або:
npm run watch      # стежить за змінами
```

## Запуск

```powershell
# З кореня репо (щоб сервер знайшов ./web):
.\build\msvc-2026-x64\bin\Debug\defuse_server.exe
```

Сервер слухає `http://0.0.0.0:8080`. Відкрий у браузері — побачиш лендінг.

## Розробка

- Стиль коду: `.clang-format` у корені (LLVM-based, 4 spaces). Перед комітом — `clang-format -i` для змінених `.cpp/.h`.
- TS: `npm run typecheck` має проходити без помилок.
- Конвенція комітів: `feat(scope):` / `fix(scope):` / `chore:` / `docs:`. Один пункт плану = один коміт.

## Скоуп

- Платформи клієнта: **тільки десктоп** (Chrome / Firefox / Edge). Мобільна / тач-адаптація — поза скоупом.
- Без акаунтів, без матчмейкінгу. Один раунд = одна сесія.
- Антічит-принцип: усі рандоми та правда стану — на сервері.

## Ліцензія

TBD.
