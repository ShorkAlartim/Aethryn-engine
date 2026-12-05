# `app` и `config`

[← Назад: методы](12-methods.md) · [Оглавление](README.md) · [Далее: ошибки и отладка →](14-errors-debug.md)

## `app`

```aethryn
app "Aethryn: Breach"
```

Задаёт имя приложения. Если в `config` не указан `title`, это имя станет заголовком окна.

`app` необязателен.

## `config`

```aethryn
config {
    width: 1280
    height: 720
    title: "Aethryn: Breach"
    vsync: true
    resizable: true
    escape_quits: false
    always_on_top: false
    show_stats: false
    clear_color: rgb(0.055, 0.065, 0.095)
    ambient: 0.42
    gravity: vec3(0, -18.0, 0)
}
```

### Поля

| Поле | Тип | По умолчанию | Значение |
|---|---|---|---|
| `width` | number | `1280` | ширина окна, 320…7680 |
| `height` | number | `720` | высота окна, 240…4320 |
| `title` | string | `app` или `Aethryn` | заголовок |
| `vsync` | bool | `true` | вертикальная синхронизация |
| `resizable` | bool | `true` | изменение размера окна |
| `escape_quits` | bool | `false` | закрывать по Escape |
| `always_on_top` | bool | `false` | окно поверх других |
| `show_stats` | bool | `false` | FPS в заголовке |
| `clear_color` | color | тёмно-синий | цвет фона |
| `ambient` | number | `0.30` | ambient-освещение |
| `gravity` | vec3 | `(0, -9.81, 0)` | гравитация мира |

Неизвестный ключ — ошибка загрузки.

### Пример «тёмная арена»

```aethryn
config {
    width: 1280
    height: 720
    vsync: true
    clear_color: rgb(0.035, 0.045, 0.075)
    ambient: 0.30
    gravity: vec3(0, -18.0, 0)
}
```

### Пример окна поверх других

Удобно для отладки поверх IDE:

```aethryn
config {
    always_on_top: true
}
```

## Где применяется `config`

`config` читается при запуске программы, до открытия окна.

- `width`/`height` — размер окна;
- `vsync` — ограничение FPS;
- `gravity` — передаётся в физику;
- `ambient` — в рендер;
- `clear_color` — цвет очистки экрана;
- `title` — заголовок.

Из DSL `config` напрямую не меняется. Гравитацию можно менять в рантайме:

```aethryn
physics.set_gravity(vec3(0, -3.0, 0))
```

## `app` vs `config.title`

```aethryn
app "My Game"

config {
    title: "My Game — Level 1"
}
```

Заголовок будет `My Game — Level 1`. Если `title` не указан, используется значение `app`.

## Что не является `config`

Это не настройки игрового баланса. Здоровье, патроны и скорость игрока лучше держать в обычных глобальных переменных:

```aethryn
var health = 100.0
var ammo = 30
var playerSpeed = 7.0
```

## Частые ошибки

### Неизвестный ключ

```aethryn
config {
    widht: 1280   // ошибка: unknown config key 'widht'
}
```

### Строка вместо числа

```aethryn
config {
    width: "1280"   // ошибка типа
}
```

### Слишком маленькое окно

Значения обрезаются до допустимых границ (320×240 минимум).

[← Назад: методы](12-methods.md) · [Оглавление](README.md) · [Далее: ошибки и отладка →](14-errors-debug.md)
