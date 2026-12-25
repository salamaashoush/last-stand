#pragma once
#include <charconv>
#include <cstdlib>
#include <string_view>

namespace ls {

// Reads a numeric LS_ switch. Anything that is not a number counts as not set.
template <class T>
T env_number(const char* name, T fallback) {
    const char* text = std::getenv(name);
    if (text == nullptr) return fallback;
    std::string_view s{text};
    T value{};
    auto [end, ec] = std::from_chars(s.data(), s.data() + s.size(), value);
    return ec == std::errc{} && end == s.data() + s.size() ? value : fallback;
}

} // namespace ls
