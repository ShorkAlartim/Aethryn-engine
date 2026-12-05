# AETHRYN с нуля: пошаговый гайд

Это большой урок-путь: от установки движка до собственного 3D-шутера, сборки standalone-приложения и публикации проекта на GitHub.

Материал рассчитан на новичка, но не скрывает внутренности: по ходу мы будем смотреть, как устроены сцены, компоненты, физика, HUD и игровой цикл.

---

## Что вы сделаете

К концу гайда у вас будет:

1. Собранный движок `aethryn`.
2. Первая 3D-сцена.
3. Понимание языка `.ae`.
4. Контроллер от первого лица с мышью, WASD и прыжком.
5. Стрельба через рейкасты.
6. Враги с преследованием, обходом препятствий и прыжками.
7. HUD: здоровье, патроны, счёт, прицел.
8. Собранная игра в отдельном `.exe`/бинарнике.
9. Готовая структура для GitHub.

Готовая игра находится в `games/fps/game.ae` — можно подсматривать туда в любой момент.

---

# Урок 0. Что такое AETHRYN

AETHRYN — небольшой 3D-движок с собственным языком `.ae`.

Внутри:

- **DSL** — декларативные сцены + события + обычная логика;
- **интерпретатор на C++17**;
- **ECS-подобная модель**: сущности и компоненты;
- **физика**: гравитация, импульсы, AABB/сферы, триггеры, рейкасты;
- **рендер**: SDL2 + sokol_gfx + OpenGL 3.3 Core;
- **HUD** поверх 3D;
- **asset pipeline** для `.obj`;
- **CLI** `run/check/build/import/new`;
- **standalone-сборка** игры в отдельный файл.

Игра описывается текстом, а не мышью в редакторе. Это ближе к «текстовому движку», чем к Unity.

### Структура репозитория

```text
Aethryn/
├── cli/                 # команда aethryn
├── engine/              # C++ ядро
├── third_party/         # sokol_gfx.h, sokol_log.h
├── examples/            # маленькие примеры
├── games/fps/           # готовая FPS-игра
├── tests/               # headless smoke-тест
├── docs/                # документация и этот гайд
├── vscode-aethryn/      # расширение VS Code
├── CMakeLists.txt
└── README.md
```

### Что важно понять сразу

- `.ae`-файл — это и сцена, и логика.
- Сущность (`entity`) — контейнер компонентов.
- Компонент — набор полей (`Transform`, `Mesh`, `Health` и т. д.).
- Всё, что происходит во времени, идёт через `on update(dt)`.
- Ввод, физика, камера и HUD — встроенные модули.

---

# Урок 1. Установка и сборка

## 1.1. Зависимости

### Debian / Ubuntu

```bash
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

- Visual Studio 2022 с C++.
- CMake.
- SDL2 через vcpkg:

```powershell
vcpkg install sdl2:x64-windows
```

## 1.2. Сборка

```bash
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

Windows:

```powershell
cmake -S . -B build -A x64 `
  -DCMAKE_TOOLCHAIN_FILE=C:/vcpkg/scripts/buildsystems/vcpkg.cmake
cmake --build build --config Release
```

## 1.3. Команда `aethryn` в PATH

Linux/macOS:

```bash
./scripts/install-local.sh
aethryn --version
```

Если `~/.local/bin` не в PATH:

```bash
export PATH="$HOME/.local/bin:$PATH"
```

Windows: добавьте каталог с `aethryn.exe` в `PATH` или указывайте полный путь.

## 1.4. Проверка

```bash
aethryn run examples/hello_world.ae
```

Должно открыться окно с землёй, кубом и сферой.

Без окна:

```bash
aethryn run examples/hello_world.ae --headless --frames 60
```

### Упражнение

- Запустите `tests/smoke.ae` в headless-режиме.
- Откройте `examples/hello_world.ae` и найдите, где задаются камера, свет и сущности.

---

# Урок 2. Первый проект

Создайте проект:

```bash
aethryn new my_game
cd my_game
aethryn run main.ae
```

Появится:

```text
my_game/
├── main.ae
├── README.md
├── assets/
└── .vscode/
    ├── settings.json
    └── tasks.json
