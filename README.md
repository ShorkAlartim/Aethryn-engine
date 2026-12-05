# AETHRYN

**AETHRYN** — небольшой 3D-игровой движок, написанный с нуля на C++17, с собственным языком программирования, компонентной архитектурой, физикой, рендерингом через **SDL2 + sokol_gfx** и сборкой игр в отдельные исполняемые файлы.

![AETHRYN: hello world](docs/images/hello_world.png)

> Текущая версия — рабочий MVP `0.1.1`. Он уже собирается, запускает 3D-сцену, считает физику, исполняет скрипты `.ae` и умеет собирать standalone-приложение. Часть возможностей (тени, звук, анимации) запланирована, но пока не реализована — см. [вопросы и ограничения](docs/faq.md#что-поддерживается).

---

## Что уже умеет

- **Собственный DSL AETHRYN** — гибрид декларативного описания сцены и событийного scripting-языка в стиле Swift/Lua.
- **Интерпретатор на C++17** — лексер, парсер с понятными ошибками и tree-walk исполнитель.
- **3D-рендеринг** — SDL2 создаёт окно и контекст OpenGL 3.3 Core, sokol_gfx рисует меши, камера перспективная, есть направленный свет.
- **Текстуры и модели** — PNG/JPG-текстуры, UV-координаты, `.obj`/`.aemesh`, компоненты `Mesh` и `Model`.
- **Сохранения** — JSON-слоты через модуль `save`.
- **Собственная 3D-физика** — гравитация, импульсы, трение, восстановление, AABB- и сферические коллайдеры, триггеры, рейкасты.
- **A* навигация** — сетка по статическим коллайдерам, обход препятствий и прыжковые клетки.
- **Component-based архитектура** — `Transform`, `Rigidbody`, `Collider`, `Mesh` и пользовательские компоненты.
- **Asset pipeline** — импорт `.obj` в компактный `.aemesh`, копирование ресурсов, манифест.
- **VS Code-расширение** — подсветка синтаксиса, сниппеты, команды запуска/проверки/сборки.
- **Standalone-сборка** — `aethryn build game.ae -o game` встраивает скрипт в исполняемый файл движка; игра запускается как обычное приложение.
- **Обфускация** — `--obfuscate` минифицирует скрипт и шифрует встроенный payload; отдельная команда `aethryn obfuscate` создаёт минифицированный `.ae`.
- **HUD и захват мыши** — прицел, здоровье, патроны, счёт; relative mouse mode для FPS.
- **Готовая игра** — шутер от первого лица `games/fps/`.
- **Headless-режим** — для тестов и CI без окна.

---

## Быстрый старт

### Linux

Зависимости (Debian/Ubuntu):

```bash
sudo apt install build-essential cmake ninja-build libsdl2-dev libgl1-mesa-dev
```

Arch Linux:

```bash
sudo pacman -S base-devel cmake ninja sdl2 mesa
```

Сборка:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Чтобы команда `aethryn` была доступна из любого каталога и из VS Code:

```bash
./scripts/install-local.sh
```

Запуск примера:

```bash
aethryn run examples/hello_world.ae
```

(Можно и напрямую: `./build/aethryn run examples/hello_world.ae`.)

Проверка без окна:

```bash
./build/aethryn run examples/hello_world.ae --headless --frames 60
```

### Windows

Нужны Visual Studio 2022 (Desktop C++), CMake и SDL2. Удобнее всего через [vcpkg](https://vcpkg.io/):

```powershell
vcpkg install sdl2:x64-windows

cmake -S . -B build -A x64 `
  -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

Запуск:

```powershell
.\build\Release\aethryn.exe run examples\hello_world.ae
```

Подробности: [docs/quickstart.md](docs/quickstart.md).

---

## Первая игра

Создайте проект:

```bash
./build/aethryn new my_game
cd my_game
../build/aethryn run main.ae
```

Минимальный `main.ae` выглядит так:

```aethryn
app "My Game"

scene Main {
    camera: Camera {
        position: vec3(0, 4, 9)
        look_at: vec3(0, 1, 0)
    }

    light: DirectionalLight {
        direction: vec3(-0.5, -1, -0.3)
        color: rgb(1.0, 0.95, 0.85)
        intensity: 1.0
    }

    entity Ground {
        Transform { position: vec3(0, -0.5, 0), scale: vec3(20, 1, 20) }
        Mesh { primitive: "cube", color: rgb(0.2, 0.3, 0.2) }
        Collider { shape: "box", size: vec3(1, 1, 1) }
    }

    entity Player {
        Transform { position: vec3(0, 1, 0) }
        Mesh { primitive: "sphere", color: rgb(0.2, 0.8, 1.0) }
        Rigidbody { type: "dynamic", mass: 1.0 }
        Collider { shape: "sphere", radius: 0.5 }
    }
}

on update(dt) {
    let player = find("Player")
    if player == nil { return }
    let rb = player.get("Rigidbody")
    if input.key("W") { rb.velocity.z = -5.0 }
    if input.key("S") { rb.velocity.z = 5.0 }
}
```

---

## Готовая игра: шутер от первого лица

```bash
aethryn run games/fps/game.ae
```

![AETHRYN: Breach](docs/images/fps.png)

- мышь — обзор, `WASD` — движение, `Shift` — бег, `Space` — прыжок (удержание — автопрыжок);
- ЛКМ — стрельба, ПКМ — прицел AWP, `R` — перезарядка, `1`–`4` — оружие, `Q` — следующее, `F5`/`F9` — сохранение/загрузка, `Escape` — пауза;
- `Escape` — пауза с меню подключения к серверу; сервер: `python3 games/fps/server.py --port 7777`; клиент: `--join <ip>`;
- стены в арене с коллизиями и нулевым трением; боковые грани объектов не тормозят;
- карта из `games/fps/map/map.obj`: многоуровневая OBJ-арена с OBB- и slope-коллизиями, увеличена в 2 раза;
- четыре оружия с low-poly моделями: пистолет, винтовка, дробовик и AWP с прицелом;
- все параметры игрока и оружия вынесены в блок `НАСТРОЙКИ ИГРЫ` в начале `game.ae`;
- аптечки и ящики патронов с low-poly моделями и респавном;
- PvP-стрельба, headshot-урон, здоровье, патроны и HUD;
- анимации камеры, физическая отдача от выстрелов и следы попаданий на 10 секунд;
- LAN-мультиплеер на 2–16 игроков через отдельный Python-сервер;
- standalone-сборка:

```bash
aethryn build games/fps/game.ae -o dist/breach
./dist/breach
```

Подробнее: [games/fps/README.md](games/fps/README.md).

---

## Команды CLI

```text
aethryn run <game.ae> [--headless] [--frames N] [--verbose] [--asset-root DIR]
aethryn check <game.ae>
aethryn build <game.ae> [-o <app>] [--copy-assets] [--obfuscate]
aethryn obfuscate <game.ae> [-o <output.ae>]
aethryn import <file|dir> [-o <output-dir>]
aethryn new <project-dir>
aethryn --version
aethryn help
```

Примеры:

```bash
# запустить с окном
./build/aethryn run examples/physics_playground.ae

# прогнать 120 кадров без окна (CI)
./build/aethryn run tests/smoke.ae --headless --frames 150

# проверить синтаксис и сцену
./build/aethryn check examples/assets_demo.ae

# собрать standalone-приложение рядом с ассетами
./build/aethryn build examples/assets_demo.ae -o dist/assets_demo --copy-assets

# собрать с обфускацией встроенного скрипта
./build/aethryn build games/fps/game.ae -o dist/breach --copy-assets --obfuscate

# только минифицировать исходник
./build/aethryn obfuscate games/fps/game.ae -o build/game.obfuscated.ae

# импортировать OBJ/PNG в кэш ресурсов
./build/aethryn import examples/assets -o examples/assets/imported
```

Полное описание: [docs/cli.md](docs/cli.md).

---

## VS Code

В репозитории есть расширение `vscode-aethryn/`:

- подсветка `.ae`;
- сниппеты `scene`, `entity`, `prefab`, `on update`, `fn` и другие;
- команды **AETHRYN: Run**, **AETHRYN: Check**, **AETHRYN: Build**;
- задачи `Aethryn: Run` и `Aethryn: Build standalone`;
- автоматическое определение `build/aethryn` в рабочей папке (если движок не в `PATH`).

Установка и настройка: [docs/vscode.md](docs/vscode.md).

---

## Структура репозитория

```text
Aethryn/
├── cli/                  # CLI: run/check/build/import/new + standalone embed
├── engine/
│   ├── include/aethryn/  # публичные заголовки движка
│   └── src/              # лексер, парсер, интерпретатор, ECS, физика, рендер
├── third_party/          # sokol_gfx.h, sokol_log.h
├── examples/             # игры и ассеты
├── tests/                # headless smoke-тест
├── docs/                 # документация на русском
├── vscode-aethryn/       # расширение VS Code
└── CMakeLists.txt
```

---

## Документация

- **[Пошаговый гайд по урокам](docs/tutorial.md)** — от установки до FPS и GitHub
- [Быстрый старт](docs/quickstart.md)
- [Язык AETHRYN](docs/language/README.md) — синтаксис, типы, события, команды и примеры
- [API: компоненты, функции, модули](docs/api.md)
- [Архитектура движка](docs/engine.md)
- [CLI](docs/cli.md)
- [VS Code](docs/vscode.md)
- [Вопросы и ответы, ограничения, roadmap](docs/faq.md)
- [Примеры](examples/README.md)
- [FPS-игра](games/fps/README.md)

---

## Лицензия

Код AETHRYN распространяется по лицензии [MIT](LICENSE). 
Сторонние файлы `sokol_gfx.h` и `sokol_log.h` распространяются по лицензии zlib из проекта [sokol](https://github.com/floooh/sokol).
