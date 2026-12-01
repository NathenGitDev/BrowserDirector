#pragma once

#include "browserdirector/html/dom.hpp"

#include <cstddef>
#include <string>
#include <vector>

namespace browserdirector::js {

enum class ScriptKind {
    Classic,
    ModuleUnsupported,
    DataBlock
};

enum class ScriptScheduling {
    ParserBlocking,
    Defer,
    Async
};

struct Script {
    std::size_t document_order{0};
    ScriptKind kind{ScriptKind::Classic};
    ScriptScheduling scheduling{ScriptScheduling::ParserBlocking};
    bool external{false};
    bool has_nomodule{false};
    std::string source_url;
    std::string code;
    std::string declared_type;
};

struct ScriptDiscoveryOptions {
    std::size_t maximum_scripts{256};
    std::size_t maximum_inline_script_bytes{1024U * 1024U};
};

struct ScriptDiscoveryResult {
    std::vector<Script> scripts;
    std::size_t ignored_script_count{0};
    std::size_t rejected_script_count{0};
    std::size_t inline_bytes{0};
};

// Discovers script elements without fetching resources or executing code.
// Results preserve document order; a future scheduler can apply browser rules.
[[nodiscard]] ScriptDiscoveryResult discover_scripts(
    const html::Node& document,
    ScriptDiscoveryOptions options = {});

} // namespace browserdirector::js
