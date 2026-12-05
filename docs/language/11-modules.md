# Модули

[← Назад: глобальные команды](10-builtins.md) · [Оглавление](README.md) · [Далее: методы →](12-methods.md)

Модуль — это именованный набор команд и свойств. Обращение через точку:

```aethryn
input.key("W")
camera.look_at(vec3(0, 1, 0))
time.elapsed
```

Доступные модули: `input`, `camera`, `time`, `world`, `physics`, `hud`, `math`, `nav`, `save`, `net`, `menu`, `engine`.

---

## `input`

### Клавиши

```aethryn
input.key("W")        // зажата
input.pressed("Space") // только что нажата
input.released("Space") // только что отпущена
```

```aethryn
on update(dt) {
    if input.key("W") {
        move_forward()
    }
    if input.pressed("Space") {
        jump()
    }
}
```

### Мышь

```aethryn
input.mouse_down("Left")     // зажата
input.mouse_pressed("Right") // только что нажата
```

Кнопки: `Left`, `Right`, `Middle`.

```aethryn
let dx = input.mouse_dx()
let dy = input.mouse_dy()
let x = input.mouse_x()
let y = input.mouse_y()
```

Свойства:

```aethryn
input.mouse_x
input.mouse_y
input.mouse_dx
input.mouse_dy
```

### Захват мыши

```aethryn
input.mouse_capture(true)   // relative mode, курсор скрыт
input.mouse_capture(false)  // обычный курсор
```

Нужно для FPS. После захвата `mouse_dx`/`mouse_dy` — смещение, а не абсолютная позиция.

```aethryn
on start {
    input.mouse_capture(true)
}

on key("Escape") {
    input.mouse_capture(false)
}
```

### Имена клавиш

```text
A..Z, 0..9
Space, Escape, Enter, Tab, Backspace
Shift, RightShift, Ctrl, RightCtrl, Alt, RightAlt
Left, Right, Up, Down, ArrowLeft, ...
F1..F12
Comma, Period, Slash, Backslash, Minus, Equals, Grave
Home, End, PageUp, PageDown, Delete, Insert
```

Регистр в `on key(...)` не важен, в `input.key(...)` имя тоже приводится к верхнему регистру.

---

## `camera`

```aethryn
camera.look_at(point)
camera.move_to(point)
camera.set_position(point)   // синоним move_to
camera.move(offset)
camera.set_fov(70)

camera.orbit(center, angleDegrees, radius, height)

camera.position()
camera.target()
camera.fov()
```

Свойства:

```aethryn
camera.position
camera.target
camera.look_at
camera.fov
```

Пример орбитальной камеры:

```aethryn
on update(dt) {
    camera.orbit(vec3(0, 1.5, 0), time.elapsed * 20.0, 14.0, 6.0)
}
```

Пример FPS-камеры:

```aethryn
let eye = player.get("Transform").position + vec3(0, 1.5, 0)
camera.move_to(eye)
camera.look_at(eye + forward)
```

---

## `time`

```aethryn
time.now()       // секунды с запуска
time.elapsed()   // то же
time.delta()     // длительность последнего шага
time.frame()     // номер кадра
```

Свойства:

```aethryn
time.elapsed
time.delta
time.frame
```

```aethryn
on update(dt) {
    print("elapsed = ", time.elapsed, " frame = ", time.frame)
}
```

---

## `world`

```aethryn
world.find("Player")
world.find_all("Enemy")
world.spawn("Bullet")
world.despawn(entity)
world.count("Enemy")
world.clear()
world.load_scene("Arena")
```

`world.count` — количество живых сущностей с именем.

`world.clear()` удаляет все сущности, но не загружает сцену и не сбрасывает камеру/свет.

---

## `physics`

```aethryn
physics.gravity        // свойство vec3
physics.gravity()      // метод
physics.set_gravity(vec3(0, -9.81, 0))
```

### Рейкаст

```aethryn
let hit = physics.raycast(
    origin,          // vec3
    direction,       // vec3
    maxDistance,     // number
    ignoreEntity     // entity, необязательно
)
```

Результат:

```aethryn
{
    hit: true/false,
    entity: entity или nil,
    point: vec3,
    normal: vec3,
    distance: number
}
```

```aethryn
on update(dt) {
    let hit = physics.raycast(camera.position, forward, 100.0, player)
    if hit.hit {
        print("hit ", hit.entity.name, " at ", hit.point)
    }
}
```

Луч тестируется против сфер и AABB. Поворот коллайдеров не учитывается.

---

## `hud`

