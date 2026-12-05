# События

[← Назад: компоненты](08-components.md) · [Оглавление](README.md) · [Далее: глобальные команды →](10-builtins.md)

Обработчики объявляются через `on` и вызываются движком.

```aethryn
on start { }
on update(dt) { }
on key("Space") { }
on collision(a, b) { }
on trigger(a, b) { }
on event("name", arg) { }
on quit { }
```

На одно событие можно объявить несколько обработчиков — вызовутся все.

## `on start`

Один раз после загрузки первой сцены.

```aethryn
on start {
    print("game started")
    hud.show(true)
    hud.crosshair(true)
}
```

`load_scene` **не** вызывает `on start` повторно. Если нужна инициализация после загрузки другой сцены, вызовите функцию вручную.

## `on update(dt)`

Каждый фиксированный шаг — 60 раз в секунду.

```aethryn
on update(dt) {
    print(time.frame)
}
```

`dt` всегда `1/60`. Если параметр не указан, используйте `time.delta`:

```aethryn
on update {
    let dt = time.delta
}
```

### Порядок кадра

1. SDL2-события и ввод.
2. `on key(...)` для только что нажатых клавиш.
3. `on update(dt)`.
4. Шаг физики.
5. `on collision(...)` / `on trigger(...)` для новых пересечений.
6. Рендер.

## `on key("Key")`

Вызывается в момент нажатия клавиши. Фильтр сравнивается без учёта регистра.

```aethryn
on key("Space") {
    print("jump")
}

on key("R") {
    reload()
}

on key("Escape") {
    paused = !paused
}
```

Повторные события удержания игнорируются: обработчик сработает один раз на нажатие.

Имена клавиш:

- `A`…`Z`, `0`…`9`;
- `Space`, `Escape`, `Enter`, `Tab`, `Backspace`;
- `Shift`, `RightShift`, `Ctrl`, `RightCtrl`, `Alt`, `RightAlt`;
- `Left`, `Right`, `Up`, `Down` и `ArrowLeft`/`ArrowRight`/…;
- `F1`…`F12`;
- `Comma`, `Period`, `Slash`, `Backslash`, `Minus`, `Equals`, `Grave`;
- `Home`, `End`, `PageUp`, `PageDown`, `Delete`, `Insert`.

Для удержания используйте `input.key` в `on update`:

```aethryn
on update(dt) {
    if input.key("W") { move_forward() }
}
```

## `on collision(a, b)`

Начало обычного столкновения.

```aethryn
on collision(a, b) {
    print(a.name + " <-> " + b.name)
}
```

- `a` и `b` — сущности;
- событие приходит один раз при входе в контакт;
- пары «static–static» без триггеров пропускаются;
- для триггеров используйте `on trigger`.

## `on trigger(a, b)`

Вход в коллайдер с `trigger: true`.

```aethryn
on trigger(a, b) {
    if a.name == "Zone" or b.name == "Zone" {
        print("zone entered")
    }
}
```

Триггер не расталкивает тела.

## `on event("name", ...)`

Пользовательское событие, вызываемое через `emit`.

```aethryn
on event("player_died", player) {
    print("dead: " + player.name)
}

on update(dt) {
    if health <= 0 {
        emit("player_died", player)
    }
}
```

`emit` вызывается синхронно: обработчик выполнится прямо внутри текущего места программы.

```aethryn
emit("wave_cleared", wave, bonus)
```

```aethryn
on event("wave_cleared", waveNumber, bonus) {
    print("wave " + waveNumber + " cleared, +" + bonus)
}
```

Можно использовать короткую форму:

```aethryn
on wave_cleared(waveNumber, bonus) {
    // эквивалентно on event("wave_cleared", ...)
}
```

## `on quit`

Перед закрытием окна.

```aethryn
on quit {
    print("bye")
}
```

В headless-режиме это событие не отправляется.

## Параметры обработчиков

```aethryn
on update(dt) { }          // dt
on collision(a, b) { }     // две сущности
on trigger(a, b) { }       // две сущности
on key("Space") { }        // без параметров
on event("x", a, b) { }    // произвольные значения
```

Если параметров меньше, чем аргументов, лишние игнорируются. Если больше — недостающие будут `nil`.

## Отмена и выход

`return` внутри обработчика просто завершает его.

```aethryn
on update(dt) {
    if paused { return }
    // ...
}
```

`quit()` завершает игру:

```aethryn
on update(dt) {
    if time.elapsed > 60.0 {
        quit()
    }
}
```

## Вложенные события

`emit` можно вызывать внутри обработчика:

```aethryn
on collision(a, b) {
    if a.name == "Player" {
        emit("player_hit", b)
    }
}
```

Ошибки в обработчиках печатаются в stderr и не роняют движок, но `aethryn run` вернёт код `1`, если ошибки были.

[← Назад: компоненты](08-components.md) · [Оглавление](README.md) · [Далее: глобальные команды →](10-builtins.md)
