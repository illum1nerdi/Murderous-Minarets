# Reference build

The original game, recompiled to run on Windows, for checking how the original
behaves. The new game shares no code with it: nesrecomp is under the PolyForm
Noncommercial license, and its code stays in this folder.

Fetch the tools from this folder:

    git clone https://github.com/mstan/nesrecomp
    git -C nesrecomp checkout 992c30c236c00269000fcf604d7fc20fdee644ea
    git -C nesrecomp submodule update --init --recursive
    git clone https://github.com/RetroPortingToolKit/recomp-ui
    git -C recomp-ui checkout 224521725a775887d508aa7ad001f2a04fc4d166
    git -C recomp-ui submodule update --init --recursive

Build, from the folder above:

    powershell -ExecutionPolicy Bypass -File reference\nesrecomp\tools\build_cycle_windows.ps1 -ProjectRoot reference -Rom "Rom\Deadly Towers (USA).nes" -BuildDir build-dev

The Japanese release builds the same way from a folder of its own, say `reference/build-japan`, with
copies of `CMakeLists.txt` and `game.toml`, and its own `cyc_seeds.txt`:

    python reference/tools/japanese_seeds.py reference/cyc_seeds.txt reference/build-japan/cyc_seeds.txt
    powershell -ExecutionPolicy Bypass -File reference\nesrecomp\tools\build_cycle_windows.ps1 -ProjectRoot reference\build-japan -Rom "Rom\Mashou (Japan).nes" -BuildDir build -RecompUi reference\recomp-ui

`tools/discover_routes.py` writes input schedules for `--input`. Record a run with
`--frame-log FILE`, then compare the new game with `tests/compare_reference.py`.
