# Язык AETHRYN

Язык AETHRYN — это DSL для описания сцены и игровой логики. Он сочетает:

- **декларативную часть** — `scene`, `entity`, `prefab`, `component`;
- **императивную часть** — переменные, условия, циклы, функции;
- **событийную часть** — `on start`, `on update`, `on key`, `on collision`, `on trigger`, `on event`.

Файлы имеют расширение `.ae` и кодируются в UTF-8. Регистр имён важен.

---

## 1. Структура файла

Файл состоит из объявлений верхнего уровня:

```aethryn
app "Название игры"

config {
    width: 1280
    height: 720
}

component Health {
    hp: 100
    max: 100
}

prefab Enemy {
    Transform { position: vec3(0, 0, 0) }
    Mesh { primitive: "cube", color: rgb(1.0, 0.3, 0.2) }
    Health { hp: 50 }
}

scene Main {
    camera: Camera { position: vec3(0, 4, 8), look_at: vec3(0, 1, 0) }
    light: DirectionalLight { direction: vec3(-0.5, -1, -0.3) }
    entity Player { /* ... */ }
}

fn heal(entity, amount) {
    let health = entity.get("Health")
    if health == nil { return }
    health.hp += amount
}

on start { /* ... */ }

on update(dt) { /* ... */ }

let GRAVITY = -9.81   // глобальная константа
var score = 0          // глобальная переменная
```

Порядок объявлений не важен: функции и префабы можно использовать до их текстового объявления.

---

## 2. Комментарии

```aethryn
// однострочный комментарий

/*
   многострочный комментарий
*/
```

---

## 3. Типы значений

| Тип | Пример | Примечание |
|---|---|---|
| `nil` | `nil` | «нет значения» |
| `bool` | `true`, `false` | логический |
| `number` | `42`, `3.14`, `-0.5` | всегда double |
| `string` | `"привет"`, `'text'` | UTF-8 |
| `vec3` | `vec3(1, 2, 3)` | 3D-вектор |
| `color` | `rgb(1, 0.5, 0.2)`, `rgba(1, 0.5, 0.2, 0.8)` | RGBA |
| `array` | `[1, 2, 3]`, `find_all("Enemy")` | динамический массив |
| `object` | `{ hp: 100, name: "hero" }` | словарь строка → значение |
| `entity` | результат `find("Player")` | дескриптор сущности |
| `component` | результат `entity.get("Transform")` | дескриптор компонента |

Присваивание массивов и объектов **не копирует** содержимое: две переменные могут ссылаться на один и тот же массив/объект. `vec3` и `color` — значимые типы и копируются.

---

## 4. Переменные и константы

```aethryn
let answer = 42          // константа, переприсваивать нельзя
var score = 0            // изменяемая переменная
const MAX_HP = 100       // синоним let

score = score + 10
score += 5
score -= 2
score *= 2
score /= 3
score %= 4
```

Области видимости:

- глобальные `let/var` объявляются на верхнем уровне файла;
- параметры функций и обработчиков видны внутри тела;
- блок `{ ... }` создаёт новую область;
- внутренняя переменная может затенять внешнюю.

```aethryn
let value = 10
{
    let value = 20
    print(value) // 20
}
print(value)     // 10
```

Присваивание в `let`/`const` запрещено и даёт runtime-ошибку:

```text
cannot assign to constant 'score'
```

---

## 5. Операторы

### Арифметика

| Оператор | Типы | Пример |
|---|---|---|
| `+` | number, string, vec3, color | `1 + 2`, `"a" + "b"`, `v1 + v2` |
| `-` | number, vec3 | `10 - 3`, `v1 - v2` |
| `*` | number, vec3, color | `v * 2`, `2 * v`, `v1 * v2`, `color * 0.5` |
| `/` | number, vec3 | `v / 2` |
| `%` | number | `10 % 3` |

`+` для строк выполняет конкатенацию, причём вторым операндом может быть число или другой тип:

```aethryn
print("score = " + score)
```

### Сравнение и логика

```aethryn
a == b
a != b
a < b
a <= b
a > b
a >= b

a and b
a or b
not a

a && b
a || b
!a
```

