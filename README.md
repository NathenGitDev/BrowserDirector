# BrowserDirector

BrowserDirector is an experimental C++20 browser-engine project focused on the early web. The goal is a native compatibility-oriented engine for historic web documents, not a retro theme wrapped around a modern browser.

## Current implementation

- HTML tokenization and a lightweight DOM tree
- Tolerant tree construction for common omitted end tags
- URL parsing and relative URL resolution
- HTTP/1.1 GET transport through optional libcurl
- HTTPS support through libcurl with its normal certificate verification
- Bounded redirects, connection/total timeouts, and response-size limits
- Remote page loading into a parsed title, readable text, and resolved links
- Local HTML inspection and regression tests

The HTTP layer is optional at build time. If libcurl is not found, local-file parsing still builds and remote navigation reports a clear diagnostic. This is not yet a complete browser: CSS layout, images, JavaScript, forms, frames, and a graphical interface remain future milestones.

## Project layout

```text
app/                         Command-line application
include/browserdirector/     Public engine interfaces
  html/                      HTML tokenizer, DOM, and parser
  network/                   HTTP client API
src/                         Engine implementations
  html/                      HTML parsing implementation
  network/                   HTTP transport
tests/                       Regression tests
```

## Build

Requires CMake 3.20+ and a C++20 compiler. Install libcurl development files to enable HTTP and HTTPS page loading.

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Run against a local document or a remote URL:

```sh
./build/browserdirector path/to/page.html
./build/browserdirector http://example.com/
./build/browserdirector https://example.com/
```

On Windows, the executable may be under a configuration folder such as `build/Debug`.

## Roadmap

1. Expand legacy HTML parsing, character encodings, forms, tables, and frames
2. CSS 1/2 cascade and layout
3. Image decoding and document rendering
4. A constrained early-web JavaScript compatibility layer
5. Browser shell: navigation, history, bookmarks, and diagnostics

Compatibility behavior will be explicit and testable. Unsupported legacy features should be reported rather than silently pretending to work.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
