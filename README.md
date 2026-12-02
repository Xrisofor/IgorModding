# IgorModding

[>> Русская версия <<](README-RU.md)

<div align="center">
    <img src="Resources/Thumbnail.png" />
</div>

> For Unreal Engine 4.27 only (UE5 support is in a separate branch)

A universal runtime modding & Steam Workshop system for Unreal Engine, inspired by the original Hello Neighbor Mod Kit.

> **Important:** This project is completely in **C++**. To open it in Unreal Engine, you must have **Visual Studio 2019** installed with C++ support. If you only work with Blueprints and don't know how to compile C++ projects, you won't be able to open the project. That said, creating mods inside the project is done with Blueprints as usual.  
> If you only need the plugin itself, a pre-built version is available in the **Releases** section.

---

## Behind the Project

The original modding system was created by **Igor Belov** during the development of [Hello Neighbor](https://store.steampowered.com/app/521890/Hello_Neighbor/).

This version was recreated through reverse engineering of the original Mod Kit and game binaries using [**x64dbg**](https://x64dbg.com/), and substantially improved by **Xrisofor** - refactored into a standalone `ModKit` plugin (2.0) with a `UGameInstanceSubsystem`, async/sync scanning, universal asset slots, dynamic editor templates, and full Steam Workshop runtime integration.

---

## What's Inside

- **ModKit Plugin (`Plugins/ModKit`)** - a self-contained plugin split into two modules:
  - **`ModKit` (Runtime)** - core mod manager (`UModKit` subsystem) and Steam Workshop integration (`USteamWorkshop`).
  - **`ModKitEditor` (Editor)** - editor toolbar tools for creating, configuring, packaging, and publishing mods.
- **GameInstance (`UHelloNeighborRebornGameInstance`)** - initializes mod scanning on startup and provides convenience access via `GetModKit()`.
- **UModKit (`UGameInstanceSubsystem`)** - the core mod management subsystem, accessible anywhere via **Mod Kit Subsystem**:
  - **Sync & Async Scanning (`FindMods`)** - scans the local `Mods` folder (or `Saved` on Android/iOS) and optionally installed **Steam Workshop** mods (`bSteamWorkshop`), with `OnModsScanProgress` and `OnModsScanCompleted` delegates.
  - **Universal Asset & Slot System** - discover mod assets by class (`GetAssets`, `GetAllAssets`), load classes/objects (`LoadAssetClass`, `LoadAssetObject`), and manage active mod selections through named slots (`SetActiveAsset`, `GetActiveAsset`, `HasActiveAsset`, `ClearActiveAsset`).
- **USteamWorkshop** - runtime Steam Workshop manager (Windows, Linux, Mac) accessible via `GetSteamWorkshop()`:
  - Check availability (`IsAvailable`), query subscribed items (`GetAllSubscribedMods`) and installed paths (`GetInstalledPaths`).
  - Download/update individual items (`DownloadMod`) or sync all subscriptions (`SyncSubscriptions`) with `OnDownloadProgress`, `OnDownloadCompleted`, and `OnSubscriptionsChanged` events.
- **ASosed** - base character class that Neighbor variants in mods are built upon.
- **ANeighborStart** - a custom spawn point actor. It checks the `"Neighbor"` active asset slot in `UModKit` and automatically spawns the selected Neighbor character.
- **Mod Selection Widget** - ready-to-use UMG interface (`BPW_SelectMod`) with a list of mods and maps.

| ModKit Subsystem | Steam Workshop |
|:---:|:---:|
| ![ModKit Subsystem](Resources/GameInstance.png) | ![Steam Workshop](Resources/GameInstance2.png) |

---

## ModKit Editor Plugin

> **Note:** Some editor icons and resources in `Plugins/ModKit` use assets from the original Hello Neighbor Mod Kit.

The `ModKitEditor` module adds convenient toolbar buttons to the Unreal Editor for creating, managing, packaging, and publishing mods.

### Key Features

- **Create Mod** - opens the mod creation wizard.
  - Built on a custom `IPluginWizardDefinition` with **dynamic template discovery** from `Plugins/ModKit/Templates/` (each template is a folder with its own `.uplugin` and optional `Resources/Icon128.png`, e.g., `EmptyMap`).
  - Cleans up extra descriptor files so each mod stays an isolated plugin.
  - Lets you specify the name, author, description, and icon right upon creation.

- **Package Mod** - automated multi-platform mod packaging.
  - Dynamically lists all enabled Game target platforms with installed SDKs (e.g., **Windows**, **Linux**, **Android** with automatic ASTC/ETC2/DXT flavor detection).
  - **Automatic release detection**: automatically searches the project's `Releases/` directory for the latest release containing the target platform's stage folder.
  - Uses the Unreal Automation Tool (UAT) to build unversioned cooked content (DLC/Pak) and saves the output directly into `Saved/ModPackage/<ModName>`.

- **Upload Mod (Steam Workshop)** - publishing to Steam Workshop *(the button only appears when the Steam client is running, the user is logged in, and `SteamDevAppId` is configured in `Config/DefaultEngine.ini` under `[OnlineSubsystemSteam]`)*.
  - **One click**: if the mod isn't packaged yet, the plugin builds it first and then uploads it (supported for desktop platforms).
  - **Metadata sync & preview**: Friendly Name and Description are taken from `.uplugin`, with optional custom preview image selection.
  - **Persistent ID**: the Workshop `PublishedFileId` is saved to `steam_id.txt` inside the mod folder, so future uploads update the existing item instead of creating duplicates.
  - Upload progress and status are displayed directly in the editor.
  - **Important:** Do not attempt to upload mods that were not made with the official Mod Kit to the original Hello Neighbor Steam Workshop.

- **Mod Context Menu** - available under each mod in the **Package Mod** and **Upload Mod** dropdowns:
  - **Open in Explorer** - opens the mod's root folder.
  - **Open Packaged Folder** - opens `Saved/ModPackage/<ModName>` (when packaged files exist).
  - **Fix Up Redirectors** - finds and fixes all `UObjectRedirector` assets inside the mod.
  - **Edit Mod Properties...** - custom window to edit Friendly Name, Author, Version, Category, and replace the 128x128 mod icon (with Source Control checkout support if enabled).

| Create Mod Window | Edit Mod Properties Window |
|:---:|:---:|
| ![CreateMod](Resources/NewGameMod.png) | ![EditMod](Resources/EditModProperties.png) |

---

## Building the Game

For the packaged game to detect mods, it must be built using the **Project Launcher**:

1. Create a custom build profile with any name.
2. **Build** - any build type (e.g., Shipping or Development).
3. **Cook** - select the platform (`WindowsNoEditor` and/or `Android ASTC`).
4. **Cook → Release / DLC / Patching Settings**:
   - Enable **Create a release version of the game for distribution**.
   - Enter the release name (e.g., `1.0`). The plugin will automatically detect the latest release in `Releases/` when packaging mods.
5. **Cook → Advanced Settings** - enable **only** these two options:
   - **Save packages without versions**
   - **Store all content in a single file (UnrealPak)**

   *Uncheck all other options in this section, otherwise packaged mods will not be detected by the game.*
6. **Package** - specify the path where the build will be saved (**Local Directory Path**).
7. **Archive** - disabled.
8. **Deploy** - **Do not deploy**.

### Project Launcher Screenshots

| Build & Cook | Release / DLC / Patching Settings | Advanced Settings | Package, Archive & Deploy |
|:---:|:---:|:---:|:---:|
| ![BuildCook](Resources/ProjectLauncher1.png) | ![ReleaseDLC](Resources/ProjectLauncher2.png) | ![Advanced](Resources/ProjectLauncher3.png) | ![Package](Resources/ProjectLauncher4.png) |
