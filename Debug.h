// dbg.hpp
#pragma once
#include <cstdarg>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <string>
#include <chrono>
#include <ctime>

/*
  Basic debugging library for development, was tired of setting things like this up all the time so figured I'd just pull this in
  I might make this more accessible later, but this basically splits warning, debug out, and errors into different views
  Also, it allows for printing to files since everyone like that shit. 
*/

#if __has_include(<source_location>) && (__cplusplus >= 202002L)
  #include <source_location>
  #define DBG_HAS_SOURCE_LOCATION 1
#else
  #define DBG_HAS_SOURCE_LOCATION 0
#endif

namespace dbg {

enum class Level { trace=0, debug=1, info=2, warn=3, error=4 };

struct Config {
  Level min_level = Level::debug;
  bool console = true;
  bool timestamps = true;
  bool show_location = true;
};

class Logger {
public:
  static Logger& instance() {
    static Logger g;
    return g;
  }

  void set_level(Level lvl) { std::scoped_lock lk(mu_); cfg_.min_level = lvl; }
  void set_config(Config c) { std::scoped_lock lk(mu_); cfg_ = c; }

  void set_file(const std::string& path, bool append=true) {
    std::scoped_lock lk(mu_);
    if (file_) std::fclose(file_);
    file_ = std::fopen(path.c_str(), append ? "a" : "w");
    file_path_ = path;
  }

  void close_file() {
    std::scoped_lock lk(mu_);
    if (file_) { std::fclose(file_); file_ = nullptr; }
    file_path_.clear();
  }

#if DBG_HAS_SOURCE_LOCATION
  void log(Level lvl, const std::source_location& loc, const char* fmt, ...) {
    if (!should_log(lvl)) return;
    va_list args;
    va_start(args, fmt);
    vlog(lvl, loc.file_name(), (int)loc.line(), loc.function_name(), fmt, args);
    va_end(args);
  }
#else
  void log(Level lvl, const char* file, int line, const char* func, const char* fmt, ...) {
    if (!should_log(lvl)) return;
    va_list args;
    va_start(args, fmt);
    vlog(lvl, file, line, func, fmt, args);
    va_end(args);
  }
#endif

private:
  Logger() = default;
  ~Logger() { if (file_) std::fclose(file_); }

  bool should_log(Level lvl) {
    std::scoped_lock lk(mu_);
    return (int)lvl >= (int)cfg_.min_level;
  }

  static const char* level_tag(Level lvl) {
    switch (lvl) {
      case Level::trace: return "TRACE";
      case Level::debug: return "DEBUG";
      case Level::info:  return "INFO ";
      case Level::warn:  return "WARN ";
      case Level::error: return "ERROR";
    }
    return "?????";
  }

  static const char* level_color(Level lvl) {
    // ANSI colors
    switch (lvl) {
      case Level::trace: return "\x1b[90m"; // bright black
      case Level::debug: return "\x1b[36m"; // cyan
      case Level::info:  return "\x1b[32m"; // green
      case Level::warn:  return "\x1b[33m"; // yellow
      case Level::error: return "\x1b[31m"; // red
    }
    return "\x1b[0m";
  }

  static std::string now_string() {
    using namespace std::chrono;
    auto tp = system_clock::now();
    std::time_t t = system_clock::to_time_t(tp);
    std::tm tm{};
#if defined(_WIN32)
    localtime_s(&tm, &t);
#else
    localtime_r(&t, &tm);
#endif
    char buf[100];
    std::snprintf(buf, sizeof(buf), "%04d-%02d-%02d %02d:%02d:%02d",
                  tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday,
                  tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
  }

  void vlog(Level lvl,
            const char* file, int line, const char* func,
            const char* fmt, va_list args) {
    // format message
    char msg[2048];
#if defined(_WIN32)
    vsnprintf_s(msg, sizeof(msg), _TRUNCATE, fmt, args);
#else
    std::vsnprintf(msg, sizeof(msg), fmt, args);
#endif

    std::scoped_lock lk(mu_);
    const bool use_console = cfg_.console;
    const bool use_ts = cfg_.timestamps;
    const bool use_loc = cfg_.show_location;

    // Build prefix once
    std::string prefix;
    if (use_ts) prefix += now_string() + " ";
    prefix += "[";
    prefix += level_tag(lvl);
    prefix += "] ";

    std::string loc;
    if (use_loc && file) {
      loc.reserve(256);
      loc += file;
      loc += ":";
      char lbuf[16];
      std::snprintf(lbuf, sizeof(lbuf), "%d", line);
      loc += lbuf;
      if (func && std::strlen(func)) {
        loc += " ";
        loc += func;
      }
      loc += " | ";
    }

    // Console (colored)
    if (use_console) {
      std::FILE* out = (lvl >= Level::warn) ? stderr : stdout;
      std::fputs(level_color(lvl), out);
      std::fputs(prefix.c_str(), out);
      std::fputs("\x1b[0m", out);
      if (!loc.empty()) std::fputs(loc.c_str(), out);
      std::fputs(msg, out);
      std::fputc('\n', out);
      std::fflush(out);
    }

    // File (no colors)
    if (file_) {
      std::fputs(prefix.c_str(), file_);
      if (!loc.empty()) std::fputs(loc.c_str(), file_);
      std::fputs(msg, file_);
      std::fputc('\n', file_);
      std::fflush(file_);
    }
  }

  std::mutex mu_;
  Config cfg_{};
  std::FILE* file_ = nullptr;
  std::string file_path_;
};

} // namespace dbg

// Convenience macros:
#if DBG_HAS_SOURCE_LOCATION
  #define DBG_TRACE(fmt, ...) ::dbg::Logger::instance().log(::dbg::Level::trace, std::source_location::current(), fmt, ##__VA_ARGS__)
  #define DBG_DEBUG(fmt, ...) ::dbg::Logger::instance().log(::dbg::Level::debug, std::source_location::current(), fmt, ##__VA_ARGS__)
  #define DBG_INFO(fmt, ...)  ::dbg::Logger::instance().log(::dbg::Level::info,  std::source_location::current(), fmt, ##__VA_ARGS__)
  #define DBG_WARN(fmt, ...)  ::dbg::Logger::instance().log(::dbg::Level::warn,  std::source_location::current(), fmt, ##__VA_ARGS__)
  #define DBG_ERR(fmt, ...)   ::dbg::Logger::instance().log(::dbg::Level::error, std::source_location::current(), fmt, ##__VA_ARGS__)
#else
  #define DBG_TRACE(fmt, ...) ::dbg::Logger::instance().log(::dbg::Level::trace, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
  #define DBG_DEBUG(fmt, ...) ::dbg::Logger::instance().log(::dbg::Level::debug, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
  #define DBG_INFO(fmt, ...)  ::dbg::Logger::instance().log(::dbg::Level::info,  __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
  #define DBG_WARN(fmt, ...)  ::dbg::Logger::instance().log(::dbg::Level::warn,  __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
  #define DBG_ERR(fmt, ...)   ::dbg::Logger::instance().log(::dbg::Level::error, __FILE__, __LINE__, __func__, fmt, ##__VA_ARGS__)
#endif
