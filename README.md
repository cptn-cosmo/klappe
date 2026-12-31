# Klappe

A Kirigami front end for [GPU Screen Recorder](https://git.dec05eba.com/gpu-screen-recorder/about/).
It shows the few settings that matter. **Show all options** reveals the rest.

![Klappe](screenshots/klappe.png)

- **Record** a screen, a window, a region or a camera, with pause and resume
- **Replay** keeps the last moments in a buffer and saves them on demand
- **Stream** to Twitch, YouTube or your own server
- Record to a file while a replay or stream is running
- Can show mouse clicks and pressed keys, only in the video and not on your screen
- Keeps recording in the tray when the window is closed
- Global shortcuts for start/stop, pause and save replay (no keys assigned by default)

## Screenshots

Ready, recording, and with a dark color scheme:

![Klappe when ready, while recording, and with a dark color scheme](screenshots/overview.png)

A click and pressed keys in a recorded video:

![A frame of a video with a ring around the mouse pointer and key presses at the bottom](screenshots/keys.png)

With all options shown:

![Klappe with all options shown](screenshots/options.png)

## Build

Needs Qt 6.6, KDE Frameworks 6.8, Kirigami Addons 1.4, libwayland, libxkbcommon, the OpenGL ES headers
and a `gpu-screen-recorder` with the `-ipc` option (tested with 6.2.4).

```sh
cmake -B build -G Ninja -DCMAKE_INSTALL_PREFIX=/usr -DCMAKE_BUILD_TYPE=RelWithDebInfo
cmake --build build
ctest --test-dir build
sudo cmake --install build
```

## Notes

- Settings are stored in `~/.config/klapperc`. This includes the stream key, in plain text.
- Showing clicks or keys needs read access to `/dev/input`, usually by being in the `input` group.
  Every program you run can then read your input, not just Klappe. Klappe only reads it
  during a recording that shows clicks or keys.
- Clicks can be shown when recording a screen or a region, in Plasma or on X11. Tapping a touchpad
  is not noticed, only pressing it.
- Audio-only recording is left out because it crashes GPU Screen Recorder 6.2.4.

## License

GPL-3.0-or-later
