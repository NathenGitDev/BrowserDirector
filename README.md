# BrowserDirector
BrowserDirector is an experimental C++20 browser-engine project focused on the early web. The goal is a native compatibility-oriented engine for historic web documents, not a retro theme wrapped around a modern browser.
## Current implementation
- HTML tokenization, tolerant tree construction, and a lightweight DOM
- HTML character references in text, attributes, `title`, and `textarea`; includes common named entities, decimal/hex numeric references, Unicode UTF-8 output, and invalid-codepoint replacement
- Raw-text handling for `script`, `style`, `textarea`, and `title` contents, so embedded less-than signs are not mistaken for tags
- JavaScript script discovery: inline and external classic scripts, module/data-block classification, document order, and external `async`/`defer` scheduling metadata; scripts are not executed yet
- Basic implied closing of paragraphs and headings, plus common optional-end-tag handling for list and table cells
- URL parsing and relative URL resolution
- HTTP/1.1 GET and HTTPS through optional libcurl, with bounded redirects, timeouts, and response-size limits
- Remote page loading, title/text extraction, and resolved links
- CSS tokenizer, rule/declaration parser, selector matching, specificity, cascade, and inherited computed properties
- CSS box sizing with percentage widths, min/max width and height constraints, border-box sizing, and auto-margin centering
- Initial block/inline flow layout with content, padding, border, and individual side geometry
- Text-run layout with estimated glyph widths, line boxes, word wrapping, left/center/right alignment, and `normal`/`nowrap`/`pre`/`pre-wrap`/`pre-line` whitespace modes, and UTF-8-safe codepoint splitting with malformed-sequence replacement
- Inline <style> blocks and linked <link rel="stylesheet"> resources for remote pages, plus bounded relative local stylesheets for local files
- Local HTML inspection and regression tests
Layout currently handles a subset of CSS lengths and box-model properties, basic block/inline flow, and approximate text metrics. Supported sizing includes pixel and percentage widths, pixel heights, min/max constraints, individual margin/padding sides, horizontal auto-margin centering, and basic adjacent block margin collapsing. Unsupported CSS units and percentage heights are not fully resolved. Explicit pixel, percentage, and unitless line-height values are supported. It creates line boxes and wraps words, but does not paint pixels, shape fonts, perform script-aware font shaping or accurate wide-character metrics, collapse parent/child margins or all margin combinations, or implement the complete CSS formatting model. Selector support is intentionally a subset: type, universal, ID, class, basic attribute selectors, descendant and direct-child combinators, comma groups, and :first-child. Named entity coverage is a practical subset rather than the complete HTML named-character-reference table; unknown references are retained.
## Project layout
```text
app/                         Command-line application
include/browserdirector/     Public engine interfaces
  css/                       CSS tokenizer, parser, selectors, style model
  html/                      HTML parser, tokenizer, entities, and DOM
  js/                        JavaScript script discovery and runtime foundations
  layout/                    CSS box model and flow layout
  network/                   HTTP client API
src/                         Engine implementations
  css/                       CSS parsing and cascade
  html/                       HTML parsing implementation
  layout/                    Box model and text flow implementation
  network/                    HTTP transport
tests/                       Regression tests
```
## Build
Requires CMake 3.20+ and a C++20 compiler. Install libcurl development files to enable HTTP and HTTPS.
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
On Windows, the executable may be under a configuration folder such as build/Debug.
## Roadmap
1. Improve CSS2 selector coverage, pseudo-classes, media rules, and shorthand expansion
2. Improve block formatting, inline line breaking, margin collapsing, and CSS2 layout behavior
3. Decode and render images and text
4. Add forms, tables, and frames
5. Build the browser shell: navigation, history, bookmarks, and diagnostics
6. Add a constrained early-web JavaScript compatibility layer and interpreter
Script discovery is implemented, but JavaScript execution, DOM bindings, timers, and module loading are not yet implemented. Unsupported script types are identified rather than executed. Unsupported legacy features should be reported rather than silently pretending to work.
## License
BSD-3-Clause. See [LICENSE](LICENSE).
