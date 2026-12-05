# FanCod API

This first milestone provides a C++ parser and Geode adapter for Geometry Dash `.gdlvl` files. It focuses only on loading level data; it does not include a level browser, Studio, project generator, custom assets, or save profiles.

## What it loads

The parser reads the compact plist XML used by `.gdlvl`, decodes its nested base64url/gzip payloads through a supplied decoder, retains the original plist and encoded level string, and exposes the level name, header tokens, object properties, and optional declared object count. The Geode adapter reads a file and can create a `GJGameLevel` from the parsed level.

The parser is independent of Geode and can be used with a caller-provided decoder:

```cpp
auto level = fancod::gdlvl::load(fileText, decodeBase64UrlGzip);
```

In a Geode mod, use the adapter:

```cpp
auto parsed = fancod::runtime::loadGdlvl(path);
if (!parsed) {
    log::error("Could not load level: {}", parsed.unwrapErr());
    return;
}

auto playable = fancod::runtime::createPlayableLevel(parsed.unwrap());
if (!playable) {
    log::error("Could not create game level: {}", playable.unwrapErr());
    return;
}
```

Include `fancod/gdlvl.hpp` for the standalone parser or `fancod/geode_gdlvl.hpp` for the Geode adapter.

## Build and test

The parser and its focused tests build without the Geode SDK:

```sh
cmake -S . -B build -DFANCOD_BUILD_GEODE_MOD=OFF
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

To build the Geode plugin and adapter, set `GEODE_SDK` to a Geode SDK checkout and configure with `FANCOD_BUILD_GEODE_MOD=ON`. The workflow runs the parser tests and builds the plugin for Windows, macOS, iOS, and Android.

## Compatibility

The provided 2.2091 level file was used for local validation: its two compressed payloads decoded and all 15 parsed objects matched its declared `k48` count. That user-provided fixture is not included in the repository. The format does not contain a game-version marker, and compatibility with other versions is not claimed without version-specific fixtures. References describing the layout include [gdlvl.js](https://github.com/MegaCode111REAL/gdlvl.js#format) and [GD-Levels](https://github.com/fffilya/GD-Levels).
