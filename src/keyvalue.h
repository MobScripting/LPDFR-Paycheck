// Reading "key=value" lines, as LPDFR's own .ini files have them.
#pragma once

#include <cerrno>
#include <cstdlib>
#include <optional>
#include <string>

inline std::optional<std::string> valueOf(const std::string& text, const std::string& key)
{
  const auto trimmed = [](const std::string& s) {
    const char* const blank = " \t\r";
    const size_t from = s.find_first_not_of(blank);
    return from == std::string::npos ? std::string() : s.substr(from, s.find_last_not_of(blank) - from + 1);
  };
  for (size_t at = 0; at < text.size();)
  {
    size_t end = text.find('\n', at);
    if (end == std::string::npos)
      end = text.size();
    const std::string line = text.substr(at, end - at);
    const size_t eq = line.find('=');
    if (eq != std::string::npos && trimmed(line.substr(0, eq)) == key)
      return trimmed(line.substr(eq + 1));
    at = end + 1;
  }
  return std::nullopt;
}

// A whole number and nothing else, or none.
inline std::optional<long long> numberOf(const std::string& text, const std::string& key)
{
  const std::optional<std::string> v = valueOf(text, key);
  if (!v || v->empty())
    return std::nullopt;
  char* end = nullptr;
  errno = 0;
  const long long n = std::strtoll(v->c_str(), &end, 10);
  return *end || errno == ERANGE ? std::nullopt : std::optional<long long>(n);
}
