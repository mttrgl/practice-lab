#include "config.h"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <map>

namespace {

auto trim(std::string_view s) -> std::string {
  auto start = s.find_first_not_of(" \t\r\n");
  if(start == std::string_view::npos) {
    return "";
  }
  auto end = s.find_last_not_of(" \t\r\n");
  return std::string(s.substr(start, end - start + 1));
}

} // namespace

struct Config::Impl {
  std::map<std::string, std::map<std::string, std::string>> data;
};

Config::Config()
    : m_impl(std::make_unique<Impl>()) {
}
Config::~Config() = default;

bool Config::Load(std::string_view path) {
  std::ifstream f{std::string(path)};
  if(!f.is_open()) {
    return false;
  }

  m_impl->data.clear();
  std::string section;
  std::string line;
  while(std::getline(f, line)) {
    auto t = trim(line);
    if(t.empty() || t.starts_with('#') || t.starts_with(';')) {
      continue;
    }
    if(t.front() == '[' && t.back() == ']') {
      section = trim(t.substr(1, t.size() - 2));
      continue;
    }
    auto eq = t.find('=');
    if(eq == std::string::npos) {
      continue;
    }
    auto key = trim(t.substr(0, eq));
    auto val = trim(t.substr(eq + 1));
    m_impl->data[section][key] = val;
  }
  return true;
}

auto Config::GetString(std::string_view section, std::string_view key, std::string_view def) const -> std::string {
  auto sit = m_impl->data.find(std::string(section));
  if(sit == m_impl->data.end()) {
    return std::string(def);
  }
  auto kit = sit->second.find(std::string(key));
  if(kit == sit->second.end()) {
    return std::string(def);
  }
  return kit->second;
}

auto Config::GetInt(std::string_view section, std::string_view key, int def) const -> int {
  auto sit = m_impl->data.find(std::string(section));
  if(sit == m_impl->data.end()) {
    return def;
  }
  auto kit = sit->second.find(std::string(key));
  if(kit == sit->second.end()) {
    return def;
  }
  try {
    return std::stoi(kit->second);
  } catch(...) {
    return def;
  }
}

auto Config::GetBool(std::string_view section, std::string_view key, bool def) const -> bool {
  auto s = GetString(section, key, def ? "true" : "false");
  std::transform(s.begin(), s.end(), s.begin(), [](unsigned char c) {
    return std::tolower(c);
  });
  return s == "1" || s == "true" || s == "yes" || s == "on";
}