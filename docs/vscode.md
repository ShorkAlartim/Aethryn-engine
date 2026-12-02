# AETHRYN в VS Code

Игры AETHRYN программируются и запускаются из VS Code. Расширение находится в `vscode-aethryn/`.

## Что даёт расширение

- Язык `aethryn` для файлов `.ae`.
- Подсветку:
  - ключевых слов (`scene`, `entity`, `prefab`, `component`, `on`, `fn`, ...);
  - встроенных компонентов (`Transform`, `Rigidbody`, `Collider`, `Mesh`, `Camera`, `DirectionalLight`);
  - модулей (`input`, `camera`, `time`, `world`, `physics`, `math`, `engine`);
  - имён событий (`on update`, `on collision`, ...);
  - строк, чисел, комментариев, операторов.
- Сниппеты:
  - `scene`, `entity`, `prefab`, `component`, `config`;
  - `onstart`, `onupdate`, `onkey`, `oncollision`, `ontrigger`;
  - `fn`, `wasd`, `spawn`.
- Команды:
  - **AETHRYN: Запустить игру**;
  - **AETHRYN: Проверить скрипт**;
  - **AETHRYN: Собрать standalone-приложение**.
- Задачи `Aethryn: run` и `Aethryn: check`.

## Установка

### Способ 1: Extension Development Host

Самый быстрый способ без сборки `.vsix`:

```bash
cd vscode-aethryn
code .
```

В открывшемся VS Code нажмите `F5`. Запустится новое окно Extension Development Host. Откройте в нём папку `Aethryn` или свой проект.

### Способ 2: упаковать в `.vsix`

```bash
cd vscode-aethryn
npx @vscode/vsce package
code --install-extension aethryn-0.1.0.vsix
```

### Способ 3: скопировать локально (Linux/macOS)

```bash
./scripts/install-extension.sh
```

Скрипт копирует расширение в `~/.vscode/extensions/aethryn.aethryn-0.1.0`. Затем выполните **Developer: Reload Window**.

Вручную: скопируйте папку `vscode-aethryn` в `~/.vscode/extensions/aethryn-0.1.0` (Linux/macOS) или `%USERPROFILE%\.vscode\extensions\aethryn-0.1.0` (Windows) и перезапустите VS Code.

> Если расширение уже было установлено раньше и вы обновили папку `vscode-aethryn/`, скопируйте новые файлы в каталог установленного расширения или переустановите `.vsix`, затем выполните **Developer: Reload Window**.

## Настройка пути к движку

Расширение ищет исполняемый файл так:

1. `aethryn.executable` из настроек (если задан);
2. `<workspaceFolder>/build/aethryn` (Linux/macOS);
3. `<workspaceFolder>/build/Release/aethryn.exe`, `build/Debug/...`, `build/aethryn.exe` (Windows);
4. `aethryn` из `PATH`.

В этом репозитории `.vscode/settings.json` уже содержит:

```json
{
  "aethryn.executable": "${workspaceFolder}/build/aethryn"
}
```

Переменная `${workspaceFolder}` раскрывается расширением.

Самый надёжный вариант — поставить симлинк в `PATH`:

```bash
./scripts/install-local.sh
aethryn --version
```

Если движок лежит в другом месте:

```json
{
  "aethryn.executable": "/home/user/Aethryn/build/aethryn",
  "aethryn.extraRunArgs": ["--verbose"]
}
```

На Windows:

```json
{
  "aethryn.executable": "C:/Aethryn/build/Release/aethryn.exe"
}
```

Проекты, созданные через `aethryn new`, получают `.vscode/settings.json` с абсолютным путём к движку, поэтому их задачи работают и без `PATH`.

## Запуск

1. Откройте `.ae`-файл.
2. Нажмите `Ctrl+Shift+P`.
3. Введите **AETHRYN: Запустить игру**.

Или нажмите ▶ в правом верхнем углу редактора (кнопка появляется для `.ae`).

Игра открывается в **отдельном окне**. VS Code остаётся редактором; встроенного игрового вьюпорта нет.

Проверка без окна:

- **AETHRYN: Проверить скрипт**;
- или в терминале `aethryn check game.ae`;
- или `aethryn run game.ae --headless --frames 120`.

## Сборка

**AETHRYN: Собрать standalone-приложение**:

1. Спросит путь к результату (по умолчанию `<папка игры>/build/<имя>`).
2. Выполнит `aethryn build <file> -o <output> --copy-assets`.
3. Рядом с результатом появится `assets/`.

Готовый файл запускается как обычное приложение и не требует VS Code.

## Задачи

В проекте, созданном через `aethryn new`, есть `.vscode/tasks.json`:

```json
{
  "version": "2.0.0",
  "tasks": [
    {
      "label": "Aethryn: Run",
      "type": "shell",
      "command": "aethryn",
      "args": ["run", "${workspaceFolder}/main.ae"],
      "group": "build",
      "problemMatcher": []
    }
  ]
}
```

Запуск: `Ctrl+Shift+B`.

Если `aethryn` не в `PATH`, замените `"command": "aethryn"` на полный путь.

Также расширение регистрирует тип задач `aethryn`:

```json
{
  "label": "Aethryn: custom run",
  "type": "aethryn",
  "command": "run",
  "file": "${workspaceFolder}/main.ae"
}
```

## Рекомендуемые настройки

В корне репозитория есть `.vscode/settings.json`, который связывает `*.ae` с языком `aethryn`:

```json
{
  "files.associations": {
    "*.ae": "aethryn"
  }
}
```

## Если пишет `aethryn: command not found`

Причина — движок не в `PATH` или в `~/.local/bin` остался старый сломанный симлинк.

```bash
./scripts/install-local.sh
hash -r
aethryn --version
```

После этого перезапустите терминал VS Code (или саму IDE) и нажмите ▶ ещё раз. Если вы уже установили расширение из папки, переустановите/обновите его, чтобы подхватить автоопределение `build/aethryn`.

## Отладка

Пошагового отладчика DSL пока нет. Практический workflow:

1. `print(...)` в подозрительных местах.
2. `aethryn check` — синтаксис и загрузка сцены.
3. `aethryn run game.ae --headless --frames 60 --verbose` — воспроизводимый прогон.
4. `assert(...)` в тестовых сценариях.
5. Смотрите runtime-ошибки с номерами строк в терминале VS Code.

Если нужен отладчик C++-части движка, используйте `gdb`/`lldb` или конфигурацию `cppdbg` VS Code для `build/aethryn`.