```

## 2.1. Структура `main.ae`

```aethryn
app "My Game"

config {
    width: 1280
    height: 720
    vsync: true
    clear_color: rgb(0.07, 0.09, 0.14)
    gravity: vec3(0, -9.81, 0)
    ambient: 0.30
}

scene Main {
    camera: Camera {
        position: vec3(0, 4.5, 9)
        look_at: vec3(0, 1, 0)
        fov: 60
    }

    light: DirectionalLight {
        direction: vec3(-0.5, -1, -0.35)
        color: rgb(1.0, 0.95, 0.85)
        intensity: 1.0
    }

    entity Ground {
        Transform { position: vec3(0, -0.5, 0), scale: vec3(24, 1, 24) }
        Mesh { primitive: "cube", color: rgb(0.20, 0.28, 0.23) }
        Collider { shape: "box", size: vec3(1, 1, 1) }
    }

    entity Player {
        Transform { position: vec3(0, 4, 0) }
        Mesh { primitive: "sphere", color: rgb(0.20, 0.75, 1.0) }
        Rigidbody { type: "dynamic", mass: 1.0 }
        Collider { shape: "sphere", radius: 0.5 }
    }
}

on start {
    print("AETHRYN: WASD — движение, Space — прыжок")
}

on update(dt) {
    let player = find("Player")
    if player == nil { return }
    let rb = player.get("Rigidbody")

    rb.velocity.x = 0
    rb.velocity.z = 0
    if input.key("W") { rb.velocity.z = -6.0 }
    if input.key("S") { rb.velocity.z = 6.0 }
    if input.key("A") { rb.velocity.x = -6.0 }
    if input.key("D") { rb.velocity.x = 6.0 }
    if input.pressed("Space") { rb.apply_impulse(vec3(0, 5.5, 0)) }
}
```

## 2.2. Что здесь происходит

- `app` задаёт имя приложения.
- `config` настраивает окно, свет и гравитацию.
- `scene Main` — мир.
- `camera` и `light` — специальные объекты сцены.
- `entity` — объект мира.
- `on start` вызывается один раз.
- `on update(dt)` вызывается 60 раз в секунду.

`dt` всегда равен `1/60`. Это делает физику и логику предсказуемыми.

### Упражнение

- Поменяйте цвет и размер игрока.
- Добавьте второй куб.
- Сделайте гравитацию слабее и сравните падение.

---

# Урок 3. Язык AETHRYN за 20 минут

## 3.1. Переменные

```aethryn
let answer = 42       // константа
var score = 0         // изменяемая
const MAX_HP = 100    // синоним let

score += 10
score -= 2
score *= 2
```

`let` нельзя переприсвоить:

```aethryn
let x = 1
x = 2          // ошибка: cannot assign to constant 'x'
```

Если значение будет меняться — используйте `var`.

## 3.2. Типы

```aethryn
let b = true
let n = 3.14
let s = "hello"
let v = vec3(1, 2, 3)
let c = rgb(0.2, 0.8, 1.0)
let arr = [1, 2, 3]
let obj = { hp: 100, name: "player" }
let e = find("Player")     // entity или nil
```

`nil` — «пусто». Слова `null` нет.

## 3.3. Условия

```aethryn
if hp <= 0 {
    print("dead")
} else if hp < 25 {
    print("low health")
} else {
    print("ok")
}
```

## 3.4. Циклы

```aethryn
for i in 0..4 {        // 0,1,2,3,4
    print(i)
}

for i in 0..<4 {       // 0,1,2,3
    print(i)
}

for enemy in find_all("Enemy") {
    print(enemy.name)
}

while score < 100 {
    score += 10
}
```

## 3.5. Функции

```aethryn
fn heal(entity, amount) {
    let health = entity.get("Health")
    if health == nil { return }
    health.hp = min(health.max, health.hp + amount)
}

