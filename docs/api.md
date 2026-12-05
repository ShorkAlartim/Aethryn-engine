# API AETHRYN

Здесь собраны встроенные компоненты, функции и модули. Синтаксис языка описан в [разделе о языке](language/README.md).

---

## 1. `config`

Блок `config` задаёт параметры окна и мира. Все поля необязательны.

```aethryn
config {
    width: 1280
    height: 720
    title: "My Game"
    vsync: true
    resizable: true
    escape_quits: false
    always_on_top: false
    show_stats: false
    clear_color: rgb(0.07, 0.09, 0.14)
    ambient: 0.30
    gravity: vec3(0, -9.81, 0)
}
```

| Поле | Тип | По умолчанию | Значение |
|---|---|---|---|
| `width` | number | `1280` | ширина окна, 320…7680 |
| `height` | number | `720` | высота окна, 240…4320 |
| `title` | string | `app "..."` или `Aethryn` | заголовок окна |
| `vsync` | bool | `true` | вертикальная синхронизация |
| `resizable` | bool | `true` | можно ли менять размер окна |
| `escape_quits` | bool | `false` | закрывать игру по Escape |
| `always_on_top` | bool | `false` | держать окно поверх других |
| `show_stats` | bool | `false` | показывать FPS в заголовке |
| `clear_color` | color | тёмно-синий | цвет очистки экрана |
| `ambient` | number | `0.30` | сила ambient-освещения |
| `gravity` | vec3 | `(0, -9.81, 0)` | гравитация мира |

Неизвестный ключ — ошибка загрузки.

---

## 2. Встроенные компоненты

### `Transform`

```aethryn
Transform {
    position: vec3(0, 1, 0)
    rotation: vec3(0, 45, 0)   // градусы, порядок Y * X * Z
    scale: vec3(1, 1, 1)
}
```

| Поле | Тип | По умолчанию |
|---|---|---|
| `position` | vec3 | `(0, 0, 0)` |
| `rotation` | vec3 | `(0, 0, 0)` |
| `scale` | vec3 | `(1, 1, 1)` |

`rotation` используется только рендером. Физика не вращает тела и считает их AABB/сферы осевыми.

Методы:

| Метод | Описание |
|---|---|
| `translate(v)` | `position += v` |
| `rotate(v)` | `rotation += v` (градусы) |
| `look_at(point)` | выставить rotation по направлению на точку |
| `position()` | вернуть vec3 позиции |
| `rotation()` | вернуть vec3 поворота |

### `Rigidbody`

```aethryn
Rigidbody {
    type: "dynamic"   // "static" | "dynamic" | "kinematic"
    mass: 1.0
    velocity: vec3(0, 0, 0)
    gravity: true
    restitution: 0.1
    friction: 0.6
    damping: 0.0
}
```

| Поле | Тип | По умолчанию | Значение |
|---|---|---|---|
| `type` | string | `"static"` | `dynamic` интегрируется физикой; `static`/`kinematic` — нет |
| `mass` | number | `1.0` | масса dynamic-тела |
| `velocity` | vec3 | `(0, 0, 0)` | линейная скорость |
| `gravity` | bool | `true` | применять гравитацию |
| `restitution` | number | `0.1` | упругость 0…1 |
| `friction` | number | `0.6` | трение 0…1 |
| `damping` | number | `0.0` | затухание скорости |

`kinematic`-тело не получает гравитацию и импульсы, но участвует в столкновениях как «бесконечная масса». Его можно двигать скриптом через `Transform`.

Методы:

| Метод | Описание |
|---|---|
| `apply_impulse(v)` | `velocity += v / mass` |
| `apply_force(v)` | `velocity += v / mass * dt` |
| `set_velocity(v)` | установить скорость |
| `velocity()` | вернуть vec3 скорости |
| `stop()` | обнулить скорость |

### `Collider`

