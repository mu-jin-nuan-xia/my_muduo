#include "Logger.h"
#include <iostream>

// 获取日志唯一实例（懒汉单例，线程安全：C++11 后 static 局部变量初始化是线程安全的）
Logger& Logger::instance() {
    static Logger logger;
    return logger;
}

// 设置日志级别
void Logger::setLogLevel(int level) {
    // 增加合法性检查，避免设置无效级别
    if (level >= INFO && level <= DEBUG) {
        logLevel_ = level;
    }
}

// 写日志（核心逻辑）
void Logger::log(const std::string msg) {
    // 打印日志级别前缀
    switch (logLevel_) {
        case INFO:
            std::cout << "[INFO] ";
            break;
        case ERROR:
            std::cout << "[ERROR] ";
            break;
        case FATAL:
            std::cout << "[FATAL] ";
            break;
        case DEBUG:
            std::cout << "[DEBUG] ";
            break;
        default:
            break;
    }
    // 打印时间（这里先保留占位，后续可替换为实际系统时间）
    std::cout << "print time" << ": " << msg << std::endl;
}