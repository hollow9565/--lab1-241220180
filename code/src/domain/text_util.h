// Copyright 2026 朱旭. All rights reserved.
// 字符串与时间的通用工具：金额、日期、UTF-8/宽字符转换、持久化转义。

#ifndef TICKET_DOMAIN_TEXT_UTIL_H_
#define TICKET_DOMAIN_TEXT_UTIL_H_

#include <string>
#include <vector>

namespace ticket {

std::string Trim(const std::string& s);
std::vector<std::string> Split(const std::string& s, char sep);
std::string Join(const std::vector<std::string>& parts, const std::string& sep);
bool StartsWith(const std::string& s, const std::string& prefix);
std::string Sanitize(const std::string& s);  // 去掉制表符与换行
std::string Money(long long cents);          // "¥380.00"
std::string MoneyPlain(long long cents);     // "380.00"
std::string DateOf(long long epoch);         // "2026-10-25"
std::string DateTimeOf(long long epoch);     // "2026-10-25 19:30"
std::string TimeOf(long long epoch);         // "19:30"
long long ParseDateTime(const std::string& text);  // 解析 "2026-10-25 19:30"
int Utf8Length(const std::string& s);        // 按码点计数，用于长度校验
std::wstring ToWide(const std::string& utf8);
std::string ToUtf8(const std::wstring& wide);
std::string IntToStr(int v);
std::string LlToStr(long long v);
int StrToInt(const std::string& s, int fallback = 0);
long long StrToLl(const std::string& s, long long fallback = 0);

}  // namespace ticket

#endif  // TICKET_DOMAIN_TEXT_UTIL_H_