```aethryn
hud.show(true)
hud.crosshair(true)

hud.health(current, max)
hud.ammo(magazine, reserve)
hud.score(value)
hud.wave(value)
hud.message(text)
hud.hitmarker(seconds)
```

```aethryn
on update(dt) {
    hud.health(health, 100)
    hud.ammo(ammo, reserve)
    hud.score(score)
    hud.wave(wave)
    hud.message(message)
    hud.hitmarker(hitMarker)
}
```

HUD:

- рисуется поверх 3D;
- шрифт 5×7, только латиница/цифры/базовые символы;
- `hud.message("")` убирает сообщение.

`hud.hitmarker(0.18)` рисует красные штрихи, пока значение > 0. Игра сама уменьшает таймер.

---

## `math`

```aethryn
math.sin(x)
math.cos(x)
math.sqrt(x)
math.lerp(a, b, t)
math.normalize(v)
math.random(10)
```

Полный список совпадает с математическими builtins из [10-builtins.md](10-builtins.md).

---

## `nav`

Навигационная сетка и A*.

```aethryn
nav.build(origin, size, cellSize, agentRadius, maxJumpHeight)
nav.path(from, to)
nav.ready()
nav.cell_size()
nav.blocked(point)
nav.jumpable(point)
nav.clear()
```

```aethryn
on start {
    nav.build(vec3(-22, 0, -22), vec3(44, 0, 44), 1.0, 0.45, 1.35)
}

on update(dt) {
    let path = nav.path(enemyPos, playerPos)
    for point in path {
        print(point.pos, point.jump)
    }
}
```

`nav.path` возвращает массив объектов:

```aethryn
{
    pos: vec3,
    jump: true/false
}
```

Правила построения:

- в сетку попадают только статические коллайдеры (`Rigidbody` отсутствует или `type: "static"`);
- динамические тела и триггеры игнорируются;
- препятствия раздуваются на `agentRadius`;
- низкие препятствия (ниже `maxJumpHeight`) помечаются как jump-клетки;
- A* ищет путь по 8 направлениям, диагонали не срезают углы;
- jump-клетки имеют небольшой дополнительный вес.

`nav.blocked(point)` и `nav.jumpable(point)` помогают отлаживать сетку.

## `net`

```aethryn
net.host(port)
net.join(ip, port)
net.connected()
net.role()       // "host", "client" или ""
net.peer()
net.send(text)
net.poll()
net.close()
```

UDP-транспорт 1 на 1: клиент отправляет `HELLO`, хост отвечает `WELCOME`.
`net.poll()` возвращает следующее игровое сообщение или пустую строку.

## `menu`

```aethryn
menu.open("127.0.0.1", 7777)
menu.close()
menu.visible()
menu.server()
menu.port()
menu.set_server(text)
menu.set_port(port)
menu.status(text)
menu.connect_requested()
menu.resume_requested()
menu.clear_actions()
```

Меню рисует движок; ввод IP и порта, выбор полей и кнопок `CONNECT`/`RESUME`
обрабатываются мышью и клавиатурой.

## `save`

Сохранение значений в JSON-файлы.

```aethryn
save.write("slot", "key", value)
save.read("slot", "key", fallback)
save.has("slot", "key")
save.exists("slot")
save.erase("slot", "key")
save.clear("slot")
save.path("slot")
```

```aethryn
save.write("breach", "score", score)
save.write("breach", "player_pos", player.get("Transform").position)

let score = save.read("breach", "score", 0)
let pos = save.read("breach", "player_pos", vec3(0, 0, 0))
```

- файлы лежат в `.aethryn_saves` рядом со скриптом или приложением;
- слот: буквы, цифры, `_`, `-`, до 64 символов;
- сохраняются `nil`, `bool`, `number`, `string`, `vec3`, `color`, массивы и объекты;
- `entity`/`component` сохранять нельзя.

## `engine`

```aethryn
engine.quit()
```

Синоним `quit()`.

---

## Свойства и методы: как отличить

- `time.elapsed` — свойство, читается без `()`.
- `time.elapsed()` — метод, вызывается с `()`.
- Оба варианта могут поддерживаться (например, `camera.position` и `camera.position()`).

Если сомневаетесь — смотрите [шпаргалку](16-cheatsheet.md) или [API](../api.md).

## Ошибки

```aethryn
input.key(42)        // expects a string
camera.set_fov("60") // expects a number
hud.health()         // expects more arguments
```

Модуль не является объектом: `let x = input` не сработает.

[← Назад: глобальные команды](10-builtins.md) · [Оглавление](README.md) · [Далее: методы →](12-methods.md)
