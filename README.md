# BrowserDirector

BrowserDirector is an experimental C++20 browser-engine project focused on the early web.

The goal is a native compatibility-oriented engine for historic web documents, not a retro theme wrapped around a modern browser.

## Current implementation

- Dependency-free HTML tokenization (comments, doctypes, start/end tags, quoted and unquoted attributes)
- Lightweight DOM tree with parent links, attributes, text extraction, and element lookup
- Tolerant tree construction with common optional-end-tag handling
- URL parsing, origin/request-target generation, and relative URL resolution
- Configurable HTML input and node-count limits
- Original command-line HTML inspection tool

This remains an engine foundation, not a complete browser. It does not yet fetch remote pages, execute JavaScript, perform CSS layout, decode images, or provide a graphical interface. The URL module currently parses and resolves URLs; it is not an HTTP transport.

## Project layout

```text
app/                         Command-line application
include/browserdirector/     Public engine interfaces
  html/                      HTML tokenizer, DOM, and parser APIs
src/                         Engine implementations
  html/                      HTML parsing implementation
tests/                       Regression tests
```

## Build and test

Requires CMake 3.20+ and a C++20 compiler.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
./build/browserdirector path/to/page.html
```

On Windows, the executable may be under a configuration folder such as `build/Debug`.

## Roadmap

1. HTTP/1.0 and HTTP/1.1 networking, redirects, and resource loading
2. Legacy HTML parsing refinements, forms, tables, and frames
3. CSS 1/2 cascade and layout
4. Image decoding and document rendering
5. A constrained early-web JavaScript compatibility layer
6. Browser shell: navigation, history, bookmarks, and diagnostics

Compatibility behavior will be explicit and testable. Unsupported legacy features should be reported rather than silently pretending to work.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
