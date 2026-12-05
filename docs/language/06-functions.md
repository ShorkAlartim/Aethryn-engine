# Функции

[← Назад: управление потоком](05-control-flow.md) · [Оглавление](README.md) · [Далее: сцены и сущности →](07-scenes-entities.md)

## Объявление

```aethryn
fn greet(name) {
    print("Hello, " + name)
}

on start {
    greet("player")
}
```

Имя функции — глобальное. Функции можно вызывать до их текстового объявления:

```aethryn
on start {
    print(add(2, 3))
}

fn add(a, b) {
    return a + b
}
```

## Параметры

```aethryn
fn damage(entity, amount) {
    let health = entity.get("Health")
    if health == nil { return }
    health.hp -= amount
}
```

Вызов:

```aethryn
damage(find("Player"), 10)
```

Если аргументов меньше, чем параметров, недостающие становятся `nil`:

```aethryn
fn test(a, b) {
    print(a, b)
}

test(1) // 1 nil
```

Лишние аргументы игнорируются.

## `return`

```aethryn
fn clamp_health(value) {
    if value < 0 { return 0 }
    if value > 100 { return 100 }
    return value
}
```

`return` без значения возвращает `nil`:

```aethryn
fn log_death(entity) {
    if entity == nil { return }
    print(entity.name + " died")
}
```

Функция без `return` тоже возвращает `nil`.

## Область видимости

```aethryn
var globalScore = 0

fn add_score(points) {
    globalScore += points
    let local = points * 2
    print(local)
}
```

- параметры и локальные переменные видны только внутри функции;
- глобальные переменные видны всем;
- внутренние функции объявлять нельзя.

## Рекурсия

```aethryn
fn factorial(n) {
    if n <= 1 { return 1 }
    return n * factorial(n - 1)
}
```

Глубина рекурсии ограничена 256 вызовами. Бесконечная рекурсия даёт runtime-ошибку.

## Функции и массивы/объекты

Массивы и объекты передаются по ссылке:

```aethryn
fn set_first(items, value) {
    items[0] = value
}

let list = [1, 2]
set_first(list, 10)
print(list) // [10, 2]
```

> В текущей версии у массивов нет `push`/`pop`. Длину можно менять только созданием нового массива.

`vec3` и `color` передаются по значению:

```aethryn
fn move_x(v) {
    v.x += 10
}

let pos = vec3(0, 0, 0)
move_x(pos)
print(pos) // (0, 0, 0)
```

Чтобы изменить `vec3`, верните новое значение или запишите его в компонент.

## Функции как команды

Функцию удобно использовать как «команду»:

```aethryn
fn shoot(eye, direction, player) {
    let hit = physics.raycast(eye, direction, 100, player)
    if hit.hit {
        print("hit " + hit.entity.name)
    }
}

fn reload() {
    let need = 30 - ammo
    let take = min(need, reserve)
    ammo += take
    reserve -= take
}

fn begin_wave() {
    wave += 1
    for i in 0..2 + wave * 2 {
        spawn_enemy()
    }
}
```

## Функции не являются значениями

Нельзя сохранить функцию в переменную или передать как аргумент:

```aethryn
let f = shoot   // ошибка
```

Это не первоклассные функции, а именованные подпрограммы.

## Частые ошибки

### Забыт `return`

```aethryn
fn get_speed() {
    7.0   // значение вычислено, но не возвращено
}
```

Правильно:

```aethryn
fn get_speed() {
    return 7.0
}
```

### Изменение `let`

```aethryn
fn update_hp(health) {
    let value = health.hp
    value -= 10       // ошибка: value — константа
}
```

Исправление: `var value = health.hp`.

### Слишком глубокая рекурсия

```aethryn
fn forever(n) {
    return forever(n + 1)
}
```

Ошибка: maximum function call depth exceeded.

[← Назад: управление потоком](05-control-flow.md) · [Оглавление](README.md) · [Далее: сцены и сущности →](07-scenes-entities.md)
