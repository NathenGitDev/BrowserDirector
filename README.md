# BrowserDirector

BrowserDirector is an experimental C++20 browser engine focused on compatibility with early-web documents.

## Features

- HTML parsing and a lightweight DOM
- An in-house JavaScript lexer, recursive-descent / Pratt parser, runtime values, lexical environments, function calls, closures, and bounded interpreter for a growing language subset
- Strict XML parsing for XML, XHTML, and SVG documents
- HTTP and HTTPS page loading through optional libcurl
- CSS parsing, selector matching, cascading, and basic block/inline layout
- HarfBuzz text shaping and FreeType glyph rasterization
- FriBidi Unicode bidirectional analysis with visual directional-run ordering
- Software rendering with BMP export
- Native Windows browser window with address bar, navigation history, and scrolling
- Regression tests for the engine's core components

## Build

Requires CMake 3.20+, a C++20 compiler, FreeType, HarfBuzz, and FriBidi. Linux builds also use Fontconfig. Install libcurl development files to enable network access.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

On Windows, install the font libraries with vcpkg and configure CMake with its toolchain:

```powershell
vcpkg install freetype fribidi harfbuzz[freetype] --triplet x64-windows
cmake -S . -B build -DCMAKE_TOOLCHAIN_FILE="$env:VCPKG_INSTALLATION_ROOT/scripts/buildsystems/vcpkg.cmake"
```

On Windows, launch the graphical browser:

```powershell
.\build\Release\browserdirector.exe
```

On Linux, install the required development packages (for example, `libfreetype-dev`, `libharfbuzz-dev`, `libfontconfig1-dev`, `libfribidi-dev`, and `fonts-dejavu-core`). The current executable is command-line based:

```sh
./build/browserdirector path/to/page.html
./build/browserdirector https://example.com/
```

To export a local HTML or XML document as a BMP image:

```sh
./build/browserdirector --render page.html page.bmp
```

## Current limitations

BrowserDirector implements a subset of HTML and CSS. JavaScript script elements are discovered; an original in-house lexer, parser, and tree-walking interpreter execute a limited subset including variables, expressions, arrays, objects, property assignment, conditionals, bounded loops, named functions, recursion, and lexical closures. Function expressions, modules, bytecode compilation, garbage collection, and browser APIs are still under development. No third-party JavaScript runtime is used. The Windows viewer does not yet support decoded images, clickable links, or external stylesheet fetching. Text shaping and glyph rasterization use HarfBuzz and FreeType with installed system fonts. FriBidi resolves paragraph embedding levels and visual run order. Layout splits mixed-direction text into logical-order shaping runs before HarfBuzz shaping, passes each run's resolved direction to HarfBuzz (including RTL punctuation mirroring), supports inherited `direction` and inline `unicode-bidi` embedding, override, isolate, isolate-override, and plaintext controls. CSS parsing now handles quoted values, comments, nested function values, and braces within values. Selector matching supports selector groups, attribute operators, and common structural pseudo-classes, with matching-branch specificity in the cascade. The cascade resolves inherited relative font sizes, and layout supports em/rem and common physical units. Nested CSS at-rules, the full selector grammar, full CSS inline formatting-context behavior, grapheme-aware caret geometry, text selection, and caret navigation are not implemented; the current engine has no editable text-control pipeline.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
