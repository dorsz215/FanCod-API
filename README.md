# FanCod API

A Geode toolkit for building Geometry Dash fan-game experiences. The mod includes a local project studio, a custom level browser, and reusable C++ APIs for level files, PNG assets, icons, menus, and per-game save profiles.

## Features

- **`.gdlvl` levels:** reads the Geometry Dash compact plist dialect, nested base64url/gzip data, object header, and object records. A Geode adapter turns a loaded file into a `GJGameLevel`; the example mod adds a FanCod button to the main menu and lists playable `.gdlvl` files.
- **PNG logos and assets:** load user-provided PNG files directly as Cocos sprites with `runtime::loadPngSprite`.
- **Custom icons:** register named icon definitions with `runtime::IconRegistry` and load their sprites for a fan-game UI.
- **Separate save profiles:** `runtime::ProfileStore::open("my-game")` stores JSON in a profile-specific folder under this mod's Geode save directory.
- **Themed level menu:** open `runtime::LevelMenu::scene(theme)` with a custom background and accent color.
- **FanCod Studio:** edit project name, Geode mod ID, developer, map name, and page count; import local `.gdlvl` files; cycle each level's difficulty, stars, and page; select icon/logo PNGs; choose a Main Levels list or World Levels grid; preview the current level menu in-game; and export a buildable Geode source project.
- **Build packaging:** the GitHub Actions workflow runs parser tests and builds `.geode` packages for Geode's supported desktop and mobile targets.

The public headers are available through `#include <fancod/fancod.hpp>`. A few examples:

```cpp
auto profile = fancod::runtime::ProfileStore::open("my-game");
if (profile) {
    auto save = profile.unwrap().read();
    // Keep and update this profile independently from other game IDs.
}

fancod::runtime::IconRegistry icons;
auto registered = icons.registerIcon({
    "my-game.cube",
    "My Cube",
    asp::fs::Path("resources/icons/my-cube.png"),
});

fancod::runtime::MenuTheme theme;
theme.background = {20, 25, 40, 255};
theme.accent = {80, 190, 245};
auto scene = fancod::runtime::LevelMenu::scene(theme);
```

## Using the mod

The Geometry Dash main menu has separate **Levels** and **Studio** buttons. Studio saves its working project under this mod's save directory in `studio/current/`; imported levels and images are copied into that project so the source files can be moved safely afterward. Selecting a logo PNG replaces the main-menu logo while this mod is active. The Levels browser uses Studio-imported levels and displays that same set as either a standard list or a World-style grid; it does not fetch Geometry Dash World's online levels. Studio's **Preview** button opens that configured list/grid in-game.

The menu, Studio, and level browser use one responsive scale derived from the smaller of the available width and height relative to a 640x360 reference canvas. This keeps controls inside the panel on smaller layouts while preventing oversized UI on narrower aspect ratios.

The **Export** button writes `exports/<mod-id>.zip` under the mod save directory. The archive contains the Geode project source, level runtime, project metadata, map/page and level difficulty/star assignments, the selected icon/logo, and all imported `.gdlvl` files. It is buildable with the Geode SDK, but is source rather than a precompiled `.geode` package; compiling it requires a Geode SDK checkout.

The generated project includes a **Built with FanCod API** settings credit and stores its FanCod profile under its own Geode mod save directory, separate from the API mod. Its custom level menu only displays the configured project pages; it does not add Daily, Weekly, Event, or Hyped tabs. The original Geometry Dash menus remain because the output is a Geode mod, not a standalone game.

The generated mod also includes an optional **GDPS address** setting. When blank, it does not register a custom server. When set to a valid `http://` or `https://` base URL, it uses the open-source [Server API](https://github.com/AlphiiGD/server-api) dependency to route Geometry Dash's native online requests to that server. This includes requests initiated by original Geometry Dash menus. Use only a GDPS you trust; server capabilities depend on its implementation.

## Using the example level browser

Studio-imported `.gdlvl` files appear in the Levels browser automatically. To use the legacy folder instead, put `.gdlvl` files in this mod's save directory under `levels/`:

- Windows: `%LOCALAPPDATA%\GeometryDash\geode\save\mods\dorsz215.fancod-api\levels`
- Other platforms: `geode::Mod::get()->getSaveDir() / "levels"`

The Levels browser starts a selected level through Geometry Dash. The original 2.2091 level supplied during development was used only for local validation and is not included in this repository.

## Build and test

Parser tests run without the Geode SDK:

```sh
cmake -S . -B build -DFANCOD_BUILD_GEODE_MOD=OFF
cmake --build build --config Debug
ctest --test-dir build -C Debug --output-on-failure
```

To build the mod locally, set `GEODE_SDK` to a Geode SDK checkout and configure with `FANCOD_BUILD_GEODE_MOD=ON`. The repository workflow packages the mod for Windows, macOS, iOS, and Android using the official Geode build action.

## Compatibility and scope

The mod metadata targets Geometry Dash **2.2091** and Geode **6.1.0**. The supplied 2.2091 `.gdlvl` decoded successfully: both compression layers are valid and all 15 decoded objects match `k48`. The file does not contain a game-version marker, and 2.209 has not been tested with a version-tagged fixture. References describing the file layout include [gdlvl.js](https://github.com/MegaCode111REAL/gdlvl.js#format) and [GD-Levels](https://github.com/fffilya/GD-Levels).

This project builds a Geode mod package, not a standalone Geometry Dash executable. It does not redistribute Geometry Dash code or assets; fan-game creators must supply their own logos, icon art, levels, and any legally required game installation.
