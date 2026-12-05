# GitHub release kit — Aethryn Engine V0.1.1

Папка содержит всё для публикации релиза **Aethryn Engine 0.1.1**.

## Содержимое

```text
AethrynEngine-Setup-0.1.1.exe          — установщик для свежей установки
Aethryn-engine-Windows-x64.zip         — полная portable-сборка 0.1.1
Aethryn-engine-0.1.1-update.zip        — обновление 0.1.0 → 0.1.1 (34 файла)
Aethryn-engine-0.1.1-source-update.zip — только изменённые исходники (132 файла)
V0.1.1-source.patch                    — git-патч с теми же изменениями
RELEASE_NOTES.md                       — текст для GitHub Release
CHANGELOG.md                           — изменения по версиям
RELEASE_LAYOUT.md                      — проверка раскладки и состояния GitHub
SHA256SUMS.txt                         — контрольные суммы
README.md                              — этот файл
```

## Состояние GitHub

Репозиторий `ShorkAlartim/Aethryn-engine` сейчас **публичный**, но в нём:

```text
main:     0.1.0
релизы:   отсутствуют
теги:     отсутствуют
```

Локально уже подготовлен коммит и тег:

```text
commit: подготовлен локально
tag:    v0.1.1
```

Коммит затрагивает только **132 обновлённых/новых файла**. Неизменённые
файлы в diff не попадают.

## Как опубликовать

### 1. Обновить репозиторий

Вариант с готовым коммитом:

```bash
cd /tmp/opencode/Aethryn-engine-remote
git push origin v0.1.1
git push origin refs/tags/v0.1.1
```

Или применить `V0.1.1-source.patch`:

```bash
git apply --binary V0.1.1-source.patch
git add -A
git commit -m "V0.1.1"
git tag v0.1.1
git push origin v0.1.1
git push origin refs/tags/v0.1.1
```

### 2. Создать GitHub Release

1. GitHub → Releases → Draft a new release.
2. Тег: `v0.1.1`.
3. Заголовок: `Aethryn Engine v0.1.1`.
4. Вставить `RELEASE_NOTES.md`.
5. Прикрепить assets:

```text
AethrynEngine-Setup-0.1.1.exe
Aethryn-engine-Windows-x64.zip
Aethryn-engine-0.1.1-update.zip
Aethryn-engine-0.1.1-source-update.zip
V0.1.1-source.patch
SHA256SUMS.txt
```

6. Опубликовать.

## Что выбрать

### Свежая установка

```text
AethrynEngine-Setup-0.1.1.exe
```

или:

```text
Aethryn-engine-Windows-x64.zip
```

### Обновление уже установленного движка 0.1.0

```text
Aethryn-engine-0.1.1-update.zip
```

Распаковать в папку установленного движка с заменой файлов.
DLL, пользовательские данные и неизменённые файлы не затрагиваются.

### Обновление исходников в GitHub

```text
Aethryn-engine-0.1.1-source-update.zip
```

или:

```text
V0.1.1-source.patch
```

`source-update.zip` содержит только новые и изменённые файлы относительно
`main` (0.1.0). Неизменённые файлы не входят.

## Важно для установщика

Установщик пытается скачать:

```text
https://github.com/ShorkAlartim/Aethryn-engine/releases/download/v0.1.1/Aethryn-engine-Windows-x64.zip
```

Поэтому asset должен называться **ровно**:

```text
Aethryn-engine-Windows-x64.zip
```

Пока релиз не опубликован, установщик ставит встроенную версию 0.1.1.
После публикации релиза тот же установщик сможет скачивать движок с GitHub.

## Установка

```text
%LOCALAPPDATA%\Aethryn\Engine-0.1.1
```

Без прав администратора.

Проверка:

```text
aethryn.exe --version
AETHRYN 0.1.1
```

## Подпись

Установщик не подписан. Windows SmartScreen может показать
предупреждение «Неизвестный издатель».