```aethryn
Collider {
    shape: "box"          // "box" | "sphere" | "slope" | "obb" | "mesh" | "hull"
    size: vec3(1, 1, 1)   // локальный размер box/slope
    radius: 0.5           // локальный радиус sphere
    offset: vec3(0, 0, 0)
    direction: "north"    // для slope: north/south/east/west
    axis_x: vec3(1, 0, 0) // obb: локальные оси
    axis_y: vec3(0, 1, 0)
    axis_z: vec3(0, 0, 1)
    asset: ""             // mesh/hull: путь к .obj (или Model.path)
    friction: -1.0        // -1 = использовать Rigidbody.friction
    side_friction: 0.0    // трение боковых граней
    trigger: false
    enabled: true
}
```

| Поле | Тип | По умолчанию |
|---|---|---|
| `shape` | string | `"box"` |
| `asset` | string | `""` |
| `size` | vec3 | `(1, 1, 1)` |
| `radius` | number | `0.5` |
| `offset` | vec3 | `(0, 0, 0)` |
| `friction` | number | `-1.0` |
| `side_friction` | number | `0.0` |
| `trigger` | bool | `false` |
| `enabled` | bool | `true` |

Размеры умножаются на `Transform.scale`:

- box: половина размера = `abs(size * scale) / 2`;
- sphere: радиус = `radius * max(scale.x, scale.y, scale.z)`.

Трение:

- при боковом контакте (горизонтальная нормаль) используется `side_friction`;
- по умолчанию `side_friction: 0.0` — боковые грани не тормозят;
- сверху/снизу используется `friction` (или `Rigidbody.friction`, если `Collider.friction: -1`);
- стены в FPS имеют `friction: 0.0`.

Триггеры не расталкивают тела, а вызывают `on trigger(a, b)` при входе.

Метод `shape()` возвращает строку формы.

### `Mesh`

```aethryn
Mesh {
    primitive: "cube"   // "cube" | "sphere" | "plane" | "cylinder"
    asset: ""           // путь к .obj или .aemesh
    texture: ""         // путь к PNG/JPG
    color: rgb(0.8, 0.8, 0.9)
    visible: true
}
```

| Поле | Тип | По умолчанию |
|---|---|---|
| `primitive` | string | `"cube"` |
| `asset` | string | `""` |
| `texture` | string | `""` |
| `color` | color | светло-серый |
| `visible` | bool | `true` |

Если `asset` не пустой, используется модель из файла; иначе — `primitive`. Неизвестный primitive превращается в куб, отсутствующий ассет — в куб с предупреждением в консоли.

Метод `set_color(color)`.

`texture` — путь к PNG/JPG относительно каталога скрипта. Цвет `color` умножается
на текстуру, поэтому белый цвет оставляет текстуру без изменений.

### `Model`

Явный визуальный компонент для внешней модели:

```aethryn
Model {
    path: "assets/statue.obj"
    texture: "assets/statue.png"
    color: rgb(1, 1, 1)
    visible: true
}
```

`path` может указывать на `.obj` или `.aemesh`. В отличие от `Mesh`, у `Model`
нет `primitive`; пустой `path` ничего не рисует.

> Нормал-мапы, прозрачность и анимации пока не поддерживаются. Альфа-канал цвета игнорируется.

---

## 3. Пользовательские компоненты

```aethryn
component Health {
    hp: 100
    max: 100
    regen: 1.5
    tags: ["player"]
}

entity Player {
    Transform { position: vec3(0, 1, 0) }
    Health { hp: 75 }
}
```

Поля — обычные значения языка. Значения по умолчанию вычисляются при загрузке. Наследования компонентов нет.

Доступ:

```aethryn
let health = player.get("Health")   // component или nil
if player.has("Health") {
    health.hp -= 10
}
player.remove("Health")
let newHealth = player.add("Health") // component с дефолтами
```

---

## 4. Сущности

`find("Name")` возвращает `entity` или `nil`.
`find_all("Name")` возвращает массив живых сущностей.
`spawn("Prefab")` создаёт сущность из префаба и возвращает `entity`.

Свойства сущности:

| Свойство | Тип | Описание |
|---|---|---|
| `name` | string | имя |
| `id` | number | уникальный числовой id |
| `alive` | bool | жива ли сущность |

