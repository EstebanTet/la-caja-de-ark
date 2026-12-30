#pragma once
#include <cstdio>
enum { ANDROID_LOG_INFO = 4, ANDROID_LOG_WARN = 5, ANDROID_LOG_ERROR = 6 };
#define __android_log_print(level, tag, ...) (std::fprintf(stderr, __VA_ARGS__), std::fputc('\n', stderr))
#define __android_log_vprint(level, tag, format, list) (std::vfprintf(stderr, format, list), std::fputc('\n', stderr))
