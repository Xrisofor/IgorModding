# IgorModding

[>> Русская версия <<](README-RU.md)

> For Unreal Engine 4.27 only (UE5 support is in a separate branch)

A modding system for Unreal Engine in the vein of the original Hello Neighbor Mod Kit.

> **Important:** This project is completely in **C++**. To open it in Unreal Engine, you must have **Visual Studio 2019** installed with C++ support. If you only work with Blueprints and don't know how to compile C++ projects, you won't be able to open the project. That said, creating mods inside the project is done with Blueprints as usual.

---

## Behind the Project

The original modding system was created by **Igor Belov** during the development of [Hello Neighbor](https://store.steampowered.com/app/521890/Hello_Neighbor/).

This version was recreated through reverse engineering of the original Mod Kit and game binaries using [**x64dbg**](https://x64dbg.com/), and substantially improved by **Xrisofor** (faster mod scanning, new features, and optimizations).

---

## What's Inside

- **GameInstance** - provides access to the `ModKit` singleton via `GetModKit()`.
- **UModKit** - the core mod manager: scans the `Mods` folder, reads `.uplugin` metadata, icons, and discovers all maps and Neighbor variants. Scanning is done manually through the filesystem (`IFileManager`) rather than through `IPluginManager` with `EPluginType::Mod` - for direct runtime control over the mods folder on the fly.
- **ASosed** - base character class that Neighbor variants in mods are built upon.
- **ANeighborStart** - a custom spawn point actor. It checks which Neighbor is selected in the active mod and automatically spawns that specific character.
- **Hello Neighbor Mod Plugin** - editor toolbar tool for creating, configuring, and packaging mods.
- **Mod Selection Widget** - ready-to-use UMG interface (`BPW_SelectMod`) with a list of mods and maps.

<div align="center">
    <img src="Resources/GameInstance.png" /><br />
    GameInstance
</div>

> **Regarding Steam Workshop:**  
> The game itself does not download mods from the Steam Workshop - everything runs directly from the local `Mods` folder. There are no plans to add in-game workshop downloading, as a standard mods folder is more than enough for testing and fan projects.

---

## Hello Neighbor Mod Plugin

> **Note:** The `HelloNeighborMod` plugin (icons, resources, and templates) uses assets from the original Hello Neighbor Mod Kit.

The plugin adds convenient toolbar buttons to the Unreal Editor for creating, packaging, and publishing mods.

### Key Features

- **Create Mod** - opens the mod creation wizard.
    - Built on a custom `IPluginWizardDefinition` with mod templates (Empty Map, AI Setup, Test Field, etc.).
    - Cleans up project files so each mod stays an isolated plugin.
    - Lets you specify the name, author, description, and icon right upon creation.

- **Package Mod** - automated multi-platform mod packaging.
    - Supports **Windows (64-bit)**, **Linux**, and **Android (ASTC)**.
    - Uses the Unreal Automation Tool (UAT) to build unversioned cooked content (DLC/Pak) based on the game's release version.
    - Saves the output directly into `Saved/ModPackage`.

- **Upload Mod (Steam Workshop)** - publishing to Steam Workshop *(the button only appears when the Steam client is running and `SteamDevAppId` is configured in `Config/DefaultEngine.ini` under `[OnlineSubsystemSteam]`)*.
    - **One click**: if the mod isn't packaged yet, the plugin builds it first and then uploads it.
    - **Metadata sync**: Friendly Name, Description, and Icon are taken directly from the plugin descriptor (`.uplugin`).
    - **Persistent ID**: the Workshop `PublishedFileId` is saved to `steam_id.txt` inside the mod folder, so future uploads update the existing item instead of creating duplicates.
    - Upload progress and status are displayed directly in the editor.
    - **Important:** Do not attempt to upload mods that were not made with the official Mod Kit to the original Hello Neighbor Steam Workshop. As a reminder, games built on this ModKit have no in-game Steam Workshop integration - the game will not detect anything from Steam, and mods only work directly through the local `Mods` folder.

- **Edit Mod Properties** - custom window for editing `.uplugin` properties.
    - Edit Friendly Name, Author, Version, and Category.
    - Replace the 128x128 mod icon directly from this window.
    - Checks out the descriptor from Source Control before saving (if enabled).

- **Plugin Settings** - located in **Project Settings → Plugins → Hello Neighbor Mod**.
    - **Based On Release Version** - must match your game's release version.
    - **Mod Templates** - paths and icons for available templates.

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
    - Enter the release name (e.g., `1.0`).
    - Set the exact same version in the plugin settings (**Project Settings → Plugins → Hello Neighbor Mod → Based On Release Version**).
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