Методы:

| Метод | Результат | Описание |
|---|---|---|
| `get("Component")` | component / nil | получить компонент |
| `has("Component")` | bool | есть ли компонент |
| `add("Component")` | component | добавить с дефолтными полями |
| `remove("Component")` | bool | удалить компонент |
| `destroy()` | nil | пометить сущность удалённой |
| `set_name("Name")` | nil | переименовать |

> После `destroy()` сущность удаляется из мира в конце текущего обработчика. `find` и `find_all` больше её не возвращают.

---

## 5. Глобальные функции

### Вывод и отладка

```aethryn
print("hello", 42, vec3(1, 2, 3))
assert(condition, "message")
assert(condition)               // "assertion failed"
let t = type_of(value)          // "number", "vec3", "entity", ...
let s = str(value)              // строковое представление
let parts = split("a b c", " ") // массив строк
let n = to_number("12.5")       // число; 0 при ошибке
```

### Значения

```aethryn
let v = vec3(1, 2, 3)
let v2 = vec3(0)                // (0, 0, 0)
let v3 = vec3(2.5)              // (2.5, 2.5, 2.5)
let c = rgb(1.0, 0.5, 0.2)
let c2 = rgba(1.0, 0.5, 0.2, 0.8)
```

### Поиск и создание

```aethryn
let player = find("Player")
let enemies = find_all("Enemy")
let bullet = spawn("Bullet")
despawn(bullet)
load_scene("Level2")
quit()
emit("player_died", player)
```

- `spawn` требует существующий префаб;
- `load_scene` очищает мир и загружает сцену по имени (повторно `on start` не вызывается);
- `emit` синхронно вызывает обработчики события.

### Случайные числа

```aethryn
let unit = random()             // [0, 1)
let damage = random(5, 15)      // [5, 15)
let chance = random(100)        // [0, 100)
```

### Математика

```aethryn
sin(x) cos(x) tan(x)
sqrt(x) abs(x) floor(x) ceil(x) round(x) sign(x)
pow(a, b) atan2(y, x)
min(a, b) max(a, b)
lerp(a, b, t)     // числа или vec3
clamp(x, min, max)
radians(degrees) degrees(radians)

length(v) normalize(v)
dot(a, b) cross(a, b) distance(a, b)
```

Все математические функции также доступны через модуль `math`:

```aethryn
let d = math.sqrt(16)
let n = math.normalize(vec3(1, 0, 0))
```

---

## 6. Модуль `input`

```aethryn
if input.key("W") { /* клавиша зажата */ }
if input.pressed("Space") { /* только что нажата */ }
if input.released("Space") { /* только что отпущена */ }

if input.mouse_down("Left") { /* кнопка мыши зажата */ }
if input.mouse_pressed("Right") { /* только что нажата */ }

input.mouse_capture(true)   // relative mouse mode, курсор скрыт
input.mouse_capture(false)  // вернуть обычный курсор

let x = input.mouse_x()
let y = input.mouse_y()
let dx = input.mouse_dx()
let dy = input.mouse_dy()
```

Свойства (без вызова):

```aethryn
input.mouse_x
input.mouse_y
input.mouse_dx
input.mouse_dy
```

Имена клавиш:

- буквы `A`…`Z`, цифры `0`…`9`;
- `Space`, `Escape`, `Enter`, `Tab`, `Backspace`;
- `Shift`, `RightShift`, `Ctrl`, `RightCtrl`, `Alt`, `RightAlt`;
- `Left`, `Right`, `Up`, `Down` (стрелки), `ArrowLeft` и т. п.;
- `F1`…`F12`;
- `Comma`, `Period`, `Slash`, `Backslash`, `Minus`, `Equals`, `Grave`;
- `Home`, `End`, `PageUp`, `PageDown`, `Delete`, `Insert`.

Кнопки мыши: `Left`, `Right`, `Middle`.

