# Быстрый старт

## 1. Что понадобится

- Компилятор с поддержкой C++17: GCC 9+, Clang 10+ или MSVC 2019+.
- CMake 3.20+.
- Ninja (не обязательно, но быстрее).
- SDL2 (разработческий пакет) и OpenGL-драйвер.
- Для комфортной работы — VS Code.

Движок использует:

- **SDL2** — окно, ввод, OpenGL-контекст, таймеры.
- **sokol_gfx** — кроссплатформенный слой 3D-рендеринга (поставляется в `third_party/`).
- **OpenGL 3.3 Core** — бэкенд sokol_gfx на этой итерации.

## 2. Установка зависимостей

### Debian / Ubuntu

```bash
sudo apt update
sudo apt install build-essential cmake ninja-build libsdl2-dev libgl1-mesa-dev
```

### Fedora

```bash
sudo dnf install gcc-c++ cmake ninja-build SDL2-devel mesa-libGL-devel
```

### Arch Linux

```bash
sudo pacman -S base-devel cmake ninja sdl2 mesa
```

### Windows

1. Установите **Visual Studio 2022** с рабочей нагрузкой «Разработка классических приложений на C++».
2. Установите **CMake**.
3. Установите SDL2 одним из способов:
   - через [vcpkg](https://vcpkg.io/): `vcpkg install sdl2:x64-windows`;
   - вручную: скачайте SDL2 development libraries для Visual C++ и укажите `SDL2_DIR` при конфигурации CMake.

CMake ищет `SDL2::SDL2` (пакет SDL2) либо использует `pkg-config`.

## 3. Сборка

Из корня репозитория:

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Если Ninja не установлен, уберите `-G Ninja`:

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j 4
```

После сборки появится исполняемый файл `build/aethryn` (Windows: `build/Release/aethryn.exe`).

### Команда `aethryn` в PATH

Чтобы VS Code, задачи и терминал находили движок по имени `aethryn`:

```bash
./scripts/install-local.sh
```

Скрипт создаёт симлинк `~/.local/bin/aethryn -> <repo>/build/aethryn`. Каталог `~/.local/bin` обычно уже есть в `PATH`.

Проверка:

```bash
aethryn --version
```

Если `~/.local/bin` не в `PATH`, добавьте в `~/.bashrc` / `~/.zshrc`:

```bash
export PATH="$HOME/.local/bin:$PATH"
```

На Windows добавьте каталог с `aethryn.exe` в `PATH` или укажите путь в настройках VS Code `aethryn.executable`.

> **Windows:** динамическая библиотека `SDL2.dll` должна лежать рядом с `aethryn.exe` либо быть доступна через `PATH`. При сборке через vcpkg обычно нужен файл из `vcpkg_installed/x64-windows/bin/SDL2.dll`.

### Windows через vcpkg

```powershell
cmake -S . -B build -A x64 `
  -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake `
  -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release
```

## 4. Первый запуск

```bash
./build/aethryn run examples/hello_world.ae
```

Должно открыться окно с 3D-сценой: земля, куб и сфера.

Проверка без окна (полезно для CI и серверов без GPU):

```bash
./build/aethryn run examples/hello_world.ae --headless --frames 60
```

Вывод:

```text
[aethryn] headless run: examples/hello_world.ae, 60 frame(s)
...
[aethryn] headless finished: 60 frame(s), 1.00s, 3 entities, 0 script error(s)
```

## 5. Создание своего проекта

```bash
./build/aethryn new my_game
cd my_game
../build/aethryn run main.ae
```

`aethryn new` создаст:

```text
my_game/
├── main.ae
├── README.md
├── assets/
└── .vscode/tasks.json
```

Дальше открывайте папку в VS Code и редактируйте `main.ae`.

## 6. Сборка игры в отдельное приложение

```bash
./build/aethryn build examples/assets_demo.ae -o dist/assets_demo --copy-assets
./dist/assets_demo
```

Скрипт игры встраивается в копию исполняемого файла движка. Флаг `--copy-assets` копирует папку `assets/` рядом с приложением.

> На Linux нужно, чтобы у файла было право на исполнение. `aethryn build` выставляет его автоматически.

## 7. VS Code

1. Откройте папку `Aethryn` в VS Code.
2. Установите расширение из `vscode-aethryn/` — инструкция в [vscode.md](vscode.md).
3. Нажмите `Ctrl+Shift+B` и выберите задачу **Aethryn: Run** (для проектов, созданных через `aethryn new`) либо запустите команду **AETHRYN: Run** из палитры команд.

## 8. Готовая FPS-игра

```bash
aethryn run games/fps/game.ae
```

Мышь — обзор, `WASD` — движение, ЛКМ — стрельба, `R` — перезарядка,
`Escape` — пауза. При запуске нажмите ЛКМ, чтобы захватить мышь и начать игру.

Подробнее: [../games/fps/README.md](../games/fps/README.md).

## 9. Частые проблемы

### `SDL2` не найден

- Linux: установите `libsdl2-dev` / `SDL2-devel`.
- Windows: передайте `-DCMAKE_TOOLCHAIN_FILE=...` от vcpkg или `-DSDL2_DIR=...`.
- Проверьте, что `pkg-config --modversion sdl2` работает.

### Окно не открывается, но headless работает

- Нет графической сессии (`DISPLAY`/Wayland) или GPU-драйвера.
- На сервере используйте `--headless`.
- На Linux проверьте, что установлен `mesa`/проприетарный драйвер и доступен OpenGL 3.3 Core.

### `GL_UNIFORMBLOCK_NAME_NOT_FOUND_IN_SHADER`

Это предупреждение может появляться на некоторых драйверах. В текущей версии рендер использует обычные uniform-переменные и не должен зависеть от этого предупреждения. Если вы видите его и картинка не рисуется, пришлите вывод консоли и версию драйвера.

### Игра не видит ассет

Путь в `Mesh { asset: "assets/foo.obj" }` разрешается относительно **каталога скрипта** при `aethryn run`, и относительно **каталога исполняемого файла** у standalone-сборки. Используйте `--copy-assets` или копируйте `assets/` вручную.
