#pragma once
#include <cstdlib>
#include <memory>
#include <optional>
#include <string>

namespace mxvk::detail {
    inline std::optional<std::string> environment_variable(const char *name) {
#ifdef _MSC_VER
        char *value = nullptr;
        if (_dupenv_s(&value, nullptr, name) != 0)
            return std::nullopt;
        const std::unique_ptr<char, decltype(&std::free)> storage(value, &std::free);
#else
        const char *value = std::getenv(name);
#endif
        if (value)
            return std::string(value);
        return std::nullopt;
    }
} // namespace mxvk::detail
