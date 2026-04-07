# Screenshot Tool

A GTK4/Wayland screenshot tool with a gallery, available in three implementations: **Python**, **C**, and **C++**.

Built for Raspberry Pi running a Wayland compositor (e.g. labwc), but works on any Linux system with GTK4 and `grim`/`slurp`.

---

## Features

- Take screenshots: full screen, region selection, or active window
- Optional delay (0–30 seconds)
- Built-in gallery with thumbnails (sorted by newest first)
- Click to copy to clipboard, double-click to open full view
- Right-click context menu: open, copy, delete
- Auto-refreshes gallery when new screenshots are saved
- Dark theme

---

## Requirements

### System tools
```bash
sudo apt install grim slurp
```

- `grim` — screenshot utility for Wayland
- `slurp` — region selection for Wayland

### Python version
```bash
sudo apt install python3-pyqt5
```

### C version
```bash
sudo apt install libgtk-4-dev gcc make
```

### C++ version
```bash
sudo apt install libgtk-4-dev g++ make
```

---

## Building & Running

### Python
```bash
cd python
python3 screenshot_tool.py
```

### C
```bash
cd c
make
./screenshot_tool
```

### C++
```bash
cd cpp
make
./screenshot_tool
```

Or with CMake:
```bash
cd cpp
cmake -B build && cmake --build build
./build/screenshot_tool
```

---

## Screenshots saved to

`~/Pictures/Screenshots/` by default. You can change this in the app.

---

## Project Structure

```
screenshot-tool/
├── python/
│   └── screenshot_tool.py     # PyQt5 version
├── c/
│   ├── main.c                 # GTK4 C version — entry point & capture logic
│   ├── tab_maak.c/h           # "Make screenshot" tab
│   ├── tab_galerij.c/h        # Gallery tab
│   ├── utils.c/h              # Shared helpers
│   ├── app.h                  # Shared AppState struct
│   └── Makefile
└── cpp/
    ├── main.cpp               # GTK4 C++ version (single file)
    ├── Makefile
    └── CMakeLists.txt
```

---

## License

MIT — free to use, modify, and distribute.
