# BrowserDirector

BrowserDirector is an experimental C++20 browser engine focused on compatibility with early-web documents.

## Features

- HTML parsing and a lightweight DOM
- Strict XML parsing for XML, XHTML, and SVG documents
- HTTP and HTTPS page loading through optional libcurl
- CSS parsing, selector matching, cascading, and basic block/inline layout
- HarfBuzz text shaping and FreeType glyph rasterization\n- Software rendering with BMP export
- Native Windows browser window with address bar, navigation history, and scrolling
- Regression tests for the engine's core components

## Build

Requires CMake 3.20+ and a C++20 compiler. Install libcurl development files to enable network access.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

On Windows, launch the graphical browser:

```powershell
.\build\Release\browserdirector.exe
```

On Linux and other supported non-Windows build environments, the current executable is command-line based:

```sh
./build/browserdirector path/to/page.html
./build/browserdirector https://example.com/
```

To export a local HTML or XML document as a BMP image:

```sh
./build/browserdirector --render page.html page.bmp
```

## Current limitations

BrowserDirector implements a subset of HTML and CSS. JavaScript is discovered but not executed. The Windows viewer does not yet support decoded images, clickable links, or external stylesheet fetching. Text shaping and glyph rasterization use HarfBuzz and FreeType with installed system fonts.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
