# Примеры AETHRYN

Все примеры запускаются из корня репозитория:

```bash
./build/aethryn run examples/hello_world.ae
```

Для примеров с ассетами путь `assets/...` разрешается относительно `.ae`-файла.

---

## `hello_world.ae`

Минимальная 3D-сцена:

- земля;
- динамический куб, который падает и вращается;
- статическая сфера.

Что показывает: `scene`, `entity`, `Transform`, `Mesh`, `Rigidbody`, `Collider`, `on start`, `on update`.

```bash
./build/aethryn run examples/hello_world.ae
```

---

## `physics_playground.ae`

Песочница с гравитацией, стенами и шарами.

- `Space` — создать новый шар;
- `R` — перезагрузить сцену;
- камера медленно облетает арену.

Что показывает: префабы, `spawn`, `random`, импульсы, `camera.orbit`, `time.elapsed`, `find_all`, `for`, удаление упавших объектов.

```bash
./build/aethryn run examples/physics_playground.ae
```

---

## `fps_controller.ae`

Управление персонажем от третьего лица.

- `WASD` — движение;
- `Space` — прыжок;
- камера следует за игроком.

Что показывает: динамическое тело, установку скорости, `camera.move_to`, `camera.look_at`, платформу и препятствия.

```bash
./build/aethryn run examples/fps_controller.ae
```

---

## `prefab_spawner.ae`

Спавн кирпичей из префаба.

- `Space` — добавить кирпич;
- камера облетает сцену;
- кирпичи, упавшие ниже `y = -15`, удаляются.

Что показывает: `prefab`, `for i in 0..4`, `find_all`, массив `.length`, `entity.destroy`, `world`-подобную логику.

```bash
./build/aethryn run examples/prefab_spawner.ae
```

---

## `trigger_demo.ae`

Триггеры и пользовательские события.

- `WASD` — двигать сферу;
- `Space` — прыжок;
- при входе в зону срабатывает `on trigger`, зона меняет цвет, затем вызывается `emit("zone_enter", ...)`.

Что показывает: `trigger: true`, `on trigger`, `on collision`, `on event`, `emit`, `Mesh.set_color`.

```bash
./build/aethryn run examples/trigger_demo.ae
```

---

## `assets_demo.ae`

Загрузка собственной OBJ-модели `assets/pyramid.obj`.

- пирамида вращается;
- используется OBJ напрямую через компонент `Model`;
- пол под текстурой `assets/checker.png`;
- рядом можно запустить импорт в `.aemesh`.

Что показывает: `Model { path: ... }`, `texture`, `Transform.rotate`, работу с ресурсами.

```bash
./build/aethryn run examples/assets_demo.ae

# вариант с импортом
./build/aethryn import examples/assets -o examples/assets/imported
```

---

## Headless-прогоны

Любой пример можно запустить без окна:

```bash
./build/aethryn run examples/physics_playground.ae --headless --frames 120
./build/aethryn check examples/hello_world.ae
```

Headless-режим использует тот же фиксированный шаг `1/60`, но не создаёт окно и не рендерит.
