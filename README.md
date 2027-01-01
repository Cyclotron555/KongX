# KongX

A C and GTK 3 launcher for using a local Photoshop 2020 installation through Wine on Ubuntu. The code uses the installed Wine runtime. It does not redistribute Wine, Windows files or Adobe software.

## Run

Build with GCC, Make, pkg-config and GTK 3 development headers. Runtime tools include Wine, wineserver, Bubblewrap and GNU coreutils.

    make
    make test
    make install
    ~/.local/bin/kongx

The first setup expects an existing Photoshop installation in `~/Applications/Photoshop2020/wineprefix`. Close it before copying and leave at least 6 GB free. Setup copies the prefix under `~/.local/share/kongx/photoshop-2020`. It validates the registry files before publishing the copy. An interrupted copy stays in a hidden staging directory. Running setup again leaves an existing complete profile alone. The profile inherits the source's font settings. The launcher checks for the Segoe UI to Tahoma fallback that resolved the blank workspace here.

    kongx --setup
    kongx --check
    kongx --launch
    kongx --launch "/path/to/image.psd"

Launch uses Bubblewrap's separate network namespace and protects the original prefix with a read-only mount. The profile retains normal filesystem access through the Wine Z drive so Photoshop can save documents. This is not a security sandbox. Diagnostics in `~/.local/state/kongx/logs` may include local paths. Review them before sharing.

The status tracks processes started from the current launcher. Photoshop may temporarily stop responding during initialization. Opening a JPEG has been verified on Wine 12.0-rc3. GPU acceleration, PSD round trips and long editing sessions still need testing.

Earlier installations keep the existing profile in `~/.local/share/winforge/photoshop-2020` so an active Wine session can continue uninterrupted.
