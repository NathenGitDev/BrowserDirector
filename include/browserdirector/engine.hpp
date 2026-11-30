#pragma once

#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace browserdirector {

enum class CompatibilityProfile {
    Html32,
    Html401,
    Early2000s
};

struct Link {
    std::string text;
    std::string href;
};

struct Document {
    std::string title;
    std::string text;
    std::vector<Link> links;
};

struct EngineOptions {
    CompatibilityProfile profile{CompatibilityProfile::Html32};
    std::size_t maximum_document_bytes{8U * 1024U * 1024U};
};

class Engine {
public:
    explicit Engine(EngineOptions options = {});

    // Parses an HTML document into a small, inspectable document model.
    // Networking and visual layout are intentionally separate subsystems.
    [[nodiscard]] Document parse_html(std::string_view html) const;
    [[nodiscard]] const EngineOptions& options() const noexcept;

private:
    EngineOptions options_;
};

} // namespace browserdirector