fn distance2d(a, b) {
    let dx = a.x - b.x
    let dz = a.z - b.z
    return sqrt(dx * dx + dz * dz)
}
```

Функции глобальные, без замыканий. `return` необязателен.

## 3.6. Массивы и объекты

```aethryn
let positions = [vec3(0, 0, 0), vec3(1, 0, 0)]
print(positions[0].x)
positions[1] = vec3(2, 0, 0)
print(positions.length)

let data = { score: 0, wave: 1 }
data.score += 10
print(data["wave"])
```

## 3.7. События

```aethryn
on start { }
on update(dt) { }
on key("Space") { }
on collision(a, b) { }
on trigger(a, b) { }
on event("custom", arg) { }
on quit { }
```

### Упражнение

- Напишите функцию `clamp_health`, которая не даёт здоровью уйти ниже нуля.
- Выведите в консоль все позиции массива через `for`.

---

# Урок 4. Сцена, сущности и компоненты

## 4.1. Компоненты

```aethryn
entity Player {
    Transform { position: vec3(0, 1, 0), scale: vec3(1, 1, 1) }
    Mesh { primitive: "cube", color: rgb(0.2, 0.8, 1.0) }
    Rigidbody { type: "dynamic", mass: 1.0 }
    Collider { shape: "box", size: vec3(1, 1, 1) }
}
```

Основные компоненты:

| Компонент | Назначение |
|---|---|
| `Transform` | позиция, поворот, масштаб |
| `Mesh` | внешний вид |
| `Rigidbody` | масса, скорость, гравитация |
| `Collider` | физическая форма |
| пользовательский | любые данные игры |

### Важно про масштаб

`Collider.size` — локальный размер, он умножается на `Transform.scale`.

```aethryn
// физический размер 20 × 1 × 20
Transform { position: vec3(0, -0.5, 0), scale: vec3(20, 1, 20) }
Collider { shape: "box", size: vec3(1, 1, 1) }
```

## 4.2. Свои компоненты

```aethryn
component Health {
    hp: 100
    max: 100
}

component Enemy {
    speed: 2.4
    damage: 9
    attackRange: 1.8
    attackTimer: 0.0
}

entity Goblin {
    Transform { position: vec3(3, 0.9, -4) }
    Mesh { primitive: "cube", color: rgb(0.8, 0.2, 0.1) }
    Health { hp: 60 }
    Enemy { speed: 3.0 }
}
```

Доступ:

```aethryn
let health = goblin.get("Health")
if health != nil {
    health.hp -= 10
}
```

- `get` вернёт `nil`, если компонента нет.
- `has` проверит наличие.
- `add` добавит с дефолтами.
- `remove` удалит.

## 4.3. Префабы

```aethryn
prefab Bullet {
    Transform { position: vec3(0, 0, 0), scale: vec3(0.2, 0.2, 0.2) }
    Mesh { primitive: "sphere", color: rgb(1.0, 0.8, 0.2) }
    Rigidbody { type: "dynamic", mass: 0.2, gravity: false }
    Collider { shape: "sphere", radius: 0.5 }
}

on key("Space") {
    let bullet = spawn("Bullet")
    bullet.get("Transform").position = vec3(0, 1.2, 0)
    bullet.get("Rigidbody").set_velocity(vec3(0, 0, -20))
}
```

`spawn("Name")` создаёт сущность из префаба. `destroy()` или `despawn(entity)` удаляют.

### Упражнение

- Создайте `prefab Crate` и заспавните 5 ящиков в ряд через `for`.
- Добавьте им компонент `Health` и выведите HP первого.

---

# Урок 5. Игрок от первого лица

Теперь соберём основу FPS.

## 5.1. Камера и мышь

```aethryn
var yaw = 0.0
var pitch = 0.0

