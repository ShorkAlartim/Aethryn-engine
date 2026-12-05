# Методы сущностей и компонентов

[← Назад: модули](11-modules.md) · [Оглавление](README.md) · [Далее: app и config →](13-config-app.md)

## Сущность

```aethryn
let player = find("Player")
```

### Свойства

| Свойство | Тип | Описание |
|---|---|---|
| `name` | string | имя |
| `id` | number | уникальный id |
| `alive` | bool | жива ли |

```aethryn
print(player.name, player.id, player.alive)
```

### Методы

| Метод | Результат | Описание |
|---|---|---|
| `get("Component")` | component / nil | получить компонент |
| `has("Component")` | bool | есть ли компонент |
| `add("Component")` | component | добавить с дефолтными полями |
| `remove("Component")` | bool | удалить |
| `destroy()` | nil | удалить сущность |
| `set_name("Name")` | nil | переименовать |

```aethryn
let health = player.get("Health")
if health == nil {
    health = player.add("Health")
}

if player.has("Health") {
    print("hp = ", health.hp)
}

player.set_name("Hero")
player.remove("Enemy")
player.destroy()
```

## `Transform`

```aethryn
let t = player.get("Transform")
```

### Поля

```aethryn
t.position
t.rotation
t.scale
```

### Методы

| Метод | Описание |
|---|---|
| `translate(v)` | `position += v` |
| `rotate(v)` | `rotation += v` (градусы) |
| `look_at(point)` | повернуть на точку |
| `position()` | вернуть vec3 позиции |
| `rotation()` | вернуть vec3 поворота |

```aethryn
t.translate(vec3(0, 0, -1))
t.rotate(vec3(0, 45, 0))
t.look_at(camera.position)
```

`look_at` полезен для врагов, которые должны смотреть на игрока:

```aethryn
enemy.get("Transform").look_at(player.get("Transform").position)
```

## `Rigidbody`

```aethryn
let rb = player.get("Rigidbody")
```

### Поля

```aethryn
rb.type
rb.mass
rb.velocity
rb.gravity
rb.restitution
rb.friction
rb.damping
```

### Методы

| Метод | Описание |
|---|---|
| `apply_impulse(v)` | `velocity += v / mass` |
| `apply_force(v)` | `velocity += v / mass * dt` |
| `set_velocity(v)` | установить скорость |
| `velocity()` | вернуть vec3 скорости |
| `stop()` | обнулить скорость |

```aethryn
rb.apply_impulse(vec3(0, 6, 0))    // прыжок
rb.set_velocity(vec3(0, 0, -20))   // выстрел
rb.stop()
```

### Прямое изменение скорости

```aethryn
rb.velocity.x = 7.0
rb.velocity.z = -7.0
if input.pressed("Space") {
    rb.velocity.y = 6.5
}
```

Для динамического тела физика читает `velocity` каждый шаг.

## `Collider`

```aethryn
let col = player.get("Collider")
```

### Поля

```aethryn
col.shape       // "box" | "sphere"
col.size
col.radius
col.offset
col.trigger
col.enabled
```

### Метод

| Метод | Описание |
|---|---|
| `shape()` | вернуть строку формы |

```aethryn
col.trigger = true
col.enabled = false
```

## `Mesh`

```aethryn
let mesh = player.get("Mesh")
```

### Поля

```aethryn
mesh.primitive
mesh.asset
mesh.color
mesh.visible
```

### Метод

| Метод | Описание |
|---|---|
| `set_color(color)` | установить цвет |

```aethryn
mesh.set_color(rgb(1.0, 0.2, 0.2))
mesh.visible = false
```

## Пользовательские компоненты

Методов у них нет, только поля:

```aethryn
let ai = enemy.get("Enemy")
ai.attackTimer = 0.8
ai.speed += 0.2

let health = enemy.get("Health")
health.hp -= 40
```

Поле должно быть объявлено в `component` и присутствовать в шаблоне.

## Смешивание

```aethryn
let player = find("Player")
let t = player.get("Transform")
let rb = player.get("Rigidbody")

t.position = vec3(0, 0.9, 0)
rb.velocity = vec3(0, 0, -5)

camera.move_to(t.position + vec3(0, 0.55, 0))
```

## Проверка на `nil`

Почти все методы требуют существующий объект:

```aethryn
let player = find("Player")
if player == nil { return }

let rb = player.get("Rigidbody")
if rb == nil { return }

rb.apply_impulse(vec3(0, 5, 0))
```

## Частые ошибки

### Компонент не существует

```aethryn
player.get("Health").hp = 10   // ошибка, если Health нет
```

Правильно:

```aethryn
let health = player.get("Health")
if health == nil {
    health = player.add("Health")
}
health.hp = 10
```

### Опечатка в поле

```aethryn
transform.pos = vec3(0, 1, 0) // нет поля 'pos'
```

### Вызов метода у сущности, которой уже нет

```aethryn
enemy.destroy()
enemy.get("Transform") // entity no longer exists
```

### Изменение копии `vec3`

```aethryn
let pos = player.get("Transform").position
pos.y = 10
// компонент не изменится: pos — копия
```

Правильно:

```aethryn
player.get("Transform").position.y = 10
```

[← Назад: модули](11-modules.md) · [Оглавление](README.md) · [Далее: app и config →](13-config-app.md)
