# MC Server Manager — User Guide

> Scope: this guide covers the full feature set of the current build, including the server creation wizard, content browser, world/player/backup management, performance monitoring, the native glass UI, and the Tailscale connectivity helper.

---

## Table of Contents

1. [Overview](#1-overview)
2. [Startup Sequence](#2-startup-sequence)
3. [Creating a New Server](#3-creating-a-new-server)
   - 3.1 Supported Server Cores
   - 3.2 Vanilla / Fabric / Quilt / Forge / NeoForge
   - 3.3 Paper / Purpur
   - 3.4 Spigot / Bukkit (Manual Build Required)
4. [Main Window & Sidebar](#4-main-window--sidebar)
5. [Dashboard (Start/Stop/Copy Connection Address)](#5-dashboard)
6. [Console Panel](#6-console-panel)
7. [Properties Editor (server.properties)](#7-properties-editor)
8. [Content Browser (Mods / Resource Packs / Datapacks)](#8-content-browser)
9. [World Management](#9-world-management)
10. [Player Management (Online / Whitelist / Operators)](#10-player-management)
11. [Ban List Management](#11-ban-list-management)
12. [Backup Management](#12-backup-management)
13. [Performance Monitor](#13-performance-monitor)
14. [Security Design](#14-security-design)
15. [Close Protection](#15-close-protection)
16. [Troubleshooting](#16-troubleshooting)

---

## 1. Overview

MC Server Manager is a Qt6/C++ Windows desktop application that lets you create, manage, and monitor multiple Minecraft servers without touching a command line. Core design principles:

- **One-stop management**: creating servers, installing mods, editing configuration, viewing logs, backing up, and managing players all happen in one window.
- **Multi-core support**: nine server core types can be created — Vanilla, Fabric, Quilt, Forge, NeoForge, Paper, Purpur, Spigot, and Bukkit.
- **Security-first**: the CurseForge API key is encrypted with Windows DPAPI and bound to "this machine + this Windows user account," so it can't be decrypted if copied elsewhere.
- **Modern UI**: a Fluent Design theme blended with a macOS-style glass look; on Windows 11 a real DWM native blur backdrop (Acrylic) is enabled.

---

## 2. Startup Sequence

On launch, you'll see a **10-second splash screen** that progresses through these stages:

| Order | Stage Text | Approx. Duration |
|---|---|---|
| 1 | Copyright · QuaZip · vcpkg · OpenSSL | 1.2s |
| 2 | Checking integrity... | 1.8s |
| 3 | Loading OpenSSL... | 0.9s |
| 4 | Loading third-party libraries... | 1.2s |
| 5 | Loading user settings... | 3.0s |
| 6 | Rendering interface... | 1.9s |

In the background, the splash screen also runs a **boot-time integrity check**: it verifies that `DisableRevoke.exe`, `fonts/NotoSansTC-Regular.ttf`, and the OpenSSL executable/DLLs under `RSA/` are present and match their expected hashes. If anything is missing or tampered with, the program shows an error and exits immediately rather than letting you into a partially-functional main window.

Once the splash sequence finishes, it fades out and the main window appears.

---

## 3. Creating a New Server

Click "New Server" in the sidebar to open the creation wizard.

### 3.1 Supported Server Cores

| Core | Acquisition Method | Extra Requirements |
|---|---|---|
| Vanilla | Direct download via official API | None |
| Fabric | Direct download via official API | None |
| Quilt | Direct download via official API | None |
| Forge | Official installer downloaded and run automatically | Local Java required |
| NeoForge | Official installer downloaded and run automatically | Local Java required |
| Paper | Pre-built jar downloaded directly via official API | None |
| Purpur | Pre-built jar downloaded directly via official API | None |
| Spigot | Built locally with BuildTools | git + a compatible JDK required |
| Bukkit | Downloaded manually from getbukkit.org | None |

### 3.2 Vanilla / Fabric / Quilt / Forge / NeoForge

1. Choose a server core from the "Server Core" dropdown.
2. Select a game version (for Fabric/Quilt/Forge/NeoForge, the loader-version dropdown updates automatically once a game version is chosen).
3. Enter a server name and select a Java path (leave blank to use the system default `java`).
4. Click "Create & Download."

For Forge/NeoForge, the official installer is downloaded and run automatically in the background (equivalent to `java -jar forge-installer.jar --installServer` from the command line); the resulting server jar is auto-detected once installation completes.

### 3.3 Paper / Purpur

The flow is identical to the above, except the app calls the official PaperMC/PurpurMC API directly to download an already-compiled jar — fastest option, no extra requirements.

### 3.4 Spigot / Bukkit (Manual Build Required)

These two cores have **no officially pre-compiled jar available for direct download** — this is a limitation of Mojang's license terms: CraftBukkit/Spigot source code incorporates Mojang's mappings, and SpigotMC is not permitted to publicly distribute de-obfuscated compiled artifacts. The flow is therefore different from the other cores:

**Choosing Spigot:**
1. After selecting a game version and clicking "Create & Download," the app first downloads the official `BuildTools.jar`.
2. Once downloaded, a **console window** pops up automatically running `java -jar BuildTools.jar --rev <version> --compile SPIGOT`. This window is for you to watch — you can also interact with it directly if it prompts for input.
3. The build typically takes **3–15 minutes**, depending on the version, your network, and machine performance.
4. Once the build finishes, return to MC Server Manager and click "I've finished building — select the jar...", then point the file picker at the freshly-built `spigot-<version>.jar`.
5. The app automatically copies the file into the correct server folder.

> ⚠️ **Prerequisites**: **git** must be installed on your system, and your JDK version must be compatible with the target Minecraft version (1.17+ requires JDK17+; 1.8–1.16 uses JDK8). If either of these isn't satisfied, BuildTools will fail to compile.

**Choosing Bukkit:**
1. After clicking "Create & Download," the app opens your browser directly to the getbukkit.org download page.
2. Download the matching CraftBukkit jar for your version on that page yourself.
3. Return to MC Server Manager and click "I've finished building — select the jar...", then pick the jar you just downloaded.
4. The app copies it into the server folder automatically, same as above.

---

## 4. Main Window & Sidebar

The sidebar on the left lists all servers you've created. Selecting a server opens a tabbed interface on the right with 11 tabs:

Dashboard, Console, Properties, Mods, Resource Packs, Datapacks, World, Players, Ban List, Backups, and Performance. Switching tabs plays a fade-in animation.

---

## 5. Dashboard

The Dashboard is the default page shown when a server is selected, and provides:

- **Start/Stop server**: the first time you start a given server, if the Minecraft EULA hasn't been accepted yet, a confirmation dialog appears and you must check "I agree" before continuing.
- **Pause/Resume**: pauses the server process (not the same as stopping it — used for temporarily freezing it).
- **Copy IP**: one of this guide's highlighted features. Clicking it:
  1. First checks whether **Tailscale** is installed and connected on this machine.
  2. **If Tailscale is installed and connected**: copies `<Tailscale IP>:<port>` directly, and lets you know that "anyone who joins your Tailscale network can connect directly, no port forwarding needed." This is the recommended, most secure option that doesn't require touching your router.
  3. **If Tailscale is installed but not connected** (e.g. not logged in): falls back to copying the local network IP, and reminds you to open Tailscale and log in before trying again.
  4. **If Tailscale isn't installed**: falls back to copying the local network IP, and shows a dialog explaining that "this IP only works within the same local network — if a friend is on an external network, you'll need to configure port forwarding on your router yourself," then asks whether you'd like to go to the Tailscale download page — clicking "Yes" opens it in your browser.
- **Open Folder**: opens this server's root directory directly in File Explorer.

---

## 6. Console Panel

Displays the server's stdout/stderr output in real time and provides an input box for sending server commands directly (e.g. `/say`, `/gamemode`, `/op`), without needing a separate command window.

---

## 7. Properties Editor

Edits `server.properties` through a graphical form. Every setting is annotated with a **plain-language description** (auto-translated via a built-in key lookup table), so you don't have to memorize what each English property name means or worry about typos breaking the file format.

---

## 8. Content Browser

The Mods, Resource Packs, and Datapacks tabs share the same interface, supporting:

- **Dual-platform switching**: search directly across both Modrinth and CurseForge.
- **Version/loader filtering**: search results and downloadable files are automatically filtered against the current server's game version and loader type, preventing incompatible downloads.
- **CurseForge file listing**: after selecting a mod, the app queries all files available for that mod under the current version/loader (filename, upload date, file size) — you can pick exactly which build you want instead of being forced onto "latest."
- **Download with automatic placement**: downloaded files are automatically routed into the correct folder (`mods/`, `resourcepacks/`, or `world/datapacks/`).
- **Bulk modpack import**: supports importing `.mrpack` files (the official Modrinth Modpack format) — automatically parses `modrinth.index.json`, downloads all required files, and applies both `overrides/` and `server-overrides/` override rules.
- **Enable/disable/delete**: installed content can be disabled in place (renamed to `.jar.off` / `.zip.off` without needing a full uninstall/reinstall) or deleted permanently.

---

## 9. World Management

- **Swap World**: import an external world save zip to replace the world currently in use.
- **Open World Folder**: opens the world save folder directly in File Explorer for manual backup or editing.
- **Generate New World**: clears the current world so the server generates a brand-new one on next startup.

---

## 10. Player Management

- **Online Players**: parses the server's `list` command output in real time (`There are X of a max of Y players online: a, b, c`) to show who's currently online, with a manual refresh option.
- **Whitelist**: add or remove whitelisted players.
- **Operators (OP)**: grant or revoke operator privileges.

---

## 11. Ban List Management

Reads and writes `banned-players.json` and `banned-ips.json` directly, so you can view and unban without starting the server:

- **Player ban list**: shows player name, UUID, reason, and expiration time.
- **IP ban list**: shows banned IP addresses and reasons.
- If the server is currently running, unbanning also sends a `pardon` command so the server's in-memory state updates immediately, without waiting for a restart.

---

## 12. Backup Management

- **Create Backup**: compresses the entire server folder into a zip file.
- **Restore Backup**: select any backup zip and extract it back into the server folder.
- **Backup List**: lists all existing backup files for the server, for easy management and cleanup.

---

## 13. Performance Monitor

Shows **system-wide** CPU and memory usage (matching Task Manager's numbers) and updates continuously as long as the tab is open — it doesn't require any particular server to be running.

---

## 14. Security Design

- **Encrypted CurseForge API key storage**: the key file's path is hidden inside a legitimate-looking system folder via randomized naming and nested random subfolders, the key file's contents are themselves **RSA**-encrypted, and an additional layer of **Windows DPAPI** (`CryptProtectData`) is applied on top — the same mechanism Windows itself uses to protect browser-saved passwords. The result is bound to **this machine + this Windows user account**; it cannot be decrypted if copied to another machine or account.
- **Hidden key path**: the key file's storage path isn't hardcoded — it's generated randomly and stored in the registry (under a randomly-named value) the first time the app runs, then reused thereafter.
- **Boot-time integrity check**: see Section 2 — ensures critical executables and DLLs haven't been tampered with.

---

## 15. Close Protection

If any server is currently running, attempting to close the MC Server Manager main window will be **blocked**, with a warning listing the names of the still-running servers and asking you to stop them from the console first before exiting. This prevents accidentally closing the manager and turning the Java process into an orphan, which would disconnect players without warning.

---

## 16. Troubleshooting

| Issue | Likely Cause & Fix |
|---|---|
| App shows a "corrupted" error on launch | `DisableRevoke.exe`, `fonts/NotoSansTC-Regular.ttf`, or files under `RSA/` are missing or modified — reinstall the full release package. |
| Spigot/Bukkit build fails | Confirm git is installed and your JDK version is compatible with the target Minecraft version; check the error output in the console window that popped up. |
| Copy IP always returns a local network address | Confirm Tailscale is installed and logged in/connected; you can run `tailscale ip -4` yourself to verify it returns an address. |
| Can't close the main window | Go to the Dashboard and stop every currently-running server first, then the app can close. |
| Forge/NeoForge installation fails | Confirm the Java path is correct and the installer for that version downloaded successfully (check the log panel for details). |

---

*This document was compiled from the development conversation history. If the application's features continue to evolve, defer to the actual running version for the most accurate behavior.*