on update(dt) {
    yaw -= input.mouse_dx() * 0.115
    pitch -= input.mouse_dy() * 0.115
    pitch = clamp(pitch, -85.0, 85.0)

    let yawRad = radians(yaw)
    let pitchRad = radians(pitch)
    let forward = vec3(
        -sin(yawRad) * cos(pitchRad),
        sin(pitchRad),
        -cos(yawRad) * cos(pitchRad)
    )

    camera.look_at(camera.position + forward)
}
```

Чтобы мышь не уходила за пределы окна:

```aethryn
input.mouse_capture(true)
```

Вернуть курсор (например, на паузе):

```aethryn
input.mouse_capture(false)
```

## 5.2. Движение и прыжок

```aethryn
on update(dt) {
    let player = find("Player")
    if player == nil { return }

    let transform = player.get("Transform")
    let rb = player.get("Rigidbody")

    let yawRad = radians(yaw)
    let forwardFlat = vec3(-sin(yawRad), 0, -cos(yawRad))
    let right = vec3(cos(yawRad), 0, -sin(yawRad))

    var move = vec3(0, 0, 0)
    if input.key("W") { move += forwardFlat }
    if input.key("S") { move -= forwardFlat }
    if input.key("D") { move += right }
    if input.key("A") { move -= right }

    if length(move) > 0 {
        move = normalize(move) * 7.0
    }

    rb.velocity.x = move.x
    rb.velocity.z = move.z

    let ground = physics.raycast(transform.position, vec3(0, -1, 0), 1.08, player)
    if input.pressed("Space") && ground.hit {
        rb.velocity.y = 6.5
    }
}
```

Здесь:

- `physics.raycast` проверяет землю под игроком;
- последний аргумент `player` исключает сам коллайдер игрока;
- `ground.hit` — bool из результата.

## 5.3. Камера на игроке

```aethryn
let eye = transform.position + vec3(0, 0.55, 0)
camera.move_to(eye)
camera.look_at(eye + forward)
```

## 5.4. Оружие перед камерой

```aethryn
let weapon = find("Weapon")
if weapon != nil {
    let wt = weapon.get("Transform")
    wt.position = eye + forward * 0.95 + right * 0.32 - vec3(0, 0.22, 0)
    wt.rotation = vec3(-pitch, yaw + 180.0, 0)
}
```

Почему `-pitch` и `yaw + 180`?

Модель оружия вытянута по оси Z. Поворот `Ry(yaw + 180) * Rx(-pitch)` переводит +Z в направление взгляда. Если написать `vec3(pitch, -yaw, 0)`, оружие при взгляде вверх/вниз наклоняется не туда.

### Упражнение

- Ускорьте игрока при `Shift`.
- Спрячьте оружие, если впереди стена:

```aethryn
let wall = physics.raycast(eye, forward, 1.45, player)
if wall.hit {
    weapon.get("Mesh").visible = false
}
```

---

# Урок 6. Стрельба

Стрельба в AETHRYN — hitscan: луч из камеры, а не летящая пуля.

```aethryn
fn shoot(eye, forward, player) {
    let hit = physics.raycast(eye, forward, 120.0, player)
    if !hit.hit { return }

    if hit.entity.has("Enemy") {
        let enemy = hit.entity
        let health = enemy.get("Health")
        health.hp -= 40

        if health.hp <= 0 {
            enemy.destroy()
        }
    }
}
```

Вызов:

```aethryn
if input.mouse_down("Left") {
    shoot(eye, forward, player)
}
```

## 6.1. Headshot

`hit.point` — точка попадания.

```aethryn
let enemyPos = hit.entity.get("Transform").position
let headshot = hit.point.y > enemyPos.y + 0.65
var damage = 40
if headshot { damage = 100 }
```

## 6.2. Визуальный эффект

```aethryn
component FX {
    life: 0.16
}

prefab Spark {
    Transform { scale: vec3(0.1, 0.1, 0.1) }
    Mesh { primitive: "sphere", color: rgb(1.0, 0.85, 0.25) }
    FX { life: 0.16 }
}

fn spawn_spark(pos, size) {
    let spark = spawn("Spark")
    spark.get("Transform").position = pos
    spark.get("Transform").scale = vec3(0.09 * size, 0.09 * size, 0.09 * size)
}
```

`FX` — пользовательский компонент с полем `life`. В `on update` уменьшайте его и уничтожайте искру.

## 6.3. Ограничение скорострельности

```aethryn
var fireCooldown = 0.0

