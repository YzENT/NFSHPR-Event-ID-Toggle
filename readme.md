# NFSHPR Event Overlay
Renders event name in the top corner (user's choice) of the game for appropriate car selection. Works for `RACE` and `MOST WANTED` events only.

## Installing
Either build the DLL by following the steps below, or head to releases tab and copy files into the game folder. 

Place `d3d11.dll`, `events.json`, and `settings.cfg` within the same directory of the executable `NFS11Remastered.exe` as shown below.

![Installation Example](images/Screenshot%202026-07-14%20230740.png)


## Building the DLL

Requirements:
- Visual Studio 2022 or newer
- CMake 3.20 or newer
- The Windows SDK
- x64 build support

Open up a terminal and execute the commands as follows:
```bat
cd <wherever you cloned the repo>
mkdir build && cd build
cmake .. -G "Visual Studio 17 2022" -A x64
cmake --build . --config Release
```

The resulting DLL can be found under `build\out\Release\d3d11.dll`.

## Customizing Display Configuration

`settings.cfg` is the config file that's read to determine where and how the UI is placed within the game. Parameters include:

- `ToggleOverlay`: keybind to enable/disable the overlay. Default: `CTRL+O`
- `OverlayPosition`: parameter that determines which corner the overlay texts are displayed at. Use: `TOP_LEFT`, `TOP_RIGHT`, `BOTTOM_LEFT`, or `BOTTOM_RIGHT`
- `FontSize`: parameter that controls size of the font

Supported keybind modifiers are `CTRL`, `ALT`, and `SHIFT`. Supported keys include `A-Z`, `F1-F12`, `INSERT`, `DELETE`, `HOME`, `END`, `PAGEUP`, and `PAGEDOWN`.

Example:

```cfg
ToggleOverlay: CTRL+O
OverlayPosition: TOP_LEFT
FontSize: 20.0
```

## Customizing Data Configuration

`events.json` is the json file where it stores the respective event ID and their relative names. It is formatted as:

```bat
{
    ID: XX XX XX XX # 4 bytes hex
    Name: YYYY # name of the event
    Comment: ZZZ # Usually left empty for race events, only applicable for MW events
}
```
Note: 
- Not all `comment` fields are labelled for every event. When left empty, they display as *`N/A`* within the overlay.
- Both files (`settings.cfg` & `events.json`) are hot-swappable, meaning you don't have to restart the game to reflect changes if the files are modified. Changes are reflected in real-time once you modified the files.


## Screenshots

### Successful Install (See Top Left)

![Successful install screenshot](images/Screenshot%202026-07-14%20225739.png)

![Example overlay 1](images/Screenshot%202026-07-14%20225825.png)

![Example overlay 2](images/Screenshot%202026-07-14%20225841.png)

## Notes
- As mentioned previously, this only works for race and MW events. You are more than welcomed to modify the `events.json` file to make it work with arms race, interceptor, and hot pursuit events, but I will not be accepting pull requests on those.
- You are however, welcomed to create pull requests on `events.json`, specifically for most wanted events by adding useful comments. i.e: which direction, time of day of event, etc... That may be useful to help distinguish the spawn points.
- If you can't tell, I vibe-coded this absolute piece of garbo and I don't plan to maintain it 😎😎👍