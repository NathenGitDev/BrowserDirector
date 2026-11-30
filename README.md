# BrowserDirector

BrowserDirector is an experimental C++20 browser-engine project focused on the early web.

The goal is to build a native compatibility-oriented engine for historic web documents, rather than simply applying a retro theme to a modern browser.

## Current status

The first milestone establishes a dependency-free C++ core:

- HTML document text extraction
- Basic title and anchor extraction
- Small HTML entity decoder
- Configurable document-size limit
- A command-line inspection application

This is an early parser foundation, **not yet a complete browser**. CSS layout, JavaScript execution, HTTP networking, images, forms, frames, and a graphical interface are future milestones.

## Build

Requires CMake 3.20+ and a C++20 compiler.

```sh
cmake -S . -B build
cmake --build build
./build/browserdirector path/to/page.html
```

On Windows, run the executable from the build directory, for example:

```powershell
.\build\Debug\browserdirector.exe .\examples\welcome.html
```

## Planned architecture

- **Core:** navigation state, document model, URL handling
- **Network:** HTTP/1.0 and HTTP/1.1 transport, redirects, caching
- **HTML:** era-aware parsing and DOM construction
- **CSS:** legacy cascade, selectors, and box layout
- **Scripting:** isolated compatibility runtime for early web APIs
- **Rendering:** text, links, images, tables, frames, and forms
- **Shell:** tabs, history, bookmarks, and developer diagnostics

Compatibility profiles will be explicit and testable. Unsupported legacy features should be reported rather than silently pretending to work.

## License

BSD-3-Clause. See [LICENSE](LICENSE).
