#pragma once
#include <iostream>
#include <string>
class Timestamp
{
public:
    Timestamp();
    explicit Timestamp(int64_t microSecondsSinceEpoch);
        static Timestamp now();//获取当前时间戳
            std::string toString() const;//把时间戳转换成人类可读的字符串格式
            private:
    int64_t microSecondsSinceEpoch_;//int64_t取值范围是-2^63-1~2^63-1
};
