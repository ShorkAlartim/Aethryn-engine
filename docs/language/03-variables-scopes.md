# Переменные и области видимости

[← Назад: значения и типы](02-values-types.md) · [Оглавление](README.md) · [Далее: операторы →](04-operators.md)

## Объявление

```aethryn
let answer = 42       // константа
var score = 0         // изменяемая
const MAX_HP = 100    // синоним let
```

| Ключевое слово | Можно переприсваивать | Где используется |
|---|---|---|
| `let` | нет | локально и глобально |
| `const` | нет | синоним `let` |
| `var` | да | локально и глобально |

```aethryn
var score = 0
score = 10
score += 5
```

```aethryn
let x = 1
x = 2   // runtime-ошибка: cannot assign to constant 'x'
```

Важно: `let` — **не** «переменная, как в JS». В AETHRYN это константа. Если значение меняется — пишите `var`.

## Глобальные переменные

Объявляются на верхнем уровне файла:

```aethryn
var score = 0
var wave = 1
let MAX_HP = 100
```

Они видны во всех функциях и обработчиках:

```aethryn
on update(dt) {
    score += 1
}
```

Глобальные `let`/`const` изменить нельзя.

## Локальные переменные

```aethryn
on update(dt) {
    let speed = 7.0
    var move = vec3(0, 0, 0)

    if input.key("W") {
        move.z = -1
    }

    if length(move) > 0 {
        move = normalize(move) * speed
    }
}
```

## Области видимости

Блок `{ ... }` создаёт новую область:

```aethryn
let value = 10

{
    let value = 20
    print(value) // 20
}

print(value) // 10
```

Внутренняя переменная может затенять внешнюю.

```aethryn
var hp = 100

if hp > 0 {
    let message = "alive"
    print(message)
}

// print(message) — ошибка, message здесь уже не существует
```

## Параметры функций

Параметры — локальные переменные функции:

```aethryn
fn damage(entity, amount) {
    let health = entity.get("Health")
    if health == nil { return }
    health.hp -= amount
}
```

`entity` и `amount` не видны снаружи.

## Присваивание

Обычное:

```aethryn
score = 10
hp = hp - 1
```

Составное:

```aethryn
score += 5
score -= 2
score *= 2
score /= 2
score %= 3
```

Работает для чисел, `vec3` и строк (где операция определена):

```aethryn
var v = vec3(1, 0, 0)
v += vec3(0, 1, 0)   // (1, 1, 0)

var s = "hello"
s += " world"
```

## Присваивание полям

```aethryn
let player = find("Player")
let transform = player.get("Transform")

transform.position = vec3(0, 5, 0)
transform.position.y = 10.0
transform.rotation.y += 45.0
```

Цепочка `transform.position.y` работает так:

1. читается `position`;
2. меняется `y`;
3. новое значение записывается обратно в компонент.

Для полей компонентов поле должно существовать. Опечатка:

```aethryn
transform.pos = vec3(0, 1, 0) // ошибка: component 'Transform' has no field 'pos'
```

## Присваивание элементам массива

```aethryn
let values = [1, 2, 3]
values[0] = 10
values[-1] = 30
```

Индекс вне диапазона — runtime-ошибка.

## Присваивание ключам объекта

```aethryn
let data = { hp: 100 }
data.hp = 50
data["name"] = "player"   // можно добавить новый ключ
```

## Порядок инициализации

Глобальные `let/var` выполняются сверху вниз:

```aethryn
var a = 1
var b = a + 1   // b = 2
```

Не используйте переменную до объявления:

```aethryn
print(x)  // ошибка
var x = 1
```

## Частые ошибки

### `let` вместо `var`

```aethryn
let frames = 0
on update(dt) {
    frames += 1   // ошибка
}
```

Исправление:

```aethryn
var frames = 0
```

### Затенение

```aethryn
var score = 0
on update(dt) {
    let score = 10   // локальная, глобальная не меняется
    score += 1
}
```

### Изменение константы

```aethryn
const SPEED = 5
SPEED = 6   // ошибка
```

[← Назад: значения и типы](02-values-types.md) · [Оглавление](README.md) · [Далее: операторы →](04-operators.md)
