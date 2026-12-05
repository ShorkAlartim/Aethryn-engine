# Глобальные команды и функции

[← Назад: события](09-events.md) · [Оглавление](README.md) · [Далее: модули →](11-modules.md)

Эти функции доступны без точки: `print(...)`, `find(...)`, `vec3(...)`.

## Вывод и проверки

### `print(...)`

Печатает значения через пробел и переводит строку.

```aethryn
print("hello")
print("hp =", 100)
print(vec3(1, 2, 3))
```

Возвращает `nil`.

### `assert(condition, message?)`

Если условие ложное — runtime-ошибка.

```aethryn
assert(ammo >= 0, "ammo must not be negative")
assert(find("Player") != nil)
```

Используется в тестах и headless-прогонах.

### `type_of(value)` / `str(value)`

```aethryn
print(type_of(42))       // number
print(type_of(vec3(1,2,3))) // vec3
print(str(42))           // "42"
```

## Создание значений

### `vec3(x, y, z)`

```aethryn
vec3(1, 2, 3)
vec3(0)          // (0, 0, 0)
vec3(2.5)        // (2.5, 2.5, 2.5)
vec3(existing)   // копия
```

### `rgb(r, g, b)` / `rgba(r, g, b, a)`

```aethryn
rgb(1.0, 0.5, 0.2)
rgba(1.0, 0.5, 0.2, 0.5)
```

Компоненты — от 0 до 1.

## Поиск и создание сущностей

### `find(name)`

Возвращает `entity` или `nil`.

```aethryn
let player = find("Player")
if player == nil {
    print("not found")
}
```

### `find_all(name)`

Возвращает массив живых сущностей.

```aethryn
for enemy in find_all("Enemy") {
    print(enemy.name)
}
```

### `spawn(prefabName)`

Создаёт сущность из префаба. Если префаба нет — runtime-ошибка.

```aethryn
let bullet = spawn("Bullet")
bullet.get("Transform").position = vec3(0, 1.5, 0)
```

### `despawn(entity)`

Удаляет сущность.

```aethryn
despawn(bullet)
// эквивалент: bullet.destroy()
```

### `load_scene(name)`

Загружает сцену по имени. Мир очищается.

```aethryn
load_scene("Arena")
```

`on start` повторно не вызывается.

### `quit()`

Завершает игру.

```aethryn
if time.elapsed > 60.0 {
    quit()
}
```

## Пользовательские события

### `emit(name, ...args)`

Синхронно вызывает обработчики `on event` / `on name`.

```aethryn
emit("wave_cleared", wave, bonus)
```

```aethryn
on event("wave_cleared", waveNumber, bonus) {
    print("wave " + waveNumber)
}
```

## Случайные числа

```aethryn
random()          // [0, 1)
random(100)       // [0, 100)
random(5, 15)     // [5, 15)
```

```aethryn
let x = random(-4, 4)
let angle = random(0, 6.283185)
```

Если `max < min`, значения меняются местами.

## Математика

```aethryn
sin(x)
cos(x)
tan(x)
sqrt(x)
abs(x)
floor(x)
ceil(x)
round(x)
sign(x)
pow(a, b)
atan2(y, x)
min(a, b)
max(a, b)
radians(degrees)
degrees(radians)
```

```aethryn
let yawRad = radians(yaw)
let x = cos(yawRad) * radius
let speed = clamp(distanceToPlayer, 0, 20)
```

### `lerp(a, b, t)` и `clamp(x, min, max)`

```aethryn
lerp(0, 100, 0.5)       // 50
lerp(vec3(0,0,0), vec3(10,0,0), 0.25)
clamp(health, 0, 100)
```

## Векторная математика

```aethryn
length(v)
normalize(v)
dot(a, b)
cross(a, b)
distance(a, b)
```

```aethryn
let dir = normalize(player.position - enemy.position)
let dist = distance(player.position, enemy.position)
```

## Модуль `math`

Те же математические функции доступны через `math`:

```aethryn
math.sin(x)
math.sqrt(16)
math.normalize(v)
math.random(10)
```

Полный список: `sin`, `cos`, `tan`, `sqrt`, `abs`, `floor`, `ceil`, `round`,
`sign`, `radians`, `degrees`, `pow`, `atan2`, `min`, `max`, `lerp`, `clamp`,
`length`, `normalize`, `dot`, `cross`, `distance`, `random`.

## Таблица возвращаемых значений

| Функция | Возвращает |
|---|---|
| `print` | `nil` |
| `assert` | `nil` или ошибка |
| `vec3` | `vec3` |
| `rgb` / `rgba` | `color` |
| `find` | `entity` / `nil` |
| `find_all` | `array` |
| `spawn` | `entity` |
| `despawn` | `nil` |
| `load_scene` | `true` |
| `quit` | `nil` |
| `emit` | `nil` |
| `random` | `number` |
| `sin`…`degrees` | `number` |
| `lerp` | `number` / `vec3` |
| `clamp` | `number` |
| `length` | `number` |
| `normalize` | `vec3` |
| `dot` | `number` |
| `cross` | `vec3` |
| `distance` | `number` |
| `type_of` / `str` | `string` |

## Частые ошибки

### Неизвестная функция

```aethryn
prnt("hello")   // unknown function 'prnt'
```

### Неверный тип аргумента

```aethryn
find(42)        // find expects a string, got number
```

### Слишком мало аргументов

```aethryn
lerp(0, 1)      // lerp expects more arguments
```

### Вызов метода у `nil`

```aethryn
let player = find("Player")
player.get("Transform")   // ошибка, если player == nil
```

Проверяйте:

```aethryn
if player != nil {
    player.get("Transform")
}
```

[← Назад: события](09-events.md) · [Оглавление](README.md) · [Далее: модули →](11-modules.md)
