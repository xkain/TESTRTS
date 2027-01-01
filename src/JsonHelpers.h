// SPDX-License-Identifier: AGPL-3.0-or-later
// SPDX-FileCopyrightText: 2026 xkain <https://github.com/xkain>
// Additional terms under AGPL-3.0 section 7(b): see LICENSE.ADDITIONAL-TERMS
#ifndef jsonhelpers_h
#define jsonhelpers_h
#include <ArduinoJson.h>
#include "Utils.h"   // strlcpyUtf8

// "If the key exists, assign" in ONE lookup instead of containsKey() + operator[] (two lookups,
// key literal loaded twice, 300+ call sites). A present but null key is ignored: the UI never
// sends null. Not static, so instantiations fold across units.
template<typename TObj, typename T> inline bool jget(TObj &obj, const char *key, T &dst) {
  auto v = obj[key];
  if(v.isNull()) return false;
  dst = v.template as<T>();
  return true;
}
// A bounded integer from a JSON value: -1 refused, 0 absent, 1 read. as<uint8_t>() answers 0 to 300,
// -1 or "abc", which callers took for "fully open" or midnight. A numeric string is accepted.
inline int8_t jsonInt(JsonVariantConst v, long lo, long hi, long &out) {
  if(v.isNull()) return 0;
  if(v.is<const char *>()) return parseBounded(v.as<const char *>(), lo, hi, out) ? 1 : -1;
  if(!v.is<double>()) return -1;
  double d = v.as<double>();
  if(d < lo || d > hi) return -1;
  out = (long)d;
  return 1;
}
// "If the key holds a string, copy it": another type (number, null) converts to a nullptr
// const char*, which strlcpy would dereference -- a reboot on {"name": 5}.
template<typename TObj> inline bool jgetStr(TObj &obj, const char *key, char *dst, size_t size) {
  const char *v = obj[key] | (const char *)nullptr;
  if(!v) return false;
  strlcpyUtf8(dst, v, size);
  return true;
}
// jgetStr for a name stored in shades.cfg: see strlcpyName().
template<typename TObj> inline bool jgetName(TObj &obj, const char *key, char *dst, size_t size) {
  const char *v = obj[key] | (const char *)nullptr;
  if(!v) return false;
  strlcpyName(dst, v, size);
  return true;
}
// A name a record may take: never blank once stored, absent only where it is not required.
template<typename TObj> inline bool jnameOk(TObj &obj, bool required) {
  char n[21];
  return jgetName(obj, "name", n, sizeof(n)) ? n[0] != '\0' : !required;
}
#endif
