# Сцены и сущности

[← Назад: функции](06-functions.md) · [Оглавление](README.md) · [Далее: компоненты →](08-components.md)

## Сцена

```aethryn
scene Main {
    camera: Camera {
        position: vec3(0, 4, 9)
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

Первая объявленная сцена загружается автоматически при старте.

### Include

Код можно вынести в отдельный файл и подключить:

```aethryn
include "map/map_parts.ae"
```

- Путь разрешается относительно файла, в котором написан `include`.
- Include работает внутри сцены: подключённый файл может содержать
  `entity`, `prefab` или другие фрагменты сцены.
- Include раскрывается до парсинга, поэтому работает в `run`, `check`,
  `build` и `obfuscate`.
- Вложенные include поддерживаются, но ограничены глубиной 32.
- Циклические include дают ошибку.

Пример:

```aethryn
scene Arena {
    camera: Camera { position: vec3(0, 5, 10) look_at: vec3(0, 0, 0) }
    include "map/map_parts.ae"
}
```

### Поля камеры

| Поле | Тип | По умолчанию |
|---|---|---|
| `position` | vec3 | `(0, 4, 10)` |
| `look_at` / `target` | vec3 | `(0, 1, 0)` |
| `fov` | number | `60` |
| `near` | number | `0.1` |
| `far` | number | `500` |

### Поля света

| Поле | Тип | По умолчанию |
|---|---|---|
| `direction` | vec3 | `(-0.45, -1, -0.35)` |
| `color` | color | почти белый |
| `intensity` | number | `1.0` |

Камера и свет необязательны.

## Сущность

```aethryn
entity Player {
    Transform { position: vec3(0, 1, 0) }
    Mesh { primitive: "sphere", color: rgb(0.2, 0.8, 1.0) }
    Rigidbody { type: "dynamic", mass: 1.0 }
    Collider { shape: "sphere", radius: 0.5 }
}
```

Имя сущности — строка. Имена не обязаны быть уникальными.

### Доступ к сущностям

```aethryn
let player = find("Player")        // первая живая или nil
let all = find_all("Player")       // массив

if player != nil {
    print(player.name)
    print(player.id)
    print(player.alive)
}
```

- `find` возвращает `nil`, если ничего не найдено;
- `find_all` возвращает массив (возможно пустой);
- удалённые сущности не находятся.

### Создание и удаление

```aethryn
let bullet = spawn("Bullet")
bullet.get("Transform").position = vec3(0, 1.5, 0)
```

```aethryn
bullet.destroy()
despawn(bullet)
```

`destroy`/`despawn` помечают сущность удалённой; окончательно она исчезает в конце текущего обработчика.

## Префабы

```aethryn
prefab Bullet {
    Transform { position: vec3(0, 0, 0), scale: vec3(0.2, 0.2, 0.2) }
    Mesh { primitive: "sphere", color: rgb(1.0, 0.8, 0.2) }
    Rigidbody { type: "dynamic", mass: 0.2, gravity: false }
    Collider { shape: "sphere", radius: 0.5 }
}
```

`spawn("Bullet")` создаёт сущность с именем `Bullet`.

Поля префаба вычисляются в момент спавна, поэтому можно использовать `random()`:

```aethryn
fn spawn_enemy() {
    let enemy = spawn("Enemy")
    let angle = random(0, 6.283185)
    enemy.get("Transform").position = vec3(cos(angle) * 15, 0.9, sin(angle) * 15)
}
```

## Несколько сцен

```aethryn
scene Menu {
    camera: Camera { position: vec3(0, 2, 5), look_at: vec3(0, 1, 0) }
}

scene Arena {
    camera: Camera { position: vec3(0, 4, 10), look_at: vec3(0, 1, 0) }
    // ...
}

on start {
    load_scene("Arena")
}
```

`load_scene("Name")`:

- очищает мир;
- заново создаёт сущности сцены;
- сбрасывает камеру и свет к значениям из сцены;
- **не вызывает `on start` повторно**.

После `load_scene` старые дескрипторы сущностей становятся недействительными.

## Жизненный цикл

```text
Загрузка программы
  → первая сцена
  → on start
  → on update(1/60)
  → физика
  → on collision / on trigger
  → рендер
  → ...
  → on quit (при закрытии окна)
```

`spawn` и `destroy` можно вызывать в любой момент обработчика.

## Имена и поиск

```aethryn
let enemies = find_all("Enemy")
for enemy in enemies {
    print(enemy.name, enemy.id)
}
```

Если нужно различать врагов, используйте пользовательский компонент:

```aethryn
component Enemy {
    kind: "grunt"
}
```

```aethryn
for enemy in find_all("Enemy") {
    let ai = enemy.get("Enemy")
    if ai.kind == "boss" {
        print("boss found")
    }
}
```

## Связь с физикой

Сущность участвует в физике, если у неё есть:

- `Transform`;
- `Collider`;
- для движения — `Rigidbody`.

```aethryn
entity Crate {
    Transform { position: vec3(0, 1, 0) }
    Mesh { primitive: "cube" }
    Rigidbody { type: "dynamic", mass: 10.0 }
    Collider { shape: "box", size: vec3(1, 1, 1) }
}
```

Без `Collider` сущность не сталкивается. Без `Rigidbody` коллайдер считается статическим.

## Частые ошибки

### Опечатка в имени

```aethryn
let player = find("Plyer") // nil
```

### Забыли `spawn`

```aethryn
let enemy = find("Enemy") // nil, если сцена не создала Enemy
```

### Использование старого дескриптора после `load_scene`

```aethryn
let old = find("Player")
load_scene("Arena")
old.get("Transform") // ошибка: entity no longer exists
```

[← Назад: функции](06-functions.md) · [Оглавление](README.md) · [Далее: компоненты →](08-components.md)
