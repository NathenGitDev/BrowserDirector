# Network module

The HTTP client uses libcurl when CMake finds it. Requests use HTTP/1.1, retain libcurl's TLS certificate verification defaults, follow a bounded number of redirects, restrict protocols to HTTP/HTTPS, and enforce connection, total-time, and response-size limits.

The transport is deliberately separate from URL parsing and HTML parsing. This makes it possible to test and replace networking without coupling it to document structure.

Without libcurl, the engine still builds; remote loads return an explicit diagnostic instead of silently failing.
