# BrowserDirector
BrowserDirector is an experimental C++20 browser-engine project focused on the early web. The goal is a native compatibility-oriented engine for historic web documents, not a retro theme wrapped around a modern browser.
## Current implementation
- HTML tokenization, tolerant tree construction, and a lightweight DOM
- A separate well-formed XML parser that shares the DOM, supports XML declarations, qualified namespace names, comments, CDATA, quoted attributes, and predefined/numeric entities; DTDs and external entities are deliberately disabled
- Local `.xml`, `.xhtml`, `.xht`, and `.svg` files (or XML-declaration documents) use strict XML parsing before entering the shared style/layout pipeline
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
- Renderer-independent paint display lists with background fills, solid border strips, text colors, and text draw commands
- CPU software rasterizer with clipped rectangle fills, alpha compositing, a built-in 5x7 bitmap font, and 24-bit BMP export
- Text-run layout with estimated glyph widths, line boxes, word wrapping, left/center/right alignment, and `normal`/`nowrap`/`pre`/`pre-wrap`/`pre-line` whitespace modes, and UTF-8-safe codepoint splitting with malformed-sequence replacement
- Inline <style> blocks and linked <link rel="stylesheet"> resources for remote pages, plus bounded relative local stylesheets for local files
- Local HTML inspection and regression tests
Layout currently handles a subset of CSS lengths and box-model properties, basic block/inline flow, and approximate text metrics. Supported sizing includes pixel and percentage widths, pixel heights, min/max constraints, individual margin/padding sides, horizontal auto-margin centering, and basic adjacent block margin collapsing. Unsupported CSS units and percentage heights are not fully resolved. Explicit pixel, percentage, and unitless line-height values are supported. It creates line boxes and wraps words. The software rasterizer can paint pixels and basic ASCII bitmap text into BMP images, but it does not shape fonts, perform script-aware font shaping, or provide accurate wide-character metrics, collapse parent/child margins or all margin combinations, or implement the complete CSS formatting model. Selector support is intentionally a subset: type, universal, ID, class, basic attribute selectors, descendant and direct-child combinators, comma groups, and :first-child. Named entity coverage is a practical subset rather than the complete HTML named-character-reference table; unknown references are retained.
## Project layout
```text
app/                         Command-line application
include/browserdirector/     Public engine interfaces
  css/                       CSS tokenizer, parser, selectors, style model
  html/                      HTML parser, tokenizer, entities, and DOM
  js/                        JavaScript script discovery and runtime foundations
  layout/                    CSS box model and flow layout
  paint/                     Display lists and software rasterization
  network/                   HTTP client API
src/                         Engine implementations
  css/                       CSS parsing and cascade
  html/                       HTML parsing implementation
  layout/                    Box model and text flow implementation
  paint/                     Software pixel renderer and BMP writer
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
./build/browserdirector path/to/feed.xml
./build/browserdirector http://example.com/
./build/browserdirector https://example.com/
```
Render a local HTML/XML document into a full-page BMP image (viewport width defaults to 1024 CSS pixels):
```sh
./build/browserdirector --render path/to/page.html page.bmp
./build/browserdirector --render path/to/page.html page.bmp 1280
```

On Windows, launching `browserdirector` opens the native graphical browser window. Enter an HTTP/HTTPS URL or a local HTML/XML file in the address bar; use Enter or Go to navigate, Ctrl+L to focus the address bar, F5 to reload, Alt+Left/Right for history, and the mouse wheel or scrollbar to scroll. `browserdirector_cli` retains the command-line inspection and `--render` BMP export tools. On non-Windows platforms, `browserdirector` remains the CLI executable until another native window backend is added.

The software surface is bounded to 16384 pixels per dimension and 64 million pixels total. The Windows viewer currently paints the engine's supported HTML/CSS subset and inline styles; JavaScript execution, image decoding, clickable links, external stylesheet fetching in the native shell, and full font shaping are not implemented. The built-in bitmap font maps lowercase ASCII to uppercase and uses a replacement glyph for unsupported Unicode.
## Roadmap
1. Improve CSS2 selector coverage, pseudo-classes, media rules, and shorthand expansion
2. Improve block formatting, inline line breaking, margin collapsing, and CSS2 layout behavior
3. Add a native interactive window, image decoding, and proper font shaping on top of the software rasterizer
4. Add forms, tables, and frames
5. Build the browser shell: navigation, history, bookmarks, and diagnostics
6. Add a constrained early-web JavaScript compatibility layer and interpreter
Script discovery is implemented, but JavaScript execution, DOM bindings, timers, and module loading are not yet implemented. Unsupported script types are identified rather than executed. Unsupported legacy features should be reported rather than silently pretending to work.
## Network security notes

The libcurl transport intentionally creates and cleans up a fresh easy handle for every HTTP request. Handles are not pooled, reset, or reused between navigations. This keeps per-transfer authentication and TLS configuration from carrying over between unrelated requests; if authentication or custom CA configuration is introduced later, it must preserve this isolation.

Both the initial transfer and redirects are restricted to `http` and `https`. Other libcurl protocols, including file, FTP, SMB, and Gopher, are not enabled. The header callback also checks multiplication overflow before processing callback buffer lengths.

These safeguards address the relevant usage patterns described in CVE-2026-11856 (cross-origin Digest state), CVE-2026-11564 (native CA trust persistence), and CVE-2026-5773 (SMB connection reuse). BrowserDirector does not call `curl_easy_reset()` or configure HTTP/2 stream dependencies, the trigger sequence for CVE-2026-10536. This is an implementation-specific assessment, not a guarantee that every libcurl version is free of vulnerabilities; keep the system libcurl package updated.

## License
BSD-3-Clause. See [LICENSE](LICENSE).