`and`/`or` вычисляются с коротким замыканием. `==` сравнивает числа, строки, bool, nil, vec3, color, а для сущностей — идентификаторы.

### Приоритет

От высокого к низкому:

1. `.` (член), `[]` (индекс), `()` (вызов)
2. унарные `-`, `+`, `!`, `not`
3. `*`, `/`, `%`
4. `+`, `-`
5. `..`, `..<`
6. `<`, `<=`, `>`, `>=`
7. `==`, `!=`
8. `and`, `&&`
9. `or`, `||`

---

## 6. Массивы, объекты, индексы

```aethryn
let numbers = [1, 2, 3]
numbers[0] = 10
print(numbers[0])      // 10
print(numbers.length)  // 3

let config = { speed: 5.0, name: "player" }
print(config["name"])
print(config.name)     // то же самое
config.speed = 8.0
```

- массивы индексируются числами, отрицательный индекс считается с конца;
- объекты — строками или числами (число приводится к строке);
- отсутствующий ключ объекта возвращает `nil`;
- выход индекса массива за границы — runtime-ошибка.

Вложенные значения:

```aethryn
let player = { pos: vec3(0, 1, 0), hp: 100 }
player.pos.y = 5.0
print(player.pos) // vec3(0, 5, 0)
```

---

## 7. Условия и циклы

```aethryn
if hp <= 0 {
    print("dead")
} else if hp < 25 {
    print("low")
} else {
    print("ok")
}

while hp < 100 {
    hp += 1
}

for i in 0..4 {          // 0, 1, 2, 3, 4 (включительно)
    print(i)
}

for i in 0..<4 {         // 0, 1, 2, 3 (не включая 4)
    print(i)
}

for item in find_all("Enemy") {
    print(item.name)
}

for i in 10..1 {         // шаг -1: 10, 9, ..., 1
    print(i)
}
```

`break` и `continue` работают как в C++:

```aethryn
for enemy in find_all("Enemy") {
    if enemy.name == "Boss" { continue }
    enemy.destroy()
    if find_all("Enemy").length == 0 { break }
}
```

Защита от зависаний: на один обработчик события / запуск скрипта действует лимит исполнения (5 000 000 шагов). При превышении возникает runtime-ошибка `execution limit exceeded`.

---

## 8. Функции

```aethryn
fn distance2d(a, b) {
    let dx = a.x - b.x
    let dz = a.z - b.z
    return sqrt(dx * dx + dz * dz)
}

fn heal(entity, amount) {
    let hp = entity.get("Health")
    if hp == nil { return }
    hp.hp = min(hp.max, hp.hp + amount)
}

on update(dt) {
    let d = distance2d(vec3(0, 0, 0), vec3(3, 0, 4))
    print("distance = ", d)
}
```

Особенности:

- функции глобальные, вложенные функции не поддерживаются;
- параметры передаются по значению (для массивов/объектов — по ссылке на общий объект);
- `return` без значения возвращает `nil`;
- глубина рекурсии ограничена 256 вызовами;
- функции могут вызывать другие функции и builtins.

---

## 9. Сцены

Сцена — декларативное описание мира:

```aethryn
scene Main {
    camera: Camera {
        position: vec3(0, 5, 10)
        look_at: vec3(0, 1, 0)
        fov: 60
        near: 0.1
        far: 500
    }

    light: DirectionalLight {
        direction: vec3(-0.5, -1.0, -0.3)
        color: rgb(1.0, 0.95, 0.85)
        intensity: 1.0
    }

    entity Ground {
        Transform { position: vec3(0, -0.5, 0), scale: vec3(20, 1, 20) }
        Mesh { primitive: "cube", color: rgb(0.2, 0.3, 0.2) }
        Collider { shape: "box", size: vec3(1, 1, 1) }
    }
}
```

Правила:

- первая объявленная сцена загружается автоматически при старте;
- `load_scene("Name")` загружает другую сцену (мир очищается, камера и свет сбрасываются, `on start` повторно не вызывается);
- `camera` и `light` необязательны;
- если камера не задана, используется позиция по умолчанию `(0, 4, 10)` и цель `(0, 1, 0)`.

