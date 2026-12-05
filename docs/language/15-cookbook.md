# Рецепты

[← Назад: ошибки и отладка](14-errors-debug.md) · [Оглавление](README.md) · [Далее: шпаргалка →](16-cheatsheet.md)

Готовые куски кода. Их можно копировать в свой `.ae` и адаптировать.

---

## 1. FPS-камера от мыши

```aethryn
var yaw = 0.0
var pitch = 0.0
var sensitivity = 0.115

on start {
    input.mouse_capture(true)
}

on key("Escape") {
    input.mouse_capture(false)
}

on update(dt) {
    let dx = clamp(input.mouse_dx(), -80.0, 80.0)
    let dy = clamp(input.mouse_dy(), -80.0, 80.0)

    yaw -= dx * sensitivity
    pitch -= dy * sensitivity
    pitch = clamp(pitch, -85.0, 85.0)

    let yawRad = radians(yaw)
    let pitchRad = radians(pitch)

    let forward = vec3(
        -sin(yawRad) * cos(pitchRad),
        sin(pitchRad),
        -cos(yawRad) * cos(pitchRad)
    )

    let eye = find("Player").get("Transform").position + vec3(0, 1.5, 0)
    camera.move_to(eye)
    camera.look_at(eye + forward)
}
```

---

## 2. Движение и прыжок

```aethryn
on update(dt) {
    let player = find("Player")
    if player == nil { return }

    let t = player.get("Transform")
    let rb = player.get("Rigidbody")

    let yawRad = radians(yaw)
    let forwardFlat = vec3(-sin(yawRad), 0, -cos(yawRad))
    let right = vec3(cos(yawRad), 0, -sin(yawRad))

    var move = vec3(0, 0, 0)
    if input.key("W") { move += forwardFlat }
    if input.key("S") { move -= forwardFlat }
    if input.key("D") { move += right }
    if input.key("A") { move -= right }

    var speed = 7.0
    if input.key("Shift") { speed = 10.0 }

    if length(move) > 0 {
        move = normalize(move) * speed
    }

    rb.velocity.x = move.x
    rb.velocity.z = move.z

    let ground = physics.raycast(t.position, vec3(0, -1, 0), 1.08, player)
    if input.pressed("Space") && ground.hit {
        rb.velocity.y = 6.5
    }
}
```

---

## 3. Hitscan-стрельба и headshot

```aethryn
fn shoot(eye, forward, player) {
    let hit = physics.raycast(eye, forward, 120.0, player)
    if !hit.hit { return }

    if !hit.entity.has("Enemy") { return }

    let enemy = hit.entity
    let health = enemy.get("Health")
    let enemyPos = enemy.get("Transform").position

    let headshot = hit.point.y > enemyPos.y + 0.65
    var damage = 40
    if headshot { damage = 100 }

    health.hp -= damage
    if health.hp <= 0 {
        enemy.destroy()
        if headshot {
            score += 150
        } else {
            score += 100
        }
    }
}
```

> Тернарного оператора `?:` в языке нет — используйте `if/else`.

---

## 4. Здоровье и урон

```aethryn
component Health {
    hp: 100
    max: 100
}

fn damage(entity, amount) {
    let health = entity.get("Health")
    if health == nil { return }
    health.hp = clamp(health.hp - amount, 0, health.max)
}

fn heal(entity, amount) {
    let health = entity.get("Health")
    if health == nil { return }
    health.hp = clamp(health.hp + amount, 0, health.max)
}
```

---

## 5. HUD

```aethryn
on start {
    hud.show(true)
    hud.crosshair(true)
}

on update(dt) {
    hud.health(health, 100)
    hud.ammo(ammo, reserve)
    hud.score(score)
    hud.wave(wave)
    hud.message(message)
    hud.hitmarker(hitMarker)
}
```

Перезарядка:

```aethryn
fn reload() {
    let need = 30 - ammo
    let take = min(need, reserve)
    ammo += take
    reserve -= take
    if take > 0 {
        set_message("RELOADED", 0.8)
    } else {
        set_message("NO AMMO", 1.0)
    }
}
```

---

## 6. Враг: преследование

```aethryn
for enemy in find_all("Enemy") {
    let et = enemy.get("Transform")
    let rb = enemy.get("Rigidbody")
    let ai = enemy.get("Enemy")

    let toPlayer = playerPos - et.position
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

---

## 7. Враг: A* путь

```aethryn
component Enemy {
    speed: 2.4
    attackRange: 1.8
    attackTimer: 0.0
    repathTimer: 0.0
    jumpTimer: 0.0
    pathIndex: 0
    path: []
}

// после загрузки сцены
nav.build(vec3(-22, 0, -22), vec3(44, 0, 44), 1.0, 0.45, 1.35)

// в update
ai.repathTimer -= dt
if ai.repathTimer <= 0 {
    ai.path = nav.path(enemyPos, playerPos)
    ai.pathIndex = 0
    ai.repathTimer = 0.65
}
```

`nav.path` возвращает массив `{ pos, jump }`.

---

## 8. Враг: движение по пути и прыжки

```aethryn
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

Атака только при прямой видимости:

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

---

## 9. Волны врагов

