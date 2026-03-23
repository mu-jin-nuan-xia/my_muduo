#pragma once
#include "noncopyable.h"
#include <functional>
#include <thread>
#include <memory>
#include <unistd.h>
#include <string>
#include <atomic>

class Thread:noncopyable
{
    public:
    using ThreadFunc = std::function<void()>;
    //成员函数
    explicit Thread(ThreadFunc, const std::string &name = std::string());
    ~Thread();
    void start();//线程创建入口，执行传入的ThreadFunc函数
    void join();//等待线程执行完毕，防止僵尸线程

    bool started() const {return started_;}//标记线程的运行状态
    pid_t tid() const {return tid_;}//存储线程真实ID
    const std::string& name() const{return name_;}

    static int numCreated(){return numCreated_;}//保证多线程下线程安全，用于统计程序中总共创建了多少个Thread对象

    private:
    void setDefaultName();//为线程设置名称
    //成员变量
    bool started_;//
    bool joined_;//当前线程运行结束等待其他线程
    std::shared_ptr<std::thread> thread_;
    pid_t tid_;
    ThreadFunc func_;
    std::string name_;
    static std::atomic_int32_t numCreated_;

};