`input.mouse_capture(true)` включает относительный режим мыши (SDL relative mode):
курсор скрывается, а `mouse_dx`/`mouse_dy` приходят как смещение, а не абсолютная
позиция. Это нужно для шутеров от первого лица. `input.mouse_capture(false)`
возвращает обычный курсор — удобно для паузы.

---

## 7. Модуль `camera`

```aethryn
camera.look_at(vec3(0, 1, 0))
camera.move_to(vec3(0, 5, 10))       // мгновенно
camera.set_position(vec3(0, 5, 10))  // синоним
camera.move(vec3(0, 0, 1))           // прибавить смещение
camera.set_fov(65)

// круговой облёт точки
camera.orbit(center, angleDegrees, radius, height)

let p = camera.position()
let target = camera.target()
let fov = camera.fov()
```

Свойства:

```aethryn
camera.position
camera.target
camera.look_at
camera.fov
```

`camera.orbit` — удобный способ сделать вращающуюся камеру:

```aethryn
on update(dt) {
    camera.orbit(vec3(0, 1.5, 0), time.elapsed * 20.0, 12.0, 5.0)
}
```

---

## 8. Модуль `time`

```aethryn
let now = time.now()       // секунды с запуска
let dt = time.delta()      // длительность последнего фиксированного шага
let frame = time.frame()   // номер кадра

// свойства:
time.elapsed
time.delta
time.frame
```

---

## 9. Модуль `world`

```aethryn
world.find("Player")
world.find_all("Enemy")
world.spawn("Bullet")
world.despawn(entity)
world.count("Enemy")
world.clear()
world.load_scene("Level2")
```

`world.clear()` удаляет все сущности, не загружая сцену заново.

---

## 10. Модуль `physics`

```aethryn
let g = physics.gravity        // свойство vec3
physics.set_gravity(vec3(0, -3.0, 0))

let hit = physics.raycast(
    vec3(0, 5, 0),   // начало
    vec3(0, -1, 0),  // направление
    100.0,           // максимальная дистанция
    player           // [необязательно] игнорируемая сущность
)
```

Результат `raycast` — объект:

```aethryn
{
    hit: true/false,
    entity: entity или nil,
    point: vec3,
    normal: vec3,
    distance: number
}
```

Пример:

```aethryn
on update(dt) {
    if input.pressed("F") {
        let hit = physics.raycast(camera.position, vec3(0, 0, -1), 50)
        if hit.hit {
            print("hit ", hit.entity.name, " at ", hit.point)
        }
    }
}
```

Луч тестируется против сфер и AABB. Поворот коллайдеров не учитывается.

---

## 11. Модуль `hud`

Простой экранный HUD: прицел, полоса здоровья, счёт, волна, патроны и сообщение.
Текст рисуется встроенным шрифтом 5×7 (латиница, цифры и базовые символы).

```aethryn
hud.show(true)                 // включить HUD
hud.crosshair(true)            // прицел в центре
hud.health(73, 100)            // текущее / максимальное здоровье
hud.ammo(17, 90)               // патроны в магазине / запас
hud.score(1250)
hud.wave(3)
hud.message("WAVE 3")          // пустая строка убирает сообщение
hud.hitmarker(0.18)            // красные штрихи попадания
```

`hud.hitmarker(seconds)` рисует маркер, пока значение > 0. Игра сама уменьшает
таймер и передаёт новое значение каждый кадр.

HUD рисуется поверх 3D-сцены отдельным экранным пайплайном и не зависит от камеры.

---

## 12. Модуль `nav`

Навигационная сетка и A*.

```aethryn
nav.build(origin, size, cellSize, agentRadius, maxJumpHeight)
let path = nav.path(from, to)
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
        // point.pos — следующая точка
        // point.jump — нужно ли прыгнуть
    }
}
```

`nav.path` возвращает массив объектов `{ pos: vec3, jump: bool }`.

Сетка строится по статическим коллайдерам:

- стены/ящики/колонны — заблокированные клетки;
- низкие укрытия — jump-клетки;
- динамические тела и триггеры игнорируются;
- препятствия раздуваются на `agentRadius`;
- поиск — 8-направленный A* без срезания углов.

