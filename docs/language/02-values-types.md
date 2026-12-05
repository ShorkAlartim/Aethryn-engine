# Значения и типы

[← Назад: структура программы](01-program-structure.md) · [Оглавление](README.md) · [Далее: переменные →](03-variables-scopes.md)

AETHRYN — динамический язык: тип значения известен во время выполнения. Переменная может хранить любое значение.

## Обзор типов

| Тип | Литерал / создание | Пример |
|---|---|---|
| `nil` | `nil` | `nil` |
| `bool` | `true`, `false` | `isReady` |
| `number` | число | `42`, `3.14`, `-0.5`, `1e-3` |
| `string` | строка | `"hello"`, `'text'` |
| `vec3` | `vec3(...)` | `vec3(1, 2, 3)` |
| `color` | `rgb(...)`, `rgba(...)` | `rgb(0.2, 0.8, 1.0)` |
| `array` | `[...]` | `[1, 2, 3]` |
| `object` | `{ ... }` | `{ hp: 100, name: "hero" }` |
| `entity` | `find`, `spawn`, `find_all[i]` | дескриптор сущности |
| `component` | `entity.get("...")` | дескриптор компонента |

Проверить тип:

```aethryn
print(type_of(42))        // number
print(type_of("text"))    // string
print(type_of(nil))       // nil
print(type_of(vec3(1,2,3))) // vec3
```

## `nil`

`nil` означает «нет значения».

```aethryn
let player = find("Player")
if player == nil {
    print("Player not found")
    return
}
```

- слова `null` нет;
- отсутствующий ключ объекта возвращает `nil`;
- `find` возвращает `nil`, если сущность не найдена;
- `entity.get` возвращает `nil`, если компонента нет.

## Числа

Все числа — `double`.

```aethryn
let a = 10
let b = 3.5
let c = -0.25
let d = 1e-3
let e = 2.5e2
```

Деление на ноль — runtime-ошибка. Для целых значений используйте `floor`, `ceil`, `round`.

## Строки

Одинарные и двойные кавычки работают одинаково.

```aethryn
let a = "hello"
let b = 'world'
print(a + ", " + b)

print(a.length)   // 5
print(a[0])       // h
```

Escape-последовательности:

| Запись | Значение |
|---|---|
| `\n` | новая строка |
| `\t` | табуляция |
| `\r` | возврат каретки |
| `\\` | обратный слэш |
| `\"` | кавычка |
| `\'` | одинарная кавычка |
| `\0` | нулевой символ |

Конкатенация:

```aethryn
print("score = " + 100)
print(100 + " points")
```

Если хотя бы один операнд `+` — строка, результат строка.

## `vec3`

```aethryn
let zero = vec3(0)          // (0, 0, 0)
let all = vec3(2.5)         // (2.5, 2.5, 2.5)
let v = vec3(1, 2, 3)
let copy = vec3(v)          // копия
```

Доступ к компонентам:

```aethryn
print(v.x, v.y, v.z)
v.y = 10.0
```

Векторные операции:

```aethryn
let a = vec3(1, 0, 0)
let b = vec3(0, 1, 0)

print(a + b)
print(a - b)
print(a * 2)
print(a / 2)
print(a * b)                  // покомпонентно
print(dot(a, b))              // 0
print(cross(a, b))            // (0, 0, 1)
print(length(a))              // 1
print(normalize(vec3(3, 0, 0))) // (1, 0, 0)
print(distance(a, b))
```

## `color`

```aethryn
let c1 = rgb(1.0, 0.5, 0.2)
let c2 = rgba(1.0, 0.5, 0.2, 0.5)
print(c1.r, c1.g, c1.b, c1.a)
```

Компоненты: `r`, `g`, `b`, `a` от 0 до 1.

`color * number` затемняет/усиливает цвет. Альфа-канал в `Mesh.color` пока игнорируется рендером.

## Массивы

```aethryn
let numbers = [1, 2, 3]
let mixed = [1, "two", vec3(3, 0, 0), nil]

print(numbers[0])
print(numbers.length)

numbers[0] = 10
numbers[-1] = 99       // последний элемент
```

- индексация с 0;
- отрицательный индекс считается с конца;
- выход за границы — runtime-ошибка;
- массив можно перебирать через `for ... in`.

## Объекты

```aethryn
let player = {
    name: "Alex",
    hp: 100,
    pos: vec3(0, 1, 0)
}

print(player.name)
print(player["hp"])
player.hp -= 10
player.pos.y = 5
```

- ключи — строки (в литерале можно писать без кавычек);
- доступ через `.key` или `["key"]`;
- отсутствующий ключ возвращает `nil`;
- в объект можно добавить новый ключ присваиванием.

## Сущности и компоненты

```aethryn
let player = find("Player")          // entity или nil
let transform = player.get("Transform") // component или nil

print(player.name)
print(player.id)
print(transform.position)
```

Это не обычные объекты: `entity` — дескриптор сущности мира, `component` — дескриптор компонента. Подробно: [сцены и сущности](07-scenes-entities.md), [компоненты](08-components.md).

## Копирование и ссылки

`number`, `bool`, `string`, `vec3`, `color` — значимые типы: при присваивании копируются.

```aethryn
let a = vec3(1, 2, 3)
let b = a
b.x = 100
print(a.x) // 1
```

`array` и `object` — ссылочные: две переменные могут указывать на один контейнер.

```aethryn
let a = [1, 2, 3]
let b = a
b[0] = 100
print(a[0]) // 100
```

Это важно для компонентов и вложенных объектов.

## Приведение типов

Автоматических приведений почти нет. Исключения:

- `+` со строкой превращает второй операнд в строку;
- поля компонентов принимают любое значение, но физика/рендер ожидают правильный тип.

Явно:

```aethryn
print(str(42))
print(type_of(42))
```

Функций `int()`/`float()` нет. Для округления используйте `floor`, `ceil`, `round`.

[← Назад: структура программы](01-program-structure.md) · [Оглавление](README.md) · [Далее: переменные →](03-variables-scopes.md)
