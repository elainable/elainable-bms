# elainable-bms

A 7-key BMS rhythm game for Linux.

## Build

```
make install    # Fedora: installs the libraries
make release    # builds build/release/
```

Needs: raylib, libsndfile, alsa-lib, PipeWire.

## Run

```
./build/release/elainable-bms
```

Keep `elainable-bms` and `elainable-bms-input` in the same folder.
Keyboard input needs `sudo` or your user in the `input` group.

## First start

1. Press **F1** → **Music folders** → **Browse...** and add a folder with BMS charts.
2. Pick a song, choose a gauge with **Left / Right**, press **Enter**.

Default keys: **Left Shift** (scratch), **S D F Space J K L**.

## Files

- Settings: `~/.config/elainable-bms/config`
- Skins: `~/.config/elainable-bms/skins/<name>/skin.ini`

## License

Copyright (C) 2026 yaejunim@gmail.com

elainable-bms is free software, licensed under the
GNU Lesser General Public License version 2.1 or (at your option) any later version.
See [LICENSE](LICENSE).