on update(dt) {
    if fireCooldown > 0.0 {
        fireCooldown -= dt
    }

    if input.mouse_down("Left") && fireCooldown <= 0.0 {
        fireCooldown = 0.11
        shoot(eye, forward, player)
    }
}
```

### Упражнение

- Сделайте оружие с очередью.
- Добавьте перезарядку на `R` и запас патронов.

---

# Урок 7. Враги и ИИ

## 7.1. Простое преследование

```aethryn
for enemy in find_all("Enemy") {
    let et = enemy.get("Transform")
    let rb = enemy.get("Rigidbody")
    let ai = enemy.get("Enemy")

    let toPlayer = playerTransform.position - et.position
    let dist = length(toPlayer)

    if dist > ai.attackRange {
        let dir = normalize(toPlayer)
        rb.velocity.x = dir.x * ai.speed
        rb.velocity.z = dir.z * ai.speed
    } else {
        rb.velocity.x = 0
        rb.velocity.z = 0
    }
}
```

Этот вариант упирается в первый ящик. Улучшим.

## 7.2. A* навигация

Вместо локальных рейкастов используем навигационную сетку и A*.

После загрузки сцены строим сетку по статическим коллайдерам:

```aethryn
fn build_nav() {
    nav.build(
        vec3(-22, 0, -22),  // origin
        vec3(44, 0, 44),    // размер мира
        1.0,                // размер клетки
        0.45,               // радиус агента
        1.35                // максимальная высота прыжка
    )
}

fn new_game(autoStart) {
    load_scene("Arena")
    build_nav()
    // ...
}
```

Получаем путь:

```aethryn
let path = nav.path(enemy.get("Transform").position, player.position)
```

`path` — массив объектов:

```aethryn
{
    pos: vec3,
    jump: true/false
}
```

Сетка сама помечает:

- стены, ящики, колонны — заблокированы;
- низкие укрытия — jump-клетки;
- динамические сущности и триггеры — игнорируются;
- препятствия раздуваются на радиус врага.

## 7.3. Движение по пути и прыжки

Компонент врага хранит путь:

```aethryn
component Enemy {
    speed: 2.4
    damage: 9
    attackRange: 1.8
    attackTimer: 0.0
    repathTimer: 0.0
    jumpTimer: 0.0
    pathIndex: 0
    path: []
}
```

Пересчёт пути и движение:

```aethryn
ai.repathTimer -= dt
if ai.repathTimer <= 0 {
    ai.path = nav.path(pos, player.position)
    ai.pathIndex = 0
    ai.repathTimer = 0.65
}

while ai.pathIndex < ai.path.length {
    let wp = ai.path[ai.pathIndex]
    let dx = wp.pos.x - pos.x
    let dz = wp.pos.z - pos.z

    if abs(dx) + abs(dz) < 0.65 {
        ai.pathIndex += 1
    } else {
        let dir = normalize(vec3(dx, 0, dz))
        rb.velocity.x = dir.x * ai.speed
        rb.velocity.z = dir.z * ai.speed

        if wp.jump && grounded && ai.jumpTimer <= 0 {
            rb.velocity.y = 7.2
            ai.jumpTimer = 0.9
        }
        break
    }
}
```

Атака — только при прямой видимости:

```aethryn
let los = physics.raycast(
    pos + vec3(0, 0.2, 0),
    normalize(toPlayer),
    dist + 0.2,
    enemy)

if los.hit && los.entity == player {
    // атаковать
}
```

## 7.4. Волны

```aethryn
fn spawn_enemy() {
    let enemy = spawn("Enemy")
    let angle = random(0, 6.283185)
    let radius = random(14.0, 18.0)
    enemy.get("Transform").position = vec3(cos(angle) * radius, 0.9, sin(angle) * radius)
}