## 13. Модуль `save`

Сохранения — JSON-файлы в каталоге `.aethryn_saves` рядом со скриптом/приложением.

```aethryn
save.write("breach", "score", score)
save.write("breach", "player_pos", player.get("Transform").position)
save.write("breach", "data", { hp: 100, items: [1, 2, 3] })

let score = save.read("breach", "score", 0)
let pos = save.read("breach", "player_pos", vec3(0, 0, 0))
let hasScore = save.has("breach", "score")
let hasSlot = save.exists("breach")

save.erase("breach", "score")
save.clear("breach")
print(save.path("breach"))
```

Поддерживаются значения: `nil`, `bool`, `number`, `string`, `vec3`, `color`,
массивы и объекты. `entity` и `component` сохранять нельзя.

Слот — только буквы, цифры, `_` и `-`, до 64 символов.

## 14. Модуль `engine`

```aethryn
engine.quit()
engine.net_mode()   // "", "host" или "client" (из --host/--join)
engine.net_peer()   // IP для --join
engine.net_port()   // порт (по умолчанию 7777) // то же самое, что quit()
```

---

## 15. Модуль `net`

UDP-транспорт клиент–сервер. Модуль не объект: `let n = net` не сработает.
Сервер может быть отдельным процессом (см. `games/fps/server.py`); клиент
подключается к одному адресу, а сервер рассылает состояние всем игрокам.

```aethryn
net.host(port)            // занять UDP-порт, роль "host"
net.join("127.0.0.1", port) // подключиться к хосту
net.connected()           // bool
net.started()             // bool
net.role()                // "host" | "client" | ""
net.peer()                // IP второй стороны
net.send("S 1 2 3")       // bool
net.poll()                // следующее сообщение или ""
net.error()               // последняя ошибка
net.close()
```

Пример:

```aethryn
if net.host(7777) {
    // ждём клиента
}
let msg = net.poll()
while msg != "" {
    let parts = split(msg, " ")
    msg = net.poll()
}
```

Соединение устанавливается автоматически: клиент периодически отправляет
`HELLO`, сервер отвечает `WELCOME`. Сообщения `HELLO`/`WELCOME` в
`net.poll()` не попадают. Доставка UDP не гарантируется; игровые состояния
нужно отправлять повторно. `net.host()` остаётся для простых 1-на-1 сцен;
игра использует `net.join()` и внешний сервер.

## 16. Модуль `menu`

Встроенное меню подключения, которое рисует движок. Поля и кнопки
обрабатываются мышью, `Tab`, `Enter` и `Backspace`; скрипт только читает
результат.

```aethryn
menu.open("127.0.0.1", 7777)
menu.open()                  // открыть с текущими значениями
menu.close()
menu.visible()
menu.server()                // строка
menu.port()                  // число
menu.set_server("10.0.0.5")
menu.set_port(7777)
menu.status("CONNECTING...")
menu.connect_requested()     // нажата CONNECT
menu.resume_requested()      // нажата RESUME / Escape
menu.clear_actions()
```

Пример обработки в `on update`:

```aethryn
if menu.resume_requested() {
    menu.clear_actions()
    menu.close()
    paused = false
}
if menu.connect_requested() {
    let ip = menu.server()
    let port = menu.port()
    menu.clear_actions()
    menu.close()
    connect_to_server(ip, port)
}
```

## 17. Ограничения значений и ошибки

- Числа — double. При выводе используется точность до 6 знаков.
- `nil` — единственное «пустое» значение. Слова `null` нет.
- Доступ к отсутствующему полю объекта возвращает `nil`; доступ к отсутствующему полю компонента — runtime-ошибка.
- Выход за границы массива — runtime-ошибка.
- Деление на ноль — runtime-ошибка.
- Ошибки в обработчиках печатаются, но не роняют приложение. `aethryn run` вернёт код `1`, если были ошибки.
- `aethryn check` не запускает игру, но загружает сцену и проверяет компоненты.
