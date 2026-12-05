# Компоненты

[← Назад: сцены и сущности](07-scenes-entities.md) · [Оглавление](README.md) · [Далее: события →](09-events.md)

Компонент — набор полей, прикреплённый к сущности. Компоненты бывают встроенные и пользовательские.

## Встроенные компоненты

### `Transform`

Положение, поворот и масштаб.

```aethryn
Transform {
    position: vec3(0, 1, 0)
    rotation: vec3(0, 45, 0)   // градусы
    scale: vec3(1, 1, 1)
}
```

| Поле | Тип | По умолчанию |
|---|---|---|
| `position` | vec3 | `(0, 0, 0)` |
| `rotation` | vec3 | `(0, 0, 0)` |
| `scale` | vec3 | `(1, 1, 1)` |

`rotation` используется рендером. Физика не вращает тела и считает коллайдеры осевыми.

Порядок поворота: `Ry * Rx * Rz` (yaw, pitch, roll).

### `Rigidbody`

```aethryn
Rigidbody {
    type: "dynamic"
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
| `type` | string | `"static"` | `"static"`, `"dynamic"`, `"kinematic"` |
| `mass` | number | `1.0` | масса dynamic-тела |
| `velocity` | vec3 | `(0, 0, 0)` | линейная скорость |
| `gravity` | bool | `true` | применять гравитацию |
| `restitution` | number | `0.1` | упругость 0…1 |
| `friction` | number | `0.6` | трение 0…1 |
| `damping` | number | `0.0` | затухание скорости |

`dynamic` — двигается физикой.
`static` — неподвижно.
`kinematic` — не получает гравитацию и импульсы, но сталкивается; двигайте через `Transform`.

### `Collider`

```aethryn
Collider {
    shape: "box"          // "box" | "sphere" | "slope" | "obb" | "mesh" | "hull"
    size: vec3(1, 1, 1)
    radius: 0.5
    offset: vec3(0, 0, 0)
    direction: "north"    // для slope
    axis_x: vec3(1, 0, 0) // obb: локальные оси
    axis_y: vec3(0, 1, 0)
    axis_z: vec3(0, 0, 1)
    asset: ""             // mesh: путь к .obj или .aemesh
    friction: -1.0
    side_friction: 0.0
    trigger: false
    enabled: true
}
```

| Поле | Тип | По умолчанию |
|---|---|---|
| `shape` | string | `"box"` (`"box"`, `"sphere"`, `"slope"`, `"obb"`, `"mesh"`, `"hull"`) |
| `direction` | string | `"north"` | подъём slope: `north`, `south`, `east`, `west` |
| `size` | vec3 | `(1, 1, 1)` |
| `radius` | number | `0.5` |
| `offset` | vec3 | `(0, 0, 0)` |
| `asset` | string | `""` | путь к мешу для `shape: "mesh"` |
| `friction` | number | `-1.0` | переопределяет `Rigidbody.friction`; `-1` — не переопределять |
| `side_friction` | number | `0.0` | трение боковых граней (горизонтальная нормаль) |
| `trigger` | bool | `false` |
| `enabled` | bool | `true` |

Размеры умножаются на `Transform.scale`:

```aethryn
// физический размер 20 × 1 × 20
Transform { scale: vec3(20, 1, 20) }
Collider { shape: "box", size: vec3(1, 1, 1) }
```

```aethryn
// физический радиус 1.0
Transform { scale: vec3(2, 2, 2) }
Collider { shape: "sphere", radius: 0.5 }
```

`trigger: true` — не расталкивает тела, а вызывает `on trigger(a, b)`.

`shape: "mesh"` — точная коллизия по треугольникам OBJ. Если `asset`
пустой, берётся `Model.path`. Подходит для объектов любой формы, но
сохраняет полости исходной модели.

`shape: "hull"` — выпуклая оболочка объекта. Если `asset` пустой, берётся
`Model.path`. Объект становится одним цельным выпуклым телом без полостей
и без конфликтов на стыках треугольников. Это лучший вариант для коллизий
карты: кубов, рамок, пандусов и неровных деталей.

`shape: "slope"` — наклонная поверхность. Направление подъёма задаётся
`direction`: `north` (−Z), `south` (+Z), `east` (+X), `west` (−X). Склоны
проходимы для игрока и врагов, A* считает их проходимыми.

Трение:

- `side_friction` используется, когда нормаль контакта горизонтальная (боковые грани);
- по умолчанию `side_friction: 0.0`, поэтому боковые грани не тормозят;
- верх/низ используют `friction`;
- `Collider.friction` переопределяет `Rigidbody.friction` для этого объекта;
- у стен в FPS стоит `friction: 0.0`, поэтому они не тормозят вообще.

### `Mesh`

```aethryn
Mesh {
    primitive: "cube"
    asset: ""
    texture: ""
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

Примитивы:

```aethryn
"cube"
"sphere"
"plane"
"cylinder"
```

Если `asset` не пустой, используется файл `.obj` или `.aemesh`; иначе — `primitive`.

```aethryn
Mesh { asset: "assets/pyramid.obj", texture: "assets/checker.png", color: rgb(1, 1, 1) }
```

### `Model`

```aethryn
Model {
    path: "assets/statue.obj"
    texture: "assets/statue.png"
    color: rgb(1, 1, 1)
    visible: true
}
```

`Model` — визуальный компонент для внешней модели. `path` указывает на `.obj`
или `.aemesh`, `texture` — на PNG/JPG. Пустой `path` ничего не рисует.

```aethryn
entity Statue {
    Transform { position: vec3(0, 0, 0), scale: vec3(1.5, 1.5, 1.5) }
    Model { path: "assets/statue.obj", texture: "assets/statue.png" }
}
```

Альфа-канал цвета и текстуры пока не используется рендером.

## Пользовательские компоненты

```aethryn
component Health {
    hp: 100
    max: 100
    regen: 1.5
}

component Enemy {
    speed: 2.4
    damage: 9
    attackRange: 1.8
    attackTimer: 0.0
    avoidTimer: 0.0
    avoidSign: 1.0
}
```

Значения по умолчанию вычисляются при загрузке программы. В экземпляре можно переопределить поля:

```aethryn
entity Orc {
    Transform { position: vec3(4, 0.9, -3) }
    Mesh { primitive: "cube", color: rgb(0.6, 0.2, 0.1) }
    Health { hp: 150 }
    Enemy { speed: 2.0, damage: 14 }
}
```

## Доступ к компонентам

```aethryn
let health = player.get("Health")   // component или nil
if health != nil {
    health.hp -= 10
}

if player.has("Health") {
    print("has health")
}

let newHealth = player.add("Health") // с дефолтными полями
player.remove("Health")
```

Правила:

- `get` отсутствующего компонента → `nil`;
- `has` → bool;
- `add` уже существующего компонента применяет значения по умолчанию только для отсутствующих полей (существующие сохраняются);
- `remove` → bool, удалось ли удалить;
- при присваивании поля компонента поле должно существовать.

```aethryn
let transform = player.get("Transform")
transform.position = vec3(0, 3, 0)   // ok
transform.pos = vec3(0, 3, 0)        // ошибка: нет поля 'pos'
```

## Поля и вложенные значения

```aethryn
let rb = player.get("Rigidbody")
rb.velocity.z = -7.0
print(rb.velocity)

let mesh = player.get("Mesh")
mesh.color = rgb(1.0, 0.2, 0.2)
mesh.visible = false
```

Для `vec3` и `color` изменение вложенного поля записывается обратно в компонент.

## Компоненты и физика

Минимальный физический объект:

```aethryn
entity Ball {
    Transform { position: vec3(0, 3, 0) }
    Rigidbody { type: "dynamic", mass: 1.0 }
    Collider { shape: "sphere", radius: 0.5 }
}
```

Если нужен только триггер:

```aethryn
entity Zone {
    Transform { position: vec3(0, 1.5, 0), scale: vec3(3, 3, 3) }
    Collider { shape: "box", size: vec3(1, 1, 1), trigger: true }
}
```

Если нужен только визуальный объект:

```aethryn
entity Prop {
    Transform { position: vec3(0, 1, 0) }
    Mesh { primitive: "cylinder" }
}
```

## Порядок полей

Поля можно перечислять в любом порядке:

```aethryn
Transform {
    scale: vec3(2, 2, 2)
    position: vec3(0, 1, 0)
}
```

Компоненты на сущности тоже можно писать в любом порядке.

## Чего нет

- наследования компонентов;
- компонентов с методами, определяемыми в DSL;
- массивов компонентов;
- вложенных сущностей (иерархии);
- вращательной физики.

Методы встроенных компонентов описаны в [12-methods.md](12-methods.md).

[← Назад: сцены и сущности](07-scenes-entities.md) · [Оглавление](README.md) · [Далее: события →](09-events.md)
