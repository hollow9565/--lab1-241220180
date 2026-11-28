// Copyright 2026 朱旭. All rights reserved.
// 字符串与时间工具的实现。

#include "src/domain/text_util.h"

#include <windows.h>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <ctime>
#include <sstream>
#include <string>
#include <vector>

namespace ticket {

std::string Trim(const std::string& s) {
  size_t begin = 0;
  while (begin < s.size() && (s[begin] == ' ' || s[begin] == '\t')) ++begin;
  size_t end = s.size();
  while (end > begin && (s[end - 1] == ' ' || s[end - 1] == '\t')) --end;
  return s.substr(begin, end - begin);
}

std::vector<std::string> Split(const std::string& s, char sep) {
  std::vector<std::string> out;
  std::string cur;
  for (char c : s) {
    if (c == sep) {
      out.push_back(cur);
      cur.clear();
    } else {
      cur.push_back(c);
    }
  }
  out.push_back(cur);
  return out;
}

std::string Join(const std::vector<std::string>& parts,
                 const std::string& sep) {
  std::string out;
  for (size_t i = 0; i < parts.size(); ++i) {
    if (i > 0) out += sep;
    out += parts[i];
  }
  return out;
}

bool StartsWith(const std::string& s, const std::string& prefix) {
  return s.size() >= prefix.size() &&
         s.compare(0, prefix.size(), prefix) == 0;
}

std::string Sanitize(const std::string& s) {
  std::string out = s;
  for (char& c : out) {
    if (c == '\t' || c == '\n' || c == '\r') c = ' ';
  }
  return out;
}

std::string Money(int64_t cents) {
  char buf[64];
  std::snprintf(buf, sizeof(buf), "¥%lld.%02lld", cents / 100,
                (cents < 0 ? -cents : cents) % 100);
  return buf;
}

std::string MoneyPlain(int64_t cents) {
  char buf[64];
  std::snprintf(buf, sizeof(buf), "%lld.%02lld", cents / 100,
                (cents < 0 ? -cents : cents) % 100);
  return buf;
}

std::string DateOf(int64_t epoch) {
  std::time_t t = static_cast<std::time_t>(epoch);
  std::tm tm_val = {};
  localtime_s(&tm_val, &t);
  char buf[32];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d", tm_val.tm_year + 1900,
                tm_val.tm_mon + 1, tm_val.tm_mday);
  return buf;
}

std::string DateTimeOf(int64_t epoch) {
  std::time_t t = static_cast<std::time_t>(epoch);
  std::tm tm_val = {};
  localtime_s(&tm_val, &t);
  char buf[40];
  std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d",
                tm_val.tm_year + 1900, tm_val.tm_mon + 1, tm_val.tm_mday,
                tm_val.tm_hour, tm_val.tm_min);
  return buf;
}

std::string TimeOf(int64_t epoch) {
  std::time_t t = static_cast<std::time_t>(epoch);
  std::tm tm_val = {};
  localtime_s(&tm_val, &t);
  char buf[16];
  std::snprintf(buf, sizeof(buf), "%02d:%02d", tm_val.tm_hour, tm_val.tm_min);
  return buf;
}

int64_t ParseDateTime(const std::string& text) {
  std::tm tm_val = {};
  int year = 0, month = 0, day = 0, hour = 0, minute = 0;
  if (std::sscanf(text.c_str(), "%d-%d-%d %d:%d", &year, &month, &day, &hour,
                  &minute) < 3) {
    return 0;
  }
  tm_val.tm_year = year - 1900;
  tm_val.tm_mon = month - 1;
  tm_val.tm_mday = day;
  tm_val.tm_hour = hour;
  tm_val.tm_min = minute;
  tm_val.tm_isdst = -1;
  return static_cast<int64_t>(std::mktime(&tm_val));
}

int Utf8Length(const std::string& s) {
  int count = 0;
  for (unsigned char c : s) {
    if ((c & 0xC0) != 0x80) ++count;
  }
  return count;
}

std::wstring ToWide(const std::string& utf8) {
  if (utf8.empty()) return std::wstring();
  int len = MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                                static_cast<int>(utf8.size()), nullptr, 0);
  std::wstring out(len, L'\0');
  MultiByteToWideChar(CP_UTF8, 0, utf8.c_str(),
                      static_cast<int>(utf8.size()), &out[0], len);
  return out;
}

std::string ToUtf8(const std::wstring& wide) {
  if (wide.empty()) return std::string();
  int len = WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                                static_cast<int>(wide.size()), nullptr, 0,
                                nullptr, nullptr);
  std::string out(len, '\0');
  WideCharToMultiByte(CP_UTF8, 0, wide.c_str(),
                      static_cast<int>(wide.size()), &out[0], len, nullptr,
                      nullptr);
  return out;
}

std::string IntToStr(int v) { return std::to_string(v); }

std::string LlToStr(int64_t v) { return std::to_string(v); }

int StrToInt(const std::string& s, int fallback) {
  try {
    return std::stoi(s);
  } catch (...) {
    return fallback;
  }
}

int64_t StrToLl(const std::string& s, int64_t fallback) {
  try {
    return std::stoll(s);
  } catch (...) {
    return fallback;
  }
}

}  // namespace ticket