Допустимые поля камеры: `position`, `look_at` (или `target`), `fov`, `near`, `far`.
Допустимые поля света: `direction`, `color`, `intensity`.

### Масштаб и коллайдеры

`Transform.scale` масштабирует и меш, и локальный размер коллайдера:

- куб с `scale: vec3(20, 1, 20)` и `Collider { size: vec3(1, 1, 1) }` имеет физический размер `20 × 1 × 20`;
- сфера с `scale: vec3(2, 2, 2)` и `Collider { radius: 0.5 }` имеет физический радиус `1.0`.

Это сделано, чтобы один и тот же `size`/`radius` описывал локальный размер модели.

---

## 10. Сущности и компоненты

Сущность — именованный контейнер компонентов:

```aethryn
entity Player {
    Transform { position: vec3(0, 1, 0), scale: vec3(1, 1, 1) }
    Mesh { primitive: "cube", color: rgb(0.2, 0.8, 1.0) }
    Rigidbody { type: "dynamic", mass: 1.0, restitution: 0.2 }
    Collider { shape: "box", size: vec3(1, 1, 1) }
}
```

Имена сущностей не обязаны быть уникальными. `find("Player")` вернёт первую живую сущность, `find_all("Player")` — массив всех.

### Пользовательские компоненты

```aethryn
component Health {
    hp: 100
    max: 100
    regen: 1.5
}

component Inventory {
    slots: ["sword", "potion"]
    gold: 0
}

entity Player {
    Transform { position: vec3(0, 1, 0) }
    Health { hp: 75 }
    Inventory { gold: 10 }
}
```

- значения по умолчанию вычисляются при загрузке программы;
- в экземпляре компонента можно переопределить любое поле;
- доступ к полям: `player.get("Health").hp`;
- отсутствующий компонент: `get` вернёт `nil`, `has` — `false`.

```aethryn
let health = player.get("Health")
if health == nil {
    health = player.add("Health")
}
health.hp = 100
player.remove("Inventory")
```

---

## 11. Префабы и spawn

```aethryn
prefab Bullet {
    Transform { position: vec3(0, 0, 0), scale: vec3(0.2, 0.2, 0.2) }
    Mesh { primitive: "sphere", color: rgb(1.0, 0.8, 0.2) }
    Rigidbody { type: "dynamic", mass: 0.2 }
    Collider { shape: "sphere", radius: 0.5 }
}

on key("Space") {
    let bullet = spawn("Bullet")
    bullet.get("Transform").position = vec3(0, 1.5, 0)
    bullet.get("Rigidbody").set_velocity(vec3(0, 0, -20))
}
```

`spawn("Name")`:

- ищет префаб с именем `Name`;
- создаёт новую сущность с тем же именем;
- возвращает `entity`;
- поля префаба вычисляются в момент спавна, поэтому могут использовать `random()` и текущие переменные.

Удаление:

```aethryn
entity.destroy()
despawn(entity) // то же самое
```

---

## 12. События

Обработчики объявляются через `on`:

```aethryn
on start {
    print("игра началась")
}

on update(dt) {
    // dt — фиксированный шаг 1/60 секунды
}

on key("Space") {
    print("нажат пробел")
}

on collision(a, b) {
    print("столкновение: ", a.name, " и ", b.name)
}

on trigger(a, b) {
    print("триггер: ", a.name, " и ", b.name)
}

on event("player_died", player) {
    print("погиб: ", player.name)
}

on quit {
    print("выход")
}
```

Поддерживаемые события:

| Событие | Когда вызывается | Параметры |
|---|---|---|
| `start` | один раз после загрузки сцены | — |
| `update(dt)` | каждый фиксированный шаг физики (1/60) | `dt` |
| `key("Space")` | в момент нажатия клавиши | — |
| `collision(a, b)` | начало обычного столкновения | две сущности |
| `trigger(a, b)` | вход в trigger-коллайдер | две сущности |
| `event("name", ...)` | при `emit("name", ...)` | любые значения |
| `quit` | перед закрытием окна | — |

Можно объявлять несколько обработчиков одного события — все будут вызваны.

### Свои события