fn begin_wave() {
    wave += 1
    let count = 2 + wave * 2
    for i in 0..count-1 {
        spawn_enemy()
    }
}
```

Проверка зачистки:

```aethryn
if find_all("Enemy").length == 0 {
    // подождать 3 секунды и начать следующую волну
}
```

### Упражнение

- Добавьте врагу разные скорости.
- Сделайте «тяжёлого» врага с HP 250 и медленной скоростью.
- Попробуйте заставить врага прыгать, если игрок стоит на низком укрытии.

---

# Урок 8. HUD и обратная связь

## 8.1. Включение

```aethryn
on start {
    hud.show(true)
    hud.crosshair(true)
}
```

## 8.2. Значения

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

## 8.3. Hit-маркер

```aethryn
if hitMarker > 0.0 {
    hitMarker -= dt
    if hitMarker < 0.0 { hitMarker = 0.0 }
}
```

При попадании:

```aethryn
hitMarker = 0.18
```

## 8.4. Сообщения

```aethryn
fn set_message(text, duration) {
    message = text
    messageTimer = duration
}
```

Примеры:

```aethryn
set_message("HEADSHOT", 1.0)
set_message("WAVE CLEARED +" + bonus, 2.5)
set_message("NO AMMO - PRESS R", 1.2)
```

HUD-шрифт — латиница/цифры 5×7. Русский текст в HUD пока не поддерживается.

### Упражнение

- Добавьте индикатор перезарядки.
- Сделайте сообщение «PRESS R TO RELOAD» при нуле патронов.

---

# Урок 9. Пауза, смерть и рестарт

## 9.1. Пауза

```aethryn
on key("Escape") {
    if gameOver { return }

    paused = !paused
    input.mouse_capture(!paused)

    if paused {
        message = "PAUSED - CLICK TO RESUME"
    } else {
        message = ""
    }
}
```

## 9.2. Смерть

```aethryn
if health <= 0.0 {
    health = 0.0
    gameOver = true
    input.mouse_capture(false)
    message = "GAME OVER - PRESS R TO RESTART"
}
```

## 9.3. Рестарт

```aethryn
on key("R") {
    if gameOver {
        new_game(true)
    } else if !paused {
        reload()
    }
}
```

`new_game` обычно:

```aethryn
fn new_game(autoStart) {
    load_scene("Arena")
    health = 100.0
    ammo = 30
    reserve = 120
    score = 0
    wave = 0
    gameOver = false
    paused = !autoStart
    input.mouse_capture(autoStart)
    if autoStart { begin_wave() }
}
```

`load_scene` очищает мир и заново создаёт сцену. `on start` повторно не вызывается.

## 9.4. Сохранения

```aethryn
on key("F5") {
    save.write("slot1", "health", health)
    save.write("slot1", "score", score)
    save.write("slot1", "pos", player.get("Transform").position)
}

on key("F9") {
    if !save.exists("slot1") { return }

    health = save.read("slot1", "health", 100)
    score = save.read("slot1", "score", 0)
    player.get("Transform").position = save.read("slot1", "pos", vec3(0, 1, 0))
}
```

Файлы появятся в `.aethryn_saves/slot1.aesave.json`.

### Упражнение

- Добавьте паузу по `Escape` и возобновление по ЛКМ.
- После смерти покажите итоговый счёт.
- Добавьте сохранение патронов и номера волны.

---

# Урок 10. Собираем FPS целиком

Готовая игра: `games/fps/game.ae`.

Её структура:

```text
app/config
components: Health, Enemy, FX
prefabs: Enemy, Spark
scene Arena:
  camera, light
  Ground, Walls, Crates, LowCover, Pillars
  Player
  Weapon, WeaponBarrel
globals: yaw, pitch, health, ammo, score, wave, paused, ...
functions:
  set_message, spawn_spark, place_weapon,
  spawn_enemy, begin_wave, reload, shoot, new_game
events:
  start, key R, key Escape, update
