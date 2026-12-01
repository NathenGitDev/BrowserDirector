#include "browserdirector/html/parser.hpp"
#include "browserdirector/js/script.hpp"

#include <cassert>
#include <iostream>

int main() {
    using namespace browserdirector;

    html::Parser parser;
    auto document = parser.parse(
        "<html><head>"
        "<script>window.first = 1;</script>"
        "<script src='/classic.js'></script>"
        "<script src='/deferred.js' defer></script>"
        "<script src='/async.js' async></script>"
        "<script type='module' src='/module.js'></script>"
        "<script type='application/json'>{\"theme\":\"retro\"}</script>"
        "<script type='text/javascript; charset=utf-8'>window.last = 2;</script>"
        "</head><body><p>content</p></body></html>");

    const auto discovered = js::discover_scripts(*document);
    assert(discovered.scripts.size() == 7);
    assert(discovered.ignored_script_count == 1);
    assert(discovered.rejected_script_count == 0);

    const auto& first = discovered.scripts[0];
    assert(first.kind == js::ScriptKind::Classic);
    assert(!first.external);
    assert(first.scheduling == js::ScriptScheduling::ParserBlocking);
    assert(first.code == "window.first = 1;");

    const auto& classic = discovered.scripts[1];
    assert(classic.external && classic.source_url == "/classic.js");
    assert(classic.scheduling == js::ScriptScheduling::ParserBlocking);

    assert(discovered.scripts[2].scheduling == js::ScriptScheduling::Defer);
    assert(discovered.scripts[3].scheduling == js::ScriptScheduling::Async);
    assert(discovered.scripts[4].kind == js::ScriptKind::ModuleUnsupported);
    assert(discovered.scripts[5].kind == js::ScriptKind::DataBlock);
    assert(discovered.scripts[6].declared_type == "text/javascript; charset=utf-8");
    assert(discovered.scripts[6].code == "window.last = 2;");
    for (std::size_t i = 0; i < discovered.scripts.size(); ++i)
        assert(discovered.scripts[i].document_order == i);

    auto limited_document = parser.parse(
        "<script>12345</script><script>this one is too long</script><script>x</script>");
    const auto limited = js::discover_scripts(*limited_document,
        {.maximum_scripts = 3, .maximum_inline_script_bytes = 6});
    assert(limited.scripts.size() == 2);
    assert(limited.rejected_script_count == 1);
    assert(limited.scripts[0].document_order == 0);
    assert(limited.scripts[1].document_order == 2);

    auto boolean_attributes = parser.parse(
        "<script src='/legacy.js' async=''></script>"
        "<script src='/defer.js' defer=''></script>"
        "<script nomodule>window.legacy = true;</script>");
    const auto boolean_result = js::discover_scripts(*boolean_attributes);
    assert(boolean_result.scripts.size() == 3);
    assert(boolean_result.scripts[0].scheduling == js::ScriptScheduling::Async);
    assert(boolean_result.scripts[1].scheduling == js::ScriptScheduling::Defer);
    assert(boolean_result.scripts[2].has_nomodule);

    std::cout << "BrowserDirector JavaScript script-discovery tests passed\n";
}
