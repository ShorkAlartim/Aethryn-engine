# Структура программы

[← Оглавление](README.md) · [Далее: значения и типы →](02-values-types.md)

`.ae`-файл состоит из объявлений верхнего уровня. Внутри них — обычные операторы.

## Полный скелет

```aethryn
app "Название игры"

config {
    width: 1280
    height: 720
    vsync: true
    ambient: 0.3
    gravity: vec3(0, -9.81, 0)
}

component Health {
    hp: 100
    max: 100
}

prefab Enemy {
    Transform { position: vec3(0, 0.9, 0) }
    Mesh { primitive: "cube", color: rgb(0.8, 0.2, 0.1) }
    Health { hp: 50 }
}

scene Main {
    camera: Camera {
        position: vec3(0, 4, 9)
        look_at: vec3(0, 1, 0)
        fov: 60
    }

    light: DirectionalLight {
        direction: vec3(-0.5, -1.0, -0.3)
        color: rgb(1.0, 0.95, 0.85)
        intensity: 1.0
    }

    entity Player {
        Transform { position: vec3(0, 1, 0) }
        Mesh { primitive: "cube" }
    }
}

let GRAVITY = -9.81
var score = 0

fn heal(entity, amount) {
    let health = entity.get("Health")
    if health == nil { return }
    health.hp += amount
}

on start {
    print("start")
}

on update(dt) {
    // ...
}
```

## Допустимые объявления верхнего уровня

| Объявление | Назначение |
|---|---|
| `app "Name"` | имя приложения и заголовок окна по умолчанию |
| `config { ... }` | настройки окна, света и гравитации |
| `component Name { ... }` | пользовательский компонент |
| `prefab Name { ... }` | шаблон сущности для `spawn` |
| `scene Name { ... }` | игровой мир |
| `fn name(...) { ... }` | глобальная функция |
| `on event(...) { ... }` | обработчик события |
| `let` / `var` / `const` | глобальная переменная |

Других объявлений верхнего уровня нет. Нельзя написать `if` или `while` прямо в корне файла.

## Порядок объявлений

Порядок не важен:

```aethryn
on start {
    heal(find("Player"), 20)
}

fn heal(entity, amount) {
    // ...
}

scene Main {
    // ...
}
```

Функции, префабы, компоненты и сцены сначала собираются парсером, затем используются.

## Комментарии

```aethryn
// однострочный

/*
   многострочный
*/
```

Блочные комментарии не вкладываются друг в друга.

## Точки с запятой и запятые

`;` в конце операторов необязательна:

```aethryn
let a = 1
let b = 2;
```

Запятые в полях компонентов и объектных литералах тоже можно опускать, если каждое поле начинается с новой строки:

```aethryn
Transform {
    position: vec3(0, 1, 0)
    rotation: vec3(0, 0, 0)
    scale: vec3(1, 1, 1)
}
```

В массивах и аргументах вызовов запятые обязательны:

```aethryn
let values = [1, 2, 3]
print(values[0], values[1], values[2])
```

## Имена

- Начинаются с буквы или `_`.
- Дальше — буквы, цифры, `_`.
- Регистр важен: `Player`, `player`, `PLAYER` — три разных имени.
- Некоторые слова зарезервированы: `scene`, `entity`, `component`, `prefab`, `fn`, `on`, `let`, `var`, `const`, `if`, `else`, `while`, `for`, `in`, `return`, `break`, `continue`, `true`, `false`, `nil`, `and`, `or`, `not`.

`camera` и `light` **не** зарезервированы как обычные идентификаторы: в сцене они распознаются по контексту, поэтому `camera.look_at(...)` работает как обращение к модулю.

## Минимальная программа

```aethryn
on start {
    print("hello")
}
```

Можно запустить без сцены: движок создаст пустой мир. Но для 3D-игры нужна хотя бы одна `scene`.

## Несколько сцен

```aethryn
scene Menu { /* ... */ }
scene Arena { /* ... */ }

on start {
    load_scene("Arena")
}
```

Первая объявленная сцена загружается автоматически. `load_scene` переключает мир, но не вызывает `on start` повторно.

## Чего нет

В языке нет:

- классов и наследования;
- `switch`;
- тернарного оператора `?:`;
- `do ... while`;
- `++` и `--`;
- замыканий и лямбд;
- строковой интерполяции;
- `null` (используйте `nil`).

[← Оглавление](README.md) · [Далее: значения и типы →](02-values-types.md)
