# CLI `aethryn`

Главный исполняемый файл — `aethryn`. Он одновременно является:

- запускатором игр `.ae`;
- проверяльщиком скриптов;
- сборщиком standalone-приложений;
- импортёром ассетов;
- генератором новых проектов.

Если запустить **собранную игру**, она автоматически определяет встроенный скрипт и не показывает CLI-команды.

---

## `aethryn run`

```bash
aethryn run <game.ae> [опции]
```

Открывает окно и запускает игру.

| Опция | Значение |
|---|---|
| `--headless` | без окна и рендера; полезно для CI |
| `--frames N` | остановиться после N шагов/кадров |
| `--verbose` | выводить FPS и статистику |
| `--asset-root DIR` | искать ассеты в DIR, а не рядом со скриптом |

Примеры:

```bash
aethryn run examples/hello_world.ae
aethryn run examples/physics_playground.ae --verbose
aethryn run tests/smoke.ae --headless --frames 150
aethryn run examples/assets_demo.ae --asset-root examples
```

В headless-режиме по умолчанию выполняется 300 шагов, если не указан `--frames` и скрипт не вызвал `quit()`.

Код возврата:

- `0` — успешно, ошибок скрипта не было;
- `1` — ошибка парсинга, загрузки, рендера или runtime-ошибки в обработчиках.

---

## `aethryn check`

```bash
aethryn check <game.ae>
```

Проверяет без открытия окна:

- лексику и синтаксис;
- глобальные declaration;
- пользовательские компоненты;
- `config`;
- загрузку первой сцены;
- типы встроенных компонентов и полей.

Выводит статистику:

```text
[aethryn] OK: examples/hello_world.ae
  scenes:      1
  prefabs:     0
  components:  0 custom
  functions:   0
  handlers:    2
  entities:    3 in first scene
```

Не выполняет `on start` и не запускает физику.

---

## `aethryn build`

```bash
aethryn build <game.ae> [-o <app>] [--copy-assets] [--obfuscate]
```

Собирает standalone-приложение:

- копирует исполняемый файл движка;
- встраивает исходник `.ae` в конец файла;
- при `--copy-assets` копирует `<script_dir>/assets` рядом с результатом;
- на Linux выставляет права на исполнение;
- при `--obfuscate` минифицирует скрипт и шифрует встроенный payload.

Пример:

```bash
aethryn build examples/assets_demo.ae -o dist/assets_demo --copy-assets
./dist/assets_demo
```

С обфускацией:

```bash
aethryn build games/fps/game.ae -o dist/breach --copy-assets --obfuscate
```

По умолчанию имя результата — имя скрипта без расширения (на Windows с `.exe`).

Ограничения:

- ассеты не встраиваются в бинарник;
- без `--obfuscate` исходный код игры можно извлечь из файла;
- с `--obfuscate` код минифицируется и шифруется, но это не криптографическая
  защита: ключ находится в бинарнике, и мотивированный исследователь может
  восстановить логику;
- размер приложения включает весь движок;
- на Windows рядом с `.exe` нужна `SDL2.dll` (и при необходимости другие runtime-DLL).

---

## `aethryn obfuscate`

```bash
aethryn obfuscate <game.ae> [-o <output.ae>]
```

Создаёт минифицированную версию скрипта:

- удаляет комментарии и лишние пробелы;
- сохраняет строковые литералы;
- проверяет исходник и результат парсером.

Пример:

```bash
aethryn obfuscate games/fps/game.ae -o build/game.obfuscated.ae
aethryn run build/game.obfuscated.ae
```

Для standalone-сборки используйте `aethryn build ... --obfuscate`: тогда
минифицированный скрипт ещё и шифруется внутри исполняемого файла.

Минус обфускации: после минификации все ошибки указывают на одну строку.
Отлаживайте обычную версию скрипта, а обфусцируйте только релиз.

## `aethryn import`

```bash
aethryn import <file|dir> [-o <output-dir>]
```

Импортирует ресурсы:

- `.obj` → `.aemesh`;
- изображения и аудио копируются;
- создаётся `aethryn.manifest`.

Если на вход подан один `.obj`, а выход заканчивается на `.aemesh`, выполняется прямая конвертация:

```bash
aethryn import examples/assets/pyramid.obj -o build/pyramid.aemesh
```

Импорт каталога:

```bash
aethryn import examples/assets -o examples/assets/imported
```

По умолчанию результат пишется в `./assets_imported`.

---

## `aethryn new`

```bash
aethryn new <project-dir>
```

Создаёт стартовый проект:

```text
my_game/
├── main.ae
├── README.md
├── assets/
└── .vscode/tasks.json
```

Если каталог существует и не пуст — команда откажется перезаписывать файлы.

---

## `aethryn help` / `--version`

```bash
aethryn help
aethryn --version
```

---

## Как запускается standalone-игра

Собранный файл — это копия `aethryn` с дописанным скриптом и footer-структурой `AETHBIN1`.

При старте:

1. `main` читает собственный исполняемый файл.
2. Если найден корректный footer — извлекает скрипт.
3. Запускает игру с ассетами относительно каталога приложения.
4. Иначе выполняет обычную CLI-команду.

Можно запускать с теми же флагами:

```bash
./dist/assets_demo --headless --frames 60 --verbose
```

---

## Пути и ассеты

При `aethryn run path/to/game.ae`:

```aethryn
Mesh { asset: "assets/pyramid.obj" }
```

ищется в `path/to/assets/pyramid.obj`.

У standalone-приложения — в `<каталог приложения>/assets/pyramid.obj`.

Флаг `--asset-root` у `run` позволяет переопределить корень.
