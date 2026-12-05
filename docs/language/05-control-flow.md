# Управление потоком

[← Назад: операторы](04-operators.md) · [Оглавление](README.md) · [Далее: функции →](06-functions.md)

## `if` / `else`

```aethryn
if hp <= 0 {
    print("dead")
}
```

```aethryn
if hp <= 0 {
    print("dead")
} else if hp < 25 {
    print("low")
} else {
    print("ok")
}
```

Условие — любое значение, проверяемое на истинность. Но лучше писать явно:

```aethryn
if player != nil {
    // ...
}
```

## `while`

```aethryn
var i = 0
while i < 5 {
    print(i)
    i += 1
}
```

Если условие никогда не станет ложным, сработает защита от зависания.

## `for ... in`

### Диапазон

```aethryn
for i in 0..4 {        // 0, 1, 2, 3, 4
    print(i)
}

for i in 0..<4 {       // 0, 1, 2, 3
    print(i)
}

for i in 10..1 {       // 10, 9, ..., 1
    print(i)
}
```

### Массив

```aethryn
let enemies = find_all("Enemy")

for enemy in enemies {
    print(enemy.name)
}
```

### Вложенные циклы

```aethryn
for x in 0..2 {
    for z in 0..2 {
        let box = spawn("Crate")
        box.get("Transform").position = vec3(x * 2, 1, z * 2)
    }
}
```

## `break` и `continue`

```aethryn
for enemy in find_all("Enemy") {
    if enemy.name == "Boss" {
        continue       // пропустить босса
    }

    enemy.destroy()

    if find_all("Enemy").length == 0 {
        break          // больше нечего перебирать
    }
}
```

```aethryn
while true {
    if score >= 100 {
        break
    }
    score += 10
}
```

## Область видимости

Тело `if`, `while` и `for` — отдельный блок.

```aethryn
if true {
    let temporary = 10
}
// temporary здесь не существует
```

Переменная цикла живёт только внутри:

```aethryn
for i in 0..3 {
    print(i)
}
// i здесь нет
```

## Лимит исполнения

На один обработчик события действует лимит — примерно 5 000 000 шагов. Это защищает от случайного `while true` без `break`.

```text
execution limit exceeded (possible infinite loop)
```

Если нужен длинный цикл — уменьшите объём работы за кадр или разбейте его между `on update`.

## Порядок и вложенность

```aethryn
on update(dt) {
    if gameOver {
        return
    }

    if paused {
        return
    }

    for enemy in find_all("Enemy") {
        let dist = distance(enemy.get("Transform").position, playerPos)
        if dist < 2.0 {
            enemy.destroy()
        }
    }
}
```

Ранний `return` — нормальный способ выйти из обработчика.

## Чего нет

- `switch` / `match`;
- `do ... while`;
- labeled break/continue;
- троеточия/varargs;
- `goto`.

Для выбора из нескольких вариантов используйте `if`/`else if` или объект-таблицу.

[← Назад: операторы](04-operators.md) · [Оглавление](README.md) · [Далее: функции →](06-functions.md)
