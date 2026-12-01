#include "browserdirector/js/script.hpp"

#include <algorithm>
#include <cctype>
#include <string_view>

namespace browserdirector::js {
namespace {

std::string lower_ascii(std::string value) {
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char ch) { return static_cast<char>(std::tolower(ch)); });
    return value;
}

std::string trim_ascii(std::string value) {
    const auto first = std::find_if_not(value.begin(), value.end(),
        [](unsigned char ch) { return std::isspace(ch) != 0; });
    const auto last = std::find_if_not(value.rbegin(), value.rend(),
        [](unsigned char ch) { return std::isspace(ch) != 0; }).base();
    if (first >= last) return {};
    return std::string(first, last);
}

bool has_attribute(const html::Node& node, std::string_view name) {
    return std::any_of(node.attributes.begin(), node.attributes.end(),
        [name](const html::Attribute& attribute) {
            return attribute.name == name;
        });
}

bool is_classic_javascript_type(const std::string& raw_type) {
    const std::string type = lower_ascii(trim_ascii(raw_type));
    if (type.empty()) return true;

    // MIME parameters do not change the script language.
    const auto semicolon = type.find(';');
    const std::string essence = trim_ascii(type.substr(0, semicolon));
    constexpr std::string_view accepted[] = {
        "text/javascript", "application/javascript",
        "text/ecmascript", "application/ecmascript",
        "text/jscript", "text/livescript", "application/x-javascript"
    };
    return std::find(std::begin(accepted), std::end(accepted), essence) !=
        std::end(accepted);
}

void visit(const html::Node& node, ScriptDiscoveryOptions options,
           ScriptDiscoveryResult& result, std::size_t& next_document_order) {
    if (node.type == html::NodeType::Element && node.name == "script") {
        const std::size_t document_order = next_document_order++;
        if (result.scripts.size() >= options.maximum_scripts) {
            ++result.rejected_script_count;
            return;
        }

        Script script;
        script.document_order = document_order;
        script.declared_type = trim_ascii(node.attribute("type"));
        script.external = has_attribute(node, "src");
        script.source_url = node.attribute("src");
        script.has_nomodule = has_attribute(node, "nomodule");

        const std::string normalized_type = lower_ascii(script.declared_type);
        if (normalized_type == "module") {
            script.kind = ScriptKind::ModuleUnsupported;
            script.scheduling = has_attribute(node, "async")
                ? ScriptScheduling::Async : ScriptScheduling::Defer;
        } else if (!is_classic_javascript_type(script.declared_type)) {
            script.kind = ScriptKind::DataBlock;
            ++result.ignored_script_count;
        } else {
            script.kind = ScriptKind::Classic;
            if (script.external && has_attribute(node, "async"))
                script.scheduling = ScriptScheduling::Async;
            else if (script.external && has_attribute(node, "defer"))
                script.scheduling = ScriptScheduling::Defer;
            else
                script.scheduling = ScriptScheduling::ParserBlocking;

            if (!script.external) {
                script.code = node.text_content();
                if (script.code.size() > options.maximum_inline_script_bytes -
                        std::min(options.maximum_inline_script_bytes, result.inline_bytes)) {
                    ++result.rejected_script_count;
                    return;
                }
                result.inline_bytes += script.code.size();
            }
        }

        result.scripts.push_back(std::move(script));
        return;
    }

    for (const auto& child : node.children)
        visit(*child, options, result, next_document_order);
}

} // namespace

ScriptDiscoveryResult discover_scripts(const html::Node& document,
                                       ScriptDiscoveryOptions options) {
    ScriptDiscoveryResult result;
    std::size_t next_document_order = 0;
    visit(document, options, result, next_document_order);
    return result;
}

} // namespace browserdirector::js
