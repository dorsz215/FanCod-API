# FanCod API

A Geode toolkit for building Geometry Dash fan-game experiences. The repository includes a small example mod with a custom level browser, plus reusable C++ APIs for level files, PNG assets, icons, menus, and per-game save profiles.

## Features

- **`.gdlvl` levels:** reads the Geometry Dash compact plist dialect, nested base64url/gzip data, object header, and object records. A Geode adapter turns a loaded file into a `GJGameLevel`; the example mod adds a FanCod button to the main menu and lists playable `.gdlvl` files.
- **PNG logos and assets:** load user-provided PNG files directly as Cocos sprites with `runtime::loadPngSprite`.
- **Custom icons:** register named icon definitions with `runtime::IconRegistry` and load their sprites for a fan-game UI.
- **Separate save profiles:** `runtime::ProfileStore::open("my-game")` stores JSON in a profile-specific folder under this mod's Geode save directory.
- **Themed level menu:** open `runtime::LevelMenu::scene(theme)` with a custom background and accent color.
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

## Using the example level browser

Put `.gdlvl` files in this mod's save directory under `levels/`:

- Windows: `%LOCALAPPDATA%\GeometryDash\geode\save\mods\dorsz215.fancod-api\levels`
- Other platforms: `geode::Mod::get()->getSaveDir() / "levels"`

The example browser opens from the FanCod button on the main menu and starts a selected level through Geometry Dash. The original 2.2091 level supplied during development was used only for local validation and is not included in this repository.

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