```

## 10.1. Порядок кадра в игре

1. Уменьшить таймеры сообщений, hit-маркера, перезарядки.
2. Обновить HUD.
3. Если game over — выйти.
4. Если пауза — обработать клик и выйти.
5. Обновить yaw/pitch по мыши.
6. Движение игрока и прыжок.
7. Стрельба.
8. Камера и оружие.
9. ИИ врагов.
10. Удаление искр.
11. Проверка волн.

## 10.2. Почему `dt` фиксирован

`on update` вызывается 60 раз в секунду с `dt = 1/60`. Поэтому:

- физика стабильнее;
- поведение воспроизводимо;
- не нужно умножать урон на `dt`, если это не «урон в секунду».

## 10.3. Баланс

В начале `game.ae`:

```aethryn
var health = 100.0
var ammo = 30
var reserve = 120
```

У врага:

```aethryn
Enemy { speed: 2.4, damage: 9, attackRange: 1.8 }
```

Урон игрока:

- тело — 40;
- голова — 100;
- за убийство — 100 очков (150 за headshot).

### Упражнение

- Измените количество врагов в волне.
- Сделайте оружие с уроном 25, но большим магазином.
- Добавьте бонус за убийство в голову.

---

# Урок 11. Ассеты и модели

## 11.1. Прямая загрузка OBJ

```aethryn
Mesh { asset: "assets/pyramid.obj", color: rgb(0.95, 0.72, 0.3) }
```

Путь считается от каталога `.ae`-файла.

Текстура:

```aethryn
Mesh {
    asset: "assets/pyramid.obj"
    texture: "assets/checker.png"
    color: rgb(1, 1, 1)
}
```

Или явный компонент `Model`:

```aethryn
Model {
    path: "assets/pyramid.obj"
    texture: "assets/checker.png"
}
```

## 11.2. Импорт в `.aemesh`

```bash
aethryn import examples/assets -o examples/assets/imported
```

Результат:

```text
pyramid.aemesh
aethryn.manifest
```

Использование:

```aethryn
Mesh { asset: "assets/imported/pyramid.aemesh" }
```

## 11.3. Формат

`.aemesh` — бинарный файл:

- заголовок `AEMESH1`;
- версия;
- количество вершин и индексов;
- вершины `position + normal`;
- индексы `uint32`.

Формат локальный, native endian. Для обмена между разными платформами лучше использовать `.obj`.

## 11.4. Примитивы

```aethryn
Mesh { primitive: "cube" }
Mesh { primitive: "sphere" }
Mesh { primitive: "plane" }
Mesh { primitive: "cylinder" }
```

### Упражнение

- Импортируйте свою OBJ-модель.
- Поставьте её на сцену и повращайте через `Transform.rotate`.
- Сравните `.obj` и `.aemesh`.

---

# Урок 12. Сборка standalone

```bash
aethryn build games/fps/game.ae -o dist/breach
./dist/breach
```

Что происходит:

1. Копируется исполняемый файл движка.
2. В конец встраивается исходник `.ae`.
3. При запуске игра читает свой файл и находит скрипт.
4. Ассеты ищутся относительно каталога приложения.

Если нужны ассеты:

```bash
aethryn build game.ae -o dist/game --copy-assets
```

Windows: рядом с `.exe` нужна `SDL2.dll`.

### Упражнение

- Соберите `games/fps/game.ae`.
- Запустите `--headless --frames 120`.
- Проверьте, что `dist/breach` работает без VS Code.

---

# Урок 13. VS Code

## 13.1. Установка расширения

```bash
cd vscode-aethryn
code .
```

Нажмите `F5` — откроется Extension Development Host.

Или:

```bash
./scripts/install-extension.sh
```

Затем **Developer: Reload Window**.

## 13.2. Команды

- **AETHRYN: Run** — запустить игру.
- **AETHRYN: Check** — проверить скрипт.
- **AETHRYN: Build** — собрать standalone.
- Кнопка ▶ в заголовке `.ae`-файла.

## 13.3. Путь к движку

Расширение ищет:

1. `aethryn.executable`;
2. `build/aethryn` в рабочей папке;
3. `aethryn` из `PATH`.

Если пишет `command not found`:

```bash
./scripts/install-local.sh
aethryn --version
```

## 13.4. Задачи

`Ctrl+Shift+B` в проекте, созданном через `aethryn new`.

Для FPS из корня репозитория есть задача **AETHRYN: Run FPS shooter**.

---

# Урок 14. Публикация на GitHub

## 14.1. Что не коммитить

В `.gitignore` уже исключены:

```text
build/
build-*/
dist/
assets_imported/
*.vsix
*.exe
```

Файл `LICENSE` можно добавить отдельно — у вас уже есть MIT на GitHub.

## 14.2. Первый коммит

```bash
cd Aethryn
git init
git add .
git commit -m "AETHRYN engine: first public version"
```

Если репозиторий уже создан на GitHub:

```bash
git remote add origin https://github.com/USER/Aethryn.git
git branch -M main
git push -u origin main
```

## 14.3. Проверка перед публикацией

- `build/` и `dist/` не попали в коммит.
- В репозитории есть `README.md`, `docs/`, `examples/`, `games/fps/`.
- `CMakeLists.txt` собирается с нуля.
- `third_party/sokol_gfx.h` и `sokol_log.h` на месте.
- `LICENSE` добавлен вами на GitHub.

## 14.4. CI

В будущем можно добавить GitHub Actions:

```yaml
- cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
- cmake --build build
- ctest --test-dir build --output-on-failure
```

Для Linux-раннера нужны `libsdl2-dev` и `libgl1-mesa-dev`.

---

# Урок 15. Что дальше

Идеи для развития:

1. Нормал-мапы и PBR-материалы.
2. Тени и несколько источников света.
3. Звук.
4. Анимации.
5. Динамические препятствия в A*.
6. Редактор сцены или предпросмотр.
7. Сетевой режим.

Ограничения текущей версии:

- физика без вращательной динамики;
- нет теней, звука и анимаций;
- HUD-шрифт только ASCII;
- A* использует фиксированную сетку 1 метр и только статические препятствия.

---

# Приложение A. Шпаргалка команд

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

---

# Приложение B. Быстрый API

## Сцена

```aethryn
scene Main {
    camera: Camera { position: vec3(0, 4, 9), look_at: vec3(0, 1, 0), fov: 60 }
    light: DirectionalLight { direction: vec3(-0.5, -1, -0.3) }
    entity Name { /* components */ }
}
```

## Основные компоненты

```aethryn
Transform { position: vec3(0,0,0), rotation: vec3(0,0,0), scale: vec3(1,1,1) }
Mesh { primitive: "cube", asset: "", color: rgb(1,1,1), visible: true }
Rigidbody { type: "dynamic", mass: 1.0, velocity: vec3(0,0,0), gravity: true }
Collider { shape: "box", size: vec3(1,1,1), radius: 0.5, trigger: false }
```

## Модули

```aethryn
input.key("W")
input.pressed("Space")
input.mouse_down("Left")
input.mouse_dx()
input.mouse_capture(true)

camera.look_at(point)
camera.move_to(point)
camera.orbit(center, angle, radius, height)

time.elapsed
time.delta
time.frame

world.find("Player")
world.count("Enemy")

physics.raycast(origin, direction, maxDistance, ignoreEntity)
physics.set_gravity(vec3(0, -9.81, 0))

hud.show(true)
hud.crosshair(true)
hud.health(100, 100)
hud.ammo(30, 120)
hud.score(0)
hud.wave(1)
hud.message("READY")
hud.hitmarker(0.18)
```

---

# Приложение C. Чек-лист своей игры

- [ ] Игра запускается через `aethryn run`.
- [ ] `aethryn check` проходит без ошибок.
- [ ] Есть камера и свет.
- [ ] Игрок управляется.
- [ ] Есть земля и коллайдеры.
- [ ] Стрельба/взаимодействие работает.
- [ ] Враги/цели реагируют.
- [ ] HUD показывает важное.
- [ ] Есть рестарт.
- [ ] Headless-прогон без ошибок.
- [ ] Standalone-сборка запускается.
- [ ] Ассеты копируются рядом с игрой.
- [ ] В репозитории нет `build/` и `dist/`.

Удачной разработки!
