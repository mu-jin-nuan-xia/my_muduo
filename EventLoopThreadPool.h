/*设置线程池：任务到来时，不用等待 “创建线程” 的耗时（内核创建线程约几十微秒），直接用池子里的空闲线程执行，
大幅降低任务的响应延迟。
程序启动时预先创建一批线程（比如 4/8/16 个，数量适配 CPU 核心数）；
任务到来时，直接从池子里取 “空闲线程” 执行任务；
任务完成后，线程不销毁，放回池子里等待下一个任务。
*/
#pragma once
#include "noncopyable.h"
#include <functional>
#include <string>
#include <vector>
#include <memory>
class EventLoop;
class EventLoopThread;

class EventLoopThreadPool:noncopyable
{
    public:
    using ThreadInitCallback = std::function<void(EventLoop*)>;
    EventLoopThreadPool(EventLoop *baseLoop, const std::string &nameArg);
    ~EventLoopThreadPool();

    void setThreadNum(int numThreads){numThreads_=numThreads;}
    void start(const ThreadInitCallback &cb=ThreadInitCallback());//创建numThreads_数量的线程

    //如果工作在多线程中，baseLoop_默认以轮询的方式分配channel给subloop
    EventLoop* getNextLoop();
    std::vector<EventLoop*> getAllLoop();

    bool started() const {return started_;}
    const std::string name()const {return name_;}

    private:
    EventLoop *baseLoop_;//用户最初创建的 Loop
    std::string name_;
    bool started_;
    int numThreads_;//最大线程数量
    int next_;
    std::vector<std::unique_ptr<EventLoopThread>> threads_;//存储多个线程的封装结果
    std::vector<EventLoop*> loops_;//存放多个线程的EventLoop指针
};