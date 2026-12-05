# Язык AETHRYN: оглавление

Это отдельный раздел документации по языку `.ae`. Он разбит по темам, а не свален в один файл.

## С чего начать

1. [Структура программы](01-program-structure.md) — из чего состоит `.ae`-файл.
2. [Значения и типы](02-values-types.md) — числа, строки, `vec3`, массивы, объекты, сущности.
3. [Переменные и области видимости](03-variables-scopes.md) — `let`, `var`, `const`, блоки.
4. [Операторы](04-operators.md) — арифметика, сравнения, логика, приоритеты.
5. [Управление потоком](05-control-flow.md) — `if`, `while`, `for`, `break`, `continue`.
6. [Функции](06-functions.md) — параметры, `return`, рекурсия.

## Мир игры

7. [Сцены и сущности](07-scenes-entities.md) — `scene`, `entity`, камера, свет.
8. [Компоненты](08-components.md) — встроенные и пользовательские.
9. [События](09-events.md) — `on start`, `on update`, `on key`, `on collision`, `on trigger`.

## Команды и API

10. [Глобальные команды](10-builtins.md) — `print`, `find`, `spawn`, математика и т. д.
11. [Модули](11-modules.md) — `input`, `camera`, `time`, `world`, `physics`, `hud`, `math`, `nav`, `save`, `engine`.
12. [Методы сущностей и компонентов](12-methods.md) — `get`, `apply_impulse`, `look_at`, `set_color`.
13. [`app` и `config`](13-config-app.md) — окно, свет, гравитация, HUD-настройки.
14. [Ошибки, лимиты и отладка](14-errors-debug.md).
15. [Рецепты](15-cookbook.md) — готовые куски кода: FPS, стрельба, волны, триггеры.
16. [Шпаргалка](16-cheatsheet.md) — всё самое нужное на одной странице.

## Как читать примеры

```aethryn
// комментарий
let x = 1
print("x = " + x)
```

Файлы имеют расширение `.ae`, кодировку UTF-8. Регистр имён важен: `Player` и `player` — разные имена.

## Быстрый пример

```aethryn
app "Hello"

config {
    width: 1280
    height: 720
    clear_color: rgb(0.07, 0.09, 0.14)
    ambient: 0.3
}

scene Main {
    camera: Camera { position: vec3(0, 4, 9), look_at: vec3(0, 1, 0) }
    light: DirectionalLight { direction: vec3(-0.5, -1, -0.3) }

    entity Box {
        Transform { position: vec3(0, 1, 0) }
        Mesh { primitive: "cube", color: rgb(0.2, 0.8, 1.0) }
    }
}

on start {
    print("Hello, AETHRYN")
}
```

Запуск:

```bash
aethryn run game.ae
```

Проверка без окна:

```bash
aethryn check game.ae
aethryn run game.ae --headless --frames 60
```

## Связанные разделы

- [Пошаговый гайд](../tutorial.md) — от установки до FPS.
- [API-справочник](../api.md) — компоненты и модули в таблицах.
- [Архитектура](../engine.md) — как язык исполняется внутри.
- [CLI](../cli.md) — команды `run`, `check`, `build`, `import`, `new`.
