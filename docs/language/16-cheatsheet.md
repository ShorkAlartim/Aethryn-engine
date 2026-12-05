# Шпаргалка

[← Назад: рецепты](15-cookbook.md) · [Оглавление](README.md)

## Файл

```aethryn
app "Name"
config { width: 1280, height: 720 }
component Health { hp: 100, max: 100 }
prefab Enemy { /* components */ }
scene Main { /* camera, light, entities */ }
fn name(a, b) { return a + b }
on start { }
on update(dt) { }
on key("Space") { }
on collision(a, b) { }
on trigger(a, b) { }
on event("name", arg) { }
let CONST = 1
var value = 0
```

## Переменные

```aethryn
let x = 1        // константа
var y = 2        // изменяемая
const Z = 3      // константа
y += 1
```

## Типы

```aethryn
nil
true / false
42 / 3.14
"text"
vec3(1, 2, 3)
rgb(1, 0.5, 0.2)
rgba(1, 0.5, 0.2, 0.8)
[1, 2, 3]
{ hp: 100, name: "hero" }
find("Player")        // entity / nil
player.get("Health")  // component / nil
```

## Управление

```aethryn
if cond { } else if cond { } else { }
while cond { }
for i in 0..4 { }     // включительно
for i in 0..<4 { }    // не включая
for item in array { }
break
continue
return value
```

## Операторы

```aethryn
+ - * / %
== != < <= > >=
and or not
&& || !
..
..<
+= -= *= /= %=
```

## Компоненты

```aethryn
Transform { position: vec3(0,0,0), rotation: vec3(0,0,0), scale: vec3(1,1,1) }
Rigidbody { type: "dynamic", mass: 1.0, velocity: vec3(0,0,0), gravity: true }
Collider { shape: "box", size: vec3(1,1,1), radius: 0.5, direction: "north", friction: -1.0, side_friction: 0.0, trigger: false }
Mesh { primitive: "cube", asset: "", texture: "", color: rgb(1,1,1), visible: true }
Model { path: "assets/model.obj", texture: "assets/model.png", color: rgb(1,1,1), visible: true }
```

Примитивы: `cube`, `sphere`, `plane`, `cylinder`.

## Сущности

```aethryn
find("Name")
find_all("Name")
spawn("Prefab")
despawn(entity)
entity.get("Component")
entity.has("Component")
entity.add("Component")
entity.remove("Component")
entity.destroy()
entity.name
entity.id
entity.alive
```

## События

```aethryn
on start { }
on update(dt) { }
on key("Space") { }
on collision(a, b) { }
on trigger(a, b) { }
on event("custom", arg) { }
on quit { }
```

## Глобальные функции

```aethryn
print(...)
assert(cond, "message")
type_of(value)
str(value)

vec3(x, y, z)
rgb(r, g, b)
rgba(r, g, b, a)

find(name)
find_all(name)
spawn(prefab)
despawn(entity)
load_scene(name)
quit()
emit(name, ...args)
random()
random(max)
random(min, max)

sin cos tan sqrt abs floor ceil round sign
pow atan2 min max lerp clamp
radians degrees
length normalize dot cross distance
```

## Модули

```aethryn
input.key("W")
input.pressed("Space")
input.released("Space")
input.mouse_down("Left")
input.mouse_pressed("Right")
input.mouse_x() / input.mouse_y()
input.mouse_dx() / input.mouse_dy()
input.mouse_capture(true)

camera.look_at(point)
camera.move_to(point)
camera.move(offset)
camera.set_fov(70)
camera.orbit(center, angle, radius, height)
camera.position() / camera.target() / camera.fov()

time.now() / time.elapsed()
time.delta()
time.frame()
time.elapsed / time.delta / time.frame

world.find("Player")
world.find_all("Enemy")
world.spawn("Bullet")
world.despawn(entity)
world.count("Enemy")
world.clear()
world.load_scene("Arena")

physics.gravity
physics.gravity()
physics.set_gravity(vec3(0, -9.81, 0))
physics.raycast(origin, direction, maxDistance, ignoreEntity)

hud.show(true)
hud.crosshair(true)
hud.health(100, 100)
hud.ammo(30, 120)
hud.score(0)
hud.wave(1)
hud.message("TEXT")
hud.hitmarker(0.18)

nav.build(origin, size, cellSize, agentRadius, maxJumpHeight)
nav.path(from, to)
nav.ready()
nav.blocked(point)
nav.jumpable(point)

menu.open("127.0.0.1", 7777)     // меню сервера
menu.connect_requested()
net.host(port)                   // UDP-хост
net.join("127.0.0.1", port)      // UDP-клиент
net.poll()                       // сообщение или ""
net.send("state")
save.write("slot", "key", value)
save.read("slot", "key", fallback)
save.has("slot", "key")
save.exists("slot")
save.clear("slot")

engine.quit()
```

## Методы компонентов

```aethryn
// Transform
t.translate(v)
t.rotate(v)
t.look_at(point)
t.position()
t.rotation()

// Rigidbody
rb.apply_impulse(v)
rb.apply_force(v)
rb.set_velocity(v)
rb.velocity()
rb.stop()

// Mesh
mesh.set_color(color)

// Collider
col.shape()
```

## Config

```aethryn
config {
    width: 1280
    height: 720
    title: "Game"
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

## CLI

```bash
aethryn run game.ae
aethryn run game.ae --headless --frames 120
aethryn run game.ae --verbose
aethryn check game.ae
aethryn build game.ae -o dist/game --copy-assets
aethryn import assets -o assets/imported
aethryn new my_game
aethryn --version
```

## Ошибки

```text
undefined variable 'x'
cannot assign to constant 'x'
unknown component type 'X'
component 'X' has no field 'y'
entity no longer exists
array index out of range
division by zero
execution limit exceeded
maximum function call depth exceeded
```

## Чего нет

- `switch`, `?:`, `++`, `--`, `do...while`;
- классов, наследования, замыканий;
- `null` (есть `nil`);
- `push`/`pop` у массивов;
- строковой интерполяции;
- вращательной физики;
- текстур/теней/звука/анимаций.

## Полезное

- [Оглавление](README.md)
- [Пошаговый гайд](../tutorial.md)
- [API](../api.md)
- [Рецепты](15-cookbook.md)
- [FPS-игра](../../games/fps/README.md)

[← Назад: рецепты](15-cookbook.md) · [Оглавление](README.md)
