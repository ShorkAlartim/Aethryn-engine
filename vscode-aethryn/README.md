# AETHRYN для VS Code

Расширение добавляет поддержку языка `.ae`:

- подсветка синтаксиса (сцены, компоненты, события, модули, builtins);
- сниппеты для сцен, сущностей, префабов, компонентов, событий и WASD-управления;
- команды:
  - **AETHRYN: Запустить игру** (`aethryn.run`);
  - **AETHRYN: Проверить скрипт** (`aethryn.check`);
  - **AETHRYN: Собрать standalone-приложение** (`aethryn.build`);
- задачи `Aethryn: run` и `Aethryn: check` в списке задач.

## Установка

### Вариант 1. Запуск из исходников (для разработки расширения)

```bash
cd vscode-aethryn
code .
```

Нажмите `F5` — откроется окно Extension Development Host. В нём откройте папку с `.ae`-файлом.

### Вариант 2. Упаковать в `.vsix`

Нужен Node.js:

```bash
cd vscode-aethryn
npx @vscode/vsce package
code --install-extension aethryn-0.1.0.vsix
```

### Вариант 3. Скопировать вручную

Скопируйте папку `vscode-aethryn` в каталог расширений VS Code под именем `aethryn-0.1.0`:

- Linux/macOS: `~/.vscode/extensions/aethryn-0.1.0`;
- Windows: `%USERPROFILE%\.vscode\extensions\aethryn-0.1.0`.

Перезапустите VS Code.

## Настройка

Расширение вызывает исполняемый файл `aethryn`. Если он не в `PATH`, укажите путь в настройках:

```json
{
  "aethryn.executable": "/home/user/Aethryn/build/aethryn"
}
```

Дополнительные аргументы для запуска:

```json
{
  "aethryn.extraRunArgs": ["--verbose"]
}
```

## Команды

- `Ctrl+Shift+P` → **AETHRYN: Запустить игру**;
- кнопка ▶ в заголовке `.ae`-файла;
- `Ctrl+Shift+B` → задача **Aethryn: run** (если она есть в проекте).

Для сборки команда спросит путь к результату и добавит `--copy-assets`.

## Задачи в проекте

`aethryn new` создаёт `.vscode/tasks.json`:

```json
{
  "label": "Aethryn: Run",
  "type": "shell",
  "command": "aethryn",
  "args": ["run", "${workspaceFolder}/main.ae"]
}
```

Если `aethryn` не в `PATH`, замените `command` на полный путь.

## Отладка

Пошагового отладчика DSL пока нет. Используйте:

- `print(...)` в коде;
- `aethryn check`;
- задачу с `--headless --frames N`;
- вывод runtime-ошибок с номерами строк.
