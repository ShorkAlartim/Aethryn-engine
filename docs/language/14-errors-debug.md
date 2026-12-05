# Ошибки, лимиты и отладка

[← Назад: app и config](13-config-app.md) · [Оглавление](README.md) · [Далее: рецепты →](15-cookbook.md)

## Ошибки парсинга

Выводятся с файлом, строкой, колонкой и фрагментом кода:

```text
game.ae:12:5: error: expected an expression, got '}'
    12 |     Transform { position: }
       |                           ^
```

Что делать:

- посмотреть на строку;
- проверить скобки `{}`, `[]`, `()`;
- проверить запятые в массивах/вызовах;
- проверить, что после `=` есть выражение;
- проверить, что компонент написан как `Name { ... }`.

## Runtime-ошибки

Возникают во время выполнения:

```text
[aethryn] runtime error at line 42: undefined variable 'plyer'
```

Ошибки в обработчиках не роняют приложение, но:

- печатаются в stderr;
- увеличивают счётчик ошибок;
- `aethryn run` вернёт код `1`;
- headless-прогон покажет `N script error(s)`.

## Частые сообщения

| Сообщение | Причина |
|---|---|
| `undefined variable 'x'` | переменная не объявлена |
| `cannot assign to constant 'x'` | изменение `let`/`const` |
| `unknown component type 'X'` | опечатка в компоненте или он не объявлен |
| `component 'X' has no field 'y'` | опечатка в поле |
| `entity no longer exists` | сущность уничтожена/сцена перезагружена |
| `unknown prefab 'X'` | `spawn` с несуществующим префабом |
| `array index out of range` | индекс массива |
| `division by zero` | деление на ноль |
| `unknown key 'X'` | неверное имя клавиши |
| `execution limit exceeded` | бесконечный цикл |
| `maximum function call depth exceeded` | глубокая рекурсия |
| `assertion failed: ...` | сработал `assert` |

## Лимиты

| Лимит | Значение |
|---|---|
| Шагов на обработчик | ~5 000 000 |
| Глубина рекурсии | 256 |
| Размер диапазона | 100 000 |
| Размер окна | 320…7680 × 240…4320 |

Лимиты защищают от случайных зависаний. Если нужно больше — уменьшите работу за кадр или вынесите часть в C++.

## `print`

```aethryn
print("hp =", health, "ammo =", ammo)
```

Печатает значения через пробел. Удобно для быстрой отладки.

## `assert`

```aethryn
assert(ammo >= 0, "ammo must not be negative")
assert(find("Player") != nil, "Player must exist")
```

В production-игре `assert` лучше использовать в тестовых сценах, а не в каждом кадре.

## `type_of`

```aethryn
print(type_of(value))
```

Помогает понять, почему операция не работает:

```aethryn
print(type_of(player))    // entity
print(type_of(player.get("Health"))) // component / nil
```

## `aethryn check`

```bash
aethryn check game.ae
```

Проверяет:

- синтаксис;
- глобальные declaration;
- пользовательские компоненты;
- `config`;
- загрузку первой сцены;
- типы встроенных компонентов и полей.

Не запускает `on start` и физику.

## Headless-прогон

```bash
aethryn run game.ae --headless --frames 120
```

Полезно, чтобы поймать runtime-ошибки без окна.

```bash
aethryn run game.ae --headless --frames 600 --verbose
```

`--frames` ограничивает число шагов. Если не указать, headless выполнит 300 шагов.

## Отладка игрового цикла

```aethryn
on update(dt) {
    if time.frame % 60 == 0 {
        print("frame =", time.frame, " hp =", health, " enemies =", find_all("Enemy").length)
    }
}
```

## Частые причины «ничего не работает»

### Игра на паузе

Проверьте глобальную `paused` и обработчик клика.

### Камера смотрит не туда

```aethryn
print(camera.position, camera.target)
```

### Объект не виден

- есть ли `Mesh`?
- `visible: true`?
- не равен ли `scale` нулю?
- не находится ли объект за камерой?
- не перекрыт ли он стеной?

### Игрок проваливается

- есть ли `Collider`?
- правильный ли `size`/`radius` с учётом `scale`?
- не слишком ли большой `dt`? В игре он фиксирован.

### Враг не двигается

- есть ли `Rigidbody type: "dynamic"`?
- не `static` ли он?
- не равен ли `speed` нулю?
- не заблокирован ли путь? (смотрите [рецепты ИИ](15-cookbook.md))

### Не находится сущность

```aethryn
print(find("Enemy"))   // nil?
```

Проверьте имя и что сцена действительно создала объект.

## Где искать дальше

- [API](../api.md) — сигнатуры и таблицы.
- [Рецепты](15-cookbook.md) — готовые решения.
- [Шпаргалка](16-cheatsheet.md) — коротко.
- [FAQ](../faq.md) — ограничения движка.

[← Назад: app и config](13-config-app.md) · [Оглавление](README.md) · [Далее: рецепты →](15-cookbook.md)
