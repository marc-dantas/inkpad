# Inkpad
A simple whiteboarding program.

<img src="./screenshot.png" width="800" alt="Screenshot">

## Getting started

### Download Inkpad
Get pre-built Inkpad binaries in the [releases page](https://github.com/marc-dantas/inkpad/releases/latest).

### Building from source-code

#### Dependencies
Inkpad depends on [Raylib](https://www.raylib.com/).

#### Instruction
Clone the repository and build Inkpad using [`nob`](https://github.com/tsoding/nob.h).

```console
$ cc -o nob nob.c
$ ./nob pack && ./nob release <PLATFORM>
```

Provide one of the following `<PLATFORM>` arguments below to `nob release` to build for your platform:
- `linux-x86_64`: build for Linux x86_64
- `windows-x86_64`: build for Windows x86_64 (using [mingw-w64](https://en.wikipedia.org/wiki/MinGW))

After build, the executable will be inside `bin/<PLATFORM>/` subdirectory.

#### Installation (optional)
If you are on Linux, you can move the compiled executable to `/usr/local/bin`
to be able to run it from the terminal, you can even create a `*.desktop` file
to make your system threat it as a proper application.

If you are on Windows, you can put it anywhere you want and then create a
shortcut to desktop, start menu and/or taskbar.

## Manual
Read the full manual [here](./MANUAL.md).

---

> Copyright(C) 2026 Marcio Dantas