```aethryn
on event("boss_hit", boss, damage) {
    print("boss hit for ", damage)
}

on update(dt) {
    if input.pressed("F") {
        emit("boss_hit", find("Boss"), 25)
    }
}
```

`emit` вызывает обработчики **синхронно**, прямо в текущем месте программы.

### Порядок кадра

1. Обработка ввода SDL2.
2. `on key(...)` для только что нажатых клавиш.
3. `on update(dt)`.
4. Шаг физики.
5. `on collision(...)` / `on trigger(...)` для новых пересечений.
6. Рендер.

`dt` в `update` всегда равен `1/60`, даже если частота кадров другая. Это делает физику и логику детерминированными.

---

## 13. Встроенные функции и модули

Полный список — в [api.md](api.md). Кратко:

```aethryn
print("hello")
let v = vec3(1, 2, 3)
let c = rgb(0.2, 0.8, 1.0)

let player = find("Player")
let enemies = find_all("Enemy")
let bullet = spawn("Bullet")
despawn(bullet)
load_scene("Level2")

if input.key("W") { /* ... */ }
if input.pressed("Space") { /* ... */ }
camera.look_at(vec3(0, 1, 0))
let t = time.elapsed
let hit = physics.raycast(vec3(0, 5, 0), vec3(0, -1, 0), 100)

hud.show(true)
hud.crosshair(true)
hud.health(100, 100)
hud.ammo(30, 120)
hud.score(0)
hud.message("READY")
input.mouse_capture(true)
```

---

## 14. Строки

- одинарные и двойные кавычки эквивалентны;
- поддерживаются escape-последовательности `\n`, `\t`, `\r`, `\\`, `\"`, `\'`, `\0`;
- конкатенация через `+`;
- `length` возвращает длину строки;
- индексация возвращает односимвольную строку.

```aethryn
let name = "Player"
print("Hello, " + name + "!")
print(name.length)   // 6
print(name[0])       // P
```

---

## 15. Ошибки

Ошибки парсинга выводятся с файлом, строкой и указателем:

```text
examples/broken.ae:12:5: error: expected an expression, got keyword
    12 |     camera.
       |     ^
```

Ошибки времени выполнения не останавливают движок, но печатаются в stderr и увеличивают счётчик ошибок:

```text
[aethryn] runtime error at line 42: undefined variable 'plyer'
```

Одинаковые ошибки не повторяются бесконечно. Команда `aethryn check` проверяет синтаксис и загрузку сцены без запуска окна.

---

## 16. Полный пример

```aethryn
app "Orbit"

config {
    width: 1280
    height: 720
    vsync: true
    clear_color: rgb(0.05, 0.07, 0.11)
    gravity: vec3(0, -9.81, 0)
}

component Health {
    hp: 100
    max: 100
}

prefab Orb {
    Transform { position: vec3(0, 2, 0), scale: vec3(0.6, 0.6, 0.6) }
    Mesh { primitive: "sphere", color: rgb(0.3, 0.8, 1.0) }
    Health { hp: 1 }
}

scene Main {
    camera: Camera { position: vec3(0, 4, 9), look_at: vec3(0, 1, 0) }
    light: DirectionalLight { direction: vec3(-0.5, -1, -0.3) }

    entity Ground {
        Transform { position: vec3(0, -0.5, 0), scale: vec3(20, 1, 20) }
        Mesh { primitive: "cube", color: rgb(0.15, 0.2, 0.16) }
        Collider { shape: "box", size: vec3(1, 1, 1) }
    }
}

var timeLeft = 30.0
var score = 0

on start {
    print("Collect the orbs! Time: ", timeLeft)
    for i in 0..2 {
        let orb = spawn("Orb")
        orb.get("Transform").position = vec3(-4 + i * 4, 1.5, 0)
    }
}

on update(dt) {
    timeLeft -= dt
    if timeLeft <= 0 {
        print("time is up. score = ", score)
        quit()
    }

    for orb in find_all("Orb") {
        let dist = distance(camera.position, orb.get("Transform").position)
        if dist < 2.0 {
            score += 1
            orb.destroy()
            print("score = ", score)
        }
    }
}
```