```aethryn
var wave = 0
var waveDelay = 0.0
var betweenWaves = false

fn spawn_enemy() {
    let enemy = spawn("Enemy")
    let angle = random(0, 6.283185)
    let radius = random(14.0, 18.0)
    enemy.get("Transform").position = vec3(cos(angle) * radius, 0.9, sin(angle) * radius)
}

fn begin_wave() {
    wave += 1
    let count = 2 + wave * 2
    for i in 0..count - 1 {
        spawn_enemy()
    }
}

on update(dt) {
    if find_all("Enemy").length == 0 {
        if !betweenWaves {
            betweenWaves = true
            waveDelay = 3.0
        } else {
            waveDelay -= dt
            if waveDelay <= 0 {
                betweenWaves = false
                begin_wave()
            }
        }
    }
}
```

---

## 10. Триггер-зона

```aethryn
entity Zone {
    Transform { position: vec3(0, 1.5, 0), scale: vec3(3, 3, 3) }
    Collider { shape: "box", size: vec3(1, 1, 1), trigger: true }
}

on trigger(a, b) {
    if a.name == "Zone" or b.name == "Zone" {
        print("zone entered")
    }
}
```

---

## 11. Взаимодействие через рейкаст

```aethryn
on key("E") {
    let player = find("Player")
    if player == nil { return }

    let eye = player.get("Transform").position + vec3(0, 1.5, 0)
    let hit = physics.raycast(eye, forward, 3.0, player)

    if hit.hit && hit.entity.has("Door") {
        print("open door")
        hit.entity.destroy()
    }
}
```

---

## 12. Пауза

```aethryn
on key("Escape") {
    paused = !paused
    input.mouse_capture(!paused)
    if paused {
        hud.message("PAUSED")
    } else {
        hud.message("")
    }
}
```

---

## 13. Спавн случайных объектов

```aethryn
on key("Space") {
    let box = spawn("Crate")
    box.get("Transform").position = vec3(random(-8, 8), 6, random(-8, 8))
}
```

---

## 14. Орбитальная камера

```aethryn
on update(dt) {
    camera.orbit(
        vec3(0, 1.5, 0),          // центр
        time.elapsed * 15.0,      // угол
        14.0,                     // радиус
        6.0                       // высота
    )
}
```

---

## 15. Загрузка OBJ

```aethryn
entity Statue {
    Transform { position: vec3(0, 0, 0), scale: vec3(1, 1, 1) }
    Mesh { asset: "assets/statue.obj", color: rgb(0.8, 0.8, 0.85) }
}
```

Импорт:

```bash
aethryn import assets -o assets/imported
```

```aethryn
Mesh { asset: "assets/imported/statue.aemesh" }
```

---

## 16. Каркас игры

```aethryn
app "Game"

config {
    width: 1280
    height: 720
    vsync: true
    gravity: vec3(0, -18, 0)
}

scene Main {
    camera: Camera { position: vec3(0, 4, 9), look_at: vec3(0, 1, 0) }
    light: DirectionalLight { direction: vec3(-0.5, -1, -0.3) }
    entity Ground { /* ... */ }
    entity Player { /* ... */ }
}

var health = 100.0
var paused = false
var gameOver = false

on start {
    hud.show(true)
    hud.crosshair(true)
    input.mouse_capture(true)
}

on update(dt) {
    if gameOver { return }
    if paused { return }

    update_player(dt)
    update_enemies(dt)
    update_hud()
}

on key("Escape") {
    paused = !paused
    input.mouse_capture(!paused)
}
```

Функции `update_player`, `update_enemies`, `update_hud` нужно определить в файле.

---

## 17. Текстура и модель

```aethryn
entity Statue {
    Transform { position: vec3(0, 0, 0), scale: vec3(1.5, 1.5, 1.5) }
    Model {
        path: "assets/statue.obj"
        texture: "assets/statue.png"
        color: rgb(1, 1, 1)
    }
}
```

Или через `Mesh`:

```aethryn
Mesh {
    primitive: "cube"
    texture: "assets/checker.png"
    color: rgb(1, 1, 1)
}
```

---

## 18. Сохранение и загрузка

```aethryn
fn save_game() {
    save.write("slot1", "health", health)
    save.write("slot1", "score", score)
    save.write("slot1", "pos", player.get("Transform").position)
}

fn load_game() {
    if !save.exists("slot1") {
        print("no save")
        return
    }

    health = save.read("slot1", "health", 100)
    score = save.read("slot1", "score", 0)
    let pos = save.read("slot1", "pos", vec3(0, 1, 0))
    player.get("Transform").position = pos
}
```

```aethryn
on key("F5") { save_game() }
on key("F9") { load_game() }
```

---

## 19. Частые ошибки в рецептах

### `let`, который меняется

```aethryn
let move = vec3(0,0,0)
move += vec3(0,0,-1)   // ошибка
```

Используйте `var move`.

### Забытый `normalize`

```aethryn
rb.velocity = toPlayer * speed   // скорость зависит от расстояния
```

Правильно:

```aethryn
rb.velocity = normalize(toPlayer) * speed
```

### Проверка `nil`

```aethryn
find("Player").get("Transform")   // ошибка, если Player нет
```

Правильно:

```aethryn
let player = find("Player")
if player == nil { return }
```

### Индексация массива за границей

```aethryn
let list = [1, 2, 3]
print(list[3])   // ошибка
```

Проверяйте `list.length`.

### Тернарный оператор

В AETHRYN его нет. Используйте `if/else`.

[← Назад: ошибки и отладка](14-errors-debug.md) · [Оглавление](README.md) · [Далее: шпаргалка →](16-cheatsheet.md)
