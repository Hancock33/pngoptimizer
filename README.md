# PngOptimizer ![PngOptimizer logo](projects/pngoptimizer/gtk/logo48.png)

Graphical and command-line tools that optimise PNG files and convert other lossless formats (GIF, BMP, TGA) into optimised PNG files, running on Windows and Linux. PngOptimizer is by Hadrien Nilsson ([psydk.org](http://psydk.org/pngoptimizer)).

**PNG files are optimised in place. In the graphical application, turn on "Back up old PNG files" to keep the originals.**

## Differences from upstream

This is a fork of [hadrien-psydk/pngoptimizer](https://github.com/hadrien-psydk/pngoptimizer), starting from version 2.7.

| Area | Upstream 2.7 | This fork (2.7.1) |
| --- | --- | --- |
| Batches | One file at a time | Several files at once, set with the "Jobs" option or `-Jobs` |
| Cancelling | Not available | Esc or the menu in the graphical application |
| Writing files | The new file is written straight to its destination | Written to a temporary file first, then swapped into place |
| Closing during a batch (Windows) | Does not wait for the batch | Waits for the files in progress |
| Spelling | American English | British English. Setting names and command-line options are unchanged |
| Builds | No GitHub workflow | Built and tested on Windows and Linux, with releases from `v` tags |

## Features

| Feature | Details |
| --- | --- |
| Input formats | PNG, APNG, GIF (animated GIFs become APNG), BMP, TGA |
| Several files at once | The number is chosen automatically, or set with the "Jobs" option |
| Cancelling | Graphical application: Esc or the menu. Files in progress are finished |
| Safe writing | An output file is written completely before it replaces the old one |
| Chunk options | Keep, remove or force the background colour, textual data and pixel dimensions |

## Usage

### Graphical application

Drop files or folders onto the window. Right-click it (Windows) or open the menu (Linux) for the options. On Windows:

| Keys | Action |
| --- | --- |
| Ctrl+V / Shift+Insert | Paste a screenshot |
| Esc | Cancel the optimisation |
| Ctrl+Delete | Clear the list |

### Command line

```bash
pngoptimizercl icon.png
pngoptimizercl -file:"*.png|*.bmp"
pngoptimizercl -file:"gfx/" -Jobs:4
pngoptimizercl -stdio < icon.png > icon2.png
```

Run it without arguments to display the usage. All the options are described in the [PngOptimizer](projects/pngoptimizer/Readme.txt) and [PngOptimizerCL](projects/pngoptimizercl/Readme.txt) Readme files.

## Building on Windows

Requirements: Visual Studio 2019, or a later version with the v142 (VS 2019) build tools.

1. Open `projects/pngoptimizer/PngOptimizer.sln`, or `projects/pngoptimizercl/PngOptimizerCL.sln` for the command-line tool.
2. Build the solution in Debug or Release mode, for Win32 (x86) or x64.

The executable is written to the `Win32-Debug`, `Win32-Release`, `x64-Debug` or `x64-Release` sub-directory of the project directory.

## Building on Linux

Requirements: the build tools, and the GTK+ 3 development library for the graphical application.

```bash
sudo apt install build-essential libgtk-3-dev     # Debian/Ubuntu
make
sudo make install
```

This builds and installs both applications in release mode. To build only one, run `make` in `projects/pngoptimizer` or `projects/pngoptimizercl`. These builds use debug mode unless you pass `CONFIG=release`, and are written to `linux-debug/` or `linux-release/`.

`make` also accepts the targets `clean`, `run`, `install`, `uninstall` and `cov`. See the top of `sdk/chulib.mk`.

## Unit tests

On Linux:

```bash
bash unit_tests/run-all.sh
```

On Windows, build `unit_tests/chustd_ut/chustd_ut.sln` and `unit_tests/poeng_ut/poeng_ut.sln`, then run each program from its own `unit_tests` directory, as the tests use relative paths.

## Continuous integration and releases

The [Build workflow](.github/workflows/windows.yml) runs on every push and pull request. It builds and tests on Windows (x64 and x86) and Linux, and the Windows builds can be downloaded from the workflow run.

Pushing a tag starting with `v`, such as `v2.7.1`, creates a GitHub release with the Windows builds. The release does not wait for the Linux build, so check that it passes first.

## Packaging

| System | Command |
| --- | --- |
| Windows | `distrib/make-distrib.bat` |
| Linux | `distrib/make-distrib.sh` |

The packages are created in `distrib/download`. On Linux, the top-level Makefile is also useful for creating a binary Debian package.

## License

| Component | License |
| --- | --- |
| PngOptimizer and PngOptimizerCL (`projects`) | GNU General Public License |
| poeng library (`sdk`) | GNU Lesser General Public License |
| chuwin32 and chustd libraries (`sdk`) | zlib licence |
| zlib library, used by chustd | zlib licence |
| Google Test, used by `unit_tests` | New BSD licence |
