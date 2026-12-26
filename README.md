# SoapyTweak

Universal SoapySDR proxy driver and native GTK 3 control panel to tweak hardware-specific settings (`ArgInfo` / `writeSetting`) and RX antenna ports in real time for any SDR application (Gqrx, SDR++, CubicSDR, GNU Radio, etc.).

## Features
- **Universal SoapySDR module (`driver=tweak`)**: Automatically wraps any installed SoapySDR hardware driver without `LD_PRELOAD`.
- **Native GTK 3 GUI (`soapytweak`)**: Adapts automatically to your desktop theme (KDE Breeze, GNOME Adwaita, etc.).
- **Opt-in RX antenna selector**: Displays an RX antenna dropdown when the SDR supports multiple ports, disabled by default (**Manage Antenna** checkbox) to avoid conflicts with applications like Gqrx that already handle antenna switching.
- **Automatic per-device profile persistence**: Saves and restores settings automatically in `~/.config/soapytweak/<driver>_<serial>.json`.
- **One-click factory reset**: Restores all driver default settings via the **Reset Defaults** button.

## Dependencies
- **Build tools**: `cmake` (>= 3.10), C++11 compiler (`g++` / `clang++`), `make`
- **SoapySDR development headers**: `libsoapysdr-dev` (SoapySDR 0.8+)
- **Python & GTK 3 bindings**: `python3`, `python3-gi`, `gir1.2-gtk-3.0`

### Installing dependencies on Linux
**Debian / Ubuntu / Linux Mint:**
```bash
sudo apt update
sudo apt install build-essential cmake libsoapysdr-dev python3-gi gir1.2-gtk-3.0
```

**Fedora:**
```bash
sudo dnf install gcc-c++ cmake SoapySDR-devel python3-gobject gtk3
```

**Arch Linux:**
```bash
sudo pacman -S base-devel cmake soapysdr python-gobject gtk3
```

## Build & Install
```bash
mkdir build && cd build
cmake ..
make -j$(nproc)
sudo make install
```

Verify installation:
```bash
SoapySDRUtil --find="driver=tweak"
```

## Usage
1. In **Gqrx**, **SDR++**, or **CubicSDR**, select **`[SoapyTweak] <Your SDR>`** as the input device.
2. Start reception, then run **`soapytweak`** at any time to open the live hardware control panel.

## Uninstall
From the `build` directory:
```bash
sudo make uninstall
```

## Acknowledgments
- Special thanks to **[Pothosware](https://github.com)** for creating and maintaining **[SoapySDR](https://github.com)**.

## License
This project is licensed under the **MIT License** — see the [LICENSE](LICENSE) file for details.
