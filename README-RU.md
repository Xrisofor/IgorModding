# IgorModding

[>> English version <<](README.md)

<div align="center">
    <img src="Resources/Thumbnail.png" />
</div>

> Только для Unreal Engine 4.27 (поддержка UE5 находится в отдельной ветке)

Универсальная система моддинга и интеграции со Steam Workshop для Unreal Engine в духе оригинального Hello Neighbor Mod Kit.

> **Важно:** Проект полностью на **C++**. Чтобы открыть его в Unreal Engine, у вас обязательно должна быть установлена **Visual Studio 2019** с поддержкой C++. Если вы работаете только на Blueprints и не умеете компилировать C++ проекты - открыть проект не получится. При этом сами моды внутри проекта делаются как обычно на Blueprints.  
> При желании готовый собранный плагин можно скачать во вкладке **Releases** и использовать отдельно в своём проекте.

---

## Как создавался проект

Оригинальную систему моддинга написал **Игорь Белов** во время разработки [Hello Neighbor](https://store.steampowered.com/app/521890/Hello_Neighbor/).

Эта версия была воссоздана с помощью реверс-инженерии оригинального Mod Kit и файлов игры через [**x64dbg**](https://x64dbg.com/), а также значительно переработана и улучшена **Xrisofor** - система вынесена в отдельный плагин `ModKit` (версия 2.0) на базе `UGameInstanceSubsystem` с синхронным/асинхронным сканированием, универсальными слотами ассетов, динамическими шаблонами и полноценной поддержкой Steam Workshop в рантайме.

---

## Что внутри

- **Плагин `ModKit` (`Plugins/ModKit`)** - автономный плагин из двух модулей:
  - **`ModKit` (Runtime)** - ядро системы модов (подсистема `UModKit`) и интеграция со Steam Workshop (`USteamWorkshop`).
  - **`ModKitEditor` (Editor)** - инструменты тулбара редактора для создания, настройки, упаковки и публикации модов.
- **GameInstance (`UHelloNeighborRebornGameInstance`)** - запускает сканирование модов при старте и предоставляет быстрый доступ через `GetModKit()`.
- **UModKit (`UGameInstanceSubsystem`)** - ключевая подсистема управления модами, доступная из любого места через **Mod Kit Subsystem**:
  - **Синхронное и асинхронное сканирование (`FindMods`)** - сканирует локальную папку `Mods` (или `Saved` на Android/iOS) и при необходимости установленные моды из **Steam Workshop** (`bSteamWorkshop`), с делегатами `OnModsScanProgress` и `OnModsScanCompleted`.
  - **Универсальная система ассетов и слотов** - поиск ассетов в модах по классу (`GetAssets`, `GetAllAssets`), загрузка классов и объектов (`LoadAssetClass`, `LoadAssetObject`), а также управление выбранными ассетами через именованные слоты (`SetActiveAsset`, `GetActiveAsset`, `HasActiveAsset`, `ClearActiveAsset`).
- **USteamWorkshop** - рантайм-менеджер Steam Workshop (Windows, Linux, Mac), доступный через `GetSteamWorkshop()`:
  - Проверка доступности (`IsAvailable`), получение списка подписок (`GetAllSubscribedMods`) и путей установленных модов (`GetInstalledPaths`).
  - Загрузка/обновление отдельного мода (`DownloadMod`) или синхронизация всех подписок (`SyncSubscriptions`) с событиями `OnDownloadProgress`, `OnDownloadCompleted` и `OnSubscriptionsChanged`.
- **ASosed** - базовый класс персонажа, от которого создаются Соседи в модах.
- **ANeighborStart** - специальная точка спавна. Проверяет активный слот `"Neighbor"` в `UModKit` и автоматически спавнит выбранного Соседа.
- **Виджет выбора модов** - готовый UMG интерфейс (`BPW_SelectMod`) со списком модов и карт.

| ModKit Subsystem | Steam Workshop |
|:---:|:---:|
| ![ModKit Subsystem](Resources/GameInstance.png) | ![Steam Workshop](Resources/GameInstance2.png) |

---

## Плагин ModKit Editor

> **Обратите внимание:** Часть иконок и ресурсов редактора в `Plugins/ModKit` использует ассеты из оригинального Hello Neighbor Mod Kit.

Модуль `ModKitEditor` добавляет на панель инструментов Unreal Editor удобные кнопки для создания, настройки, сборки и выгрузки модов.

### Основные функции

- **Create Mod** - открывает мастер создания мода.
  - Сделан на базе кастомного `IPluginWizardDefinition` с **динамическим поиском шаблонов** из `Plugins/ModKit/Templates/` (каждый шаблон - это папка со своим `.uplugin` и опциональной иконкой `Resources/Icon128.png`, например `EmptyMap`).
  - Очищает лишние файлы дескрипторов, чтобы каждый мод оставался изолированным плагином.
  - Позволяет сразу при создании задать имя, автора, описание и иконку.

- **Package Mod** - автоматическая упаковка модов под разные платформы.
  - Динамически отображает все включённые целевые платформы игры с установленными SDK (например, **Windows**, **Linux**, **Android** с автоопределением формата текстур ASTC/ETC2/DXT).
  - **Автоматический поиск релиза**: автоматически ищет в папке `Releases/` проекта последнюю версию релиза, содержащую папку нужной платформы.
  - Использует Unreal Automation Tool (UAT) для сборки неверсионированного cooked-контента (DLC/Pak) и складывает готовый результат в `Saved/ModPackage/<ModName>`.

- **Upload Mod (Steam Workshop)** - выгрузка в мастерскую Steam *(кнопка отображается только при запущенном клиенте Steam, авторизованном пользователе и указанном `SteamDevAppId` в `Config/DefaultEngine.ini` в секции `[OnlineSubsystemSteam]`)*.
  - **В один клик**: если мод ещё не упакован, плагин сам сначала собирает его, а затем загружает (поддерживается для десктопных платформ).
  - **Синхронизация метаданных и превью**: Friendly Name и Description берутся из `.uplugin`, с возможностью выбрать собственное превью-изображение.
  - **Постоянный ID**: полученный `PublishedFileId` из Workshop сохраняется в файл `steam_id.txt` внутри папки мода, поэтому последующие загрузки обновляют уже существующий мод, а не создают дубликат.
  - Прогресс и статус загрузки отображаются прямо в редакторе.
  - **Важно:** Не стоит пытаться загружать моды, созданные не на официальном Mod Kit, в оригинальный Steam Workshop Hello Neighbor.

- **Контекстное меню мода** - доступно для каждого мода в выпадающих списках **Package Mod** и **Upload Mod**:
  - **Open in Explorer** - открывает папку мода в проводнике.
  - **Open Packaged Folder** - открывает папку `Saved/ModPackage/<ModName>` (активно, если мод уже упакован).
  - **Fix Up Redirectors** - находит и исправляет все `UObjectRedirector` ассеты внутри мода.
  - **Edit Mod Properties...** - кастомное окно редактирования Friendly Name, автора, версии, категории и быстрой замены иконки 128x128 (перед сохранением делает checkout из Source Control, если он подключен).

| Окно создания мода | Окно свойств мода |
|:---:|:---:|
| ![CreateMod](Resources/NewGameMod.png) | ![EditMod](Resources/EditModProperties.png) |

---

## Сборка игры

Чтобы игра видела моды, её нужно собирать через **Project Launcher**:

1. Создайте профиль сборки с любым именем.
2. **Build** - любой тип (например, Shipping или Development).
3. **Cook** - выберите платформу (`WindowsNoEditor` и/или `Android ASTC`).
4. **Cook → Release / DLC / Patching Settings**:
   - Включите **Create a release version of the game for distribution**.
   - Укажите имя релиза (например, `1.0`). Плагин автоматически найдёт последний релиз в папке `Releases/` при упаковке модов.
5. **Cook → Advanced Settings** - включите **только** эти два пункта:
   - **Save packages without versions**
   - **Store all content in a single file (UnrealPak)**

   *Остальные галочки в этой вкладке выключите, иначе запакованные моды игра не увидит.*
6. **Package** - укажите путь, куда сохранить билд (**Local Directory Path**).
7. **Archive** - выключено.
8. **Deploy** - **Do not deploy**.

### Скриншоты Project Launcher

| Build & Cook | Release / DLC / Patching Settings | Advanced Settings | Package, Archive & Deploy |
|:---:|:---:|:---:|:---:|
| ![BuildCook](Resources/ProjectLauncher1.png) | ![ReleaseDLC](Resources/ProjectLauncher2.png) | ![Advanced](Resources/ProjectLauncher3.png) | ![Package](Resources/ProjectLauncher4.png) |
