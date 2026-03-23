#pragma once  // 建议放在最顶部
#include "noncopyable.h"  // 不可拷贝基类
#include <string>
#include <cstdio>
#include <cstdlib>  // 用于 exit(-1)

// 1. 先定义日志级别（解决宏中未定义的问题）
enum LogLevel {
    INFO,   // 普通信息
    ERROR,  // 错误信息
    FATAL,  // 核心错误
    DEBUG   // 调试信息
};

// 2. 日志类定义（修正继承写法）
class Logger : noncopyable {  
public:
    // 获取日志唯一实例（单例模式）
    static Logger& instance();
    // 设置日志级别
    void setLogLevel(int level);
    // 写日志
    void log(const std::string msg);  // 用 const& 避免拷贝

private:
    int logLevel_;  // 当前日志级别
    // 私有构造函数（禁止外部实例化）
    Logger() : logLevel_(INFO) {}  // 默认日志级别为 INFO
    // 禁止拷贝和赋值（由 noncopyable 保证，这里显式声明更清晰）
    Logger(const Logger&) = delete;
    Logger& operator=(const Logger&) = delete;
};

// 3. 日志宏定义（修正大小写、语法、逻辑缺失）
#define LOG_INFO(LogmsgFormat, ...) \
do { \
    Logger& logger = Logger::instance(); \
    logger.setLogLevel(INFO); \
    char buf[1024] = {0}; \
    snprintf(buf, 1024, LogmsgFormat, ##__VA_ARGS__); \
    logger.log(buf); \
} while(0)

#define LOG_ERROR(LogmsgFormat, ...) \
do { \
    Logger& logger = Logger::instance(); \
    logger.setLogLevel(ERROR); \
    char buf[1024] = {0}; \
    snprintf(buf, 1024, LogmsgFormat, ##__VA_ARGS__); \
    logger.log(buf); \
} while(0)

#define LOG_FATAL(LogmsgFormat, ...) \
do { \
    Logger& logger = Logger::instance(); \
    logger.setLogLevel(FATAL); \
    char buf[1024] = {0}; \
    snprintf(buf, 1024, LogmsgFormat, ##__VA_ARGS__); \
    logger.log(buf); \
    exit(-1); \
} while(0)

// 调试日志：仅在 MUDEBUG 定义时生效
#ifdef MUDEBUG
#define LOG_DEBUG(LogmsgFormat, ...) \
do { \
    Logger& logger = Logger::instance(); \
    logger.setLogLevel(DEBUG); \
    char buf[1024] = {0}; \
    snprintf(buf, 1024, LogmsgFormat, ##__VA_ARGS__); \
    logger.log(buf); \
} while(0)
#else
#define LOG_DEBUG(LogmsgFormat, ...)
#endif