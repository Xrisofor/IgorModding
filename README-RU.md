# IgorModding

[>> English version <<](README.md)

> Для Unreal Engine 5 (тестировалось на 5.8)

Система моддинга для Unreal Engine в духе оригинального Hello Neighbor Mod Kit.

> **Важно:** Проект полностью на **C++**. Чтобы открыть его в Unreal Engine, у вас обязательно должна быть установлена **Visual Studio 2022** с поддержкой C++. Если вы работаете только на Blueprints и не умеете компилировать C++ проекты - открыть проект не получится. При этом сами моды внутри проекта делаются как обычно на Blueprints.

---

## Как создавался проект

Оригинальную систему моддинга написал **Игорь Белов** во время разработки [Hello Neighbor](https://store.steampowered.com/app/521890/Hello_Neighbor/).

Эта версия была воссоздана с помощью реверс-инженерии оригинального Mod Kit и файлов игры через [**x64dbg**](https://x64dbg.com/), а также значительно улучшена **Xrisofor** (ускоренный поиск модов, новые возможности и оптимизации).

---

## Что внутри

- **GameInstance** - даёт доступ к синглтону `ModKit` через `GetModKit()`.
- **UModKit** - ядро системы: сканирует папку `Mods`, считывает `.uplugin`, иконки, находит все карты и варианты Соседа. Поиск сделан напрямую ручками через файловую систему (`IFileManager`), а не через `IPluginManager` с типом `EPluginType::Mod` - для прямого контроля и обхода папки модов в рантайме на лету.
- **ASosed** - базовый класс персонажа, от которого создаются Соседи в модах.
- **ANeighborStart** - специальная точка спавна. Сама проверяет, какой Сосед выбран в активном моде, и спавнит именно его.
- **Плагин Hello Neighbor Mod** - инструмент для тулбара редактора для создания и сборки модов.
- **Виджет выбора модов** - готовый UMG интерфейс (`BPW_SelectMod`) со списком модов и карт.

<div align="center">
    <img src="Resources/GameInstance.png" /><br />
    GameInstance
</div>

> **По поводу Steam Workshop:**  
> В самой игре загрузки модов из Steam Workshop нет - всё работает напрямую через папку `Mods`. Делать загрузку из воркшопа в игре пока не вижу смысла, для тестов и фанатских проектов обычной папки с модами более чем достаточно.

---

## Плагин Hello Neighbor Mod

> **Обратите внимание:** Плагин `HelloNeighborMod` (иконки, ресурсы и шаблоны) использует ассеты из оригинального Hello Neighbor Mod Kit.

Плагин добавляет на панель инструментов Unreal Editor удобные кнопки для создания, сборки и выгрузки модов.

### Основные функции

- **Create Mod** - открывает мастер создания мода.
    - Сделан на базе кастомного `IPluginWizardDefinition` с готовыми шаблонами модов (Empty Map, AI Setup, Test Field и др.).
    - Очищает файлы проекта, чтобы каждый мод оставался изолированным плагином.
    - Позволяет сразу при создании задать имя, автора, описание и иконку.

- **Package Mod** - автоматическая упаковка модов под разные платформы.
    - Поддерживает **Windows (64-bit)**, **Linux** и **Android (ASTC)**.
    - Использует Unreal Automation Tool (UAT) для сборки неверсионированного cooked-контента (DLC/Pak) на базе выбранной версии релиза игры.
    - Складывает готовый результат в `Saved/ModPackage`, откуда его можно сразу забирать.

- **Upload Mod (Steam Workshop)** - выгрузка в мастерскую Steam *(кнопка отображается только при запущенном клиенте Steam и если в `Config/DefaultEngine.ini` указан `SteamDevAppId` в секции `[OnlineSubsystemSteam]`)*.
    - **В один клик**: если мод ещё не упакован, плагин сам сначала собирает его, а затем загружает.
    - **Синхронизация метаданных**: отображаемое имя (Friendly Name), описание и иконка берутся напрямую из дескриптора плагина (`.uplugin`).
    - **Постоянный ID**: полученный `PublishedFileId` из Workshop сохраняется в файл `steam_id.txt` внутри папки мода, поэтому последующие загрузки обновляют уже существующий мод, а не создают дубликат.
    - Прогресс и статус загрузки отображаются прямо в редакторе.
    - **Важно:** Не стоит пытаться загружать моды, созданные не на официальном Mod Kit, в оригинальный Steam Workshop Hello Neighbor. Напомню, что поддержки Steam Workshop для игры на базе этого ModKit нет - со Стима игра ничего не увидит, моды работают только напрямую через локальную папку `Mods`.

- **Edit Mod Properties** - кастомное окно редактирования свойств `.uplugin`.
    - Изменение Friendly Name, автора, версии и категории.
    - Быстрая замена иконки 128x128 прямо из этого же окна.
    - Перед сохранением делает checkout дескриптора из Source Control (если подключен).

- **Настройки плагина** - находятся в **Project Settings → Plugins → Hello Neighbor Mod**.
    - **Based On Release Version** - должна совпадать с версией релиза вашей игры.
    - **Mod Templates** - пути и иконки доступных шаблонов.

| Окно создания мода | Окно свойств мода |
|:---:|:---:|
| ![CreateMod](Resources/NewGameMod.png) | ![EditMod](Resources/EditModProperties.png) |

---

## Сборка игры

Чтобы игра видела моды, её нужно собирать через **Project Launcher** (Tools → Project Launcher):

1. В окне **Project Launcher** добавьте задачу **Build, Cook & Run** (или настройте текущую).
2. **General Settings**:
    - **Project**: выберите проект (например, `IgorModding`).
3. **Build, Cook & Run**:
    - **Target**: `IgorModding (Project Default)`.
    - **Platform**: `Windows`.
    - **Game Architecture**: `Project Default`.
    - **Configuration**: `Shipping` (или `Development`).
    - **Content Scheme**: `Pak Files`.
    - **Content Scheme** (раскрывающийся список):
        - Включите **Compress Pak Files**.
        - Выключите **Generate Chunks**.
    - **Cook**:
        - Включите **Cook Content**.
        - Выключите **Incremental Cook**.
    - **Build**:
        - Включите **Build the game**.
        - Выключите **Build even if a pre-built target exists**.
4. **Custom UAT Parameters**:
    - Нажмите на меню из трёх точек (**⋮**) в правом верхнем углу блока **Build, Cook & Run**.
    - В выпадающем меню выберите пункт **Custom UAT Parameters**, чтобы включить эту секцию.
    - В появившейся секции **Custom UAT Parameters** в поле **Additional UAT Parameters** введите:
        ```
        -createreleaseversion=1.0 -unversionedcookedcontent
        ```
    - *Указанная версия (например, `1.0`) обязательно должна совпадать с версией в настройках плагина (**Project Settings → Plugins → Hello Neighbor Mod → Based On Release Version**).*

### Скриншот Project Launcher

<div align="center">
    <img src="Resources/ProjectLauncher.png" /><br />
</div>
