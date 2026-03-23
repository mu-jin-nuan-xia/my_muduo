//EventLoopThread  是 muduo 库中封装 “单个子线程 + 该线程内的 EventLoop” 的类：
/*
EventLoopThread 就是把「一个独立的子线程」和「这个线程里跑的 EventLoop 事件循环」
打包成一个 “一体化的成品” ——对外只暴露简单的接口，不用关心内部怎么创建线程、怎么启动循环，
拿过来就能用。
*/
#pragma once
#include "noncopyable.h"
#include "Thread.h"
#include <functional>
#include <mutex>
#include <condition_variable>
#include <string>

class EventLoop;
/*用多个 EventLoop 线程，实现多核 CPU 并行处理 IO 事件，同时保持单线程无锁、高并发的网络模型。*/

/*
- EventLoop：事件循环本体（负责干活：epoll、处理事件、执行回调）
- EventLoopThread：封装了线程的壳（负责启动线程，在里面跑 EventLoop）
*/
class EventLoopThread:noncopyable
{
public:
using ThreadInitCallback = std::function<void(EventLoop*)>;
//构造函数
EventLoopThread(const ThreadInitCallback &cb=ThreadInitCallback(),
const std::string &name =std::string());//传入回调函数和线程名称
//析构函数
~EventLoopThread();

EventLoop* startLoop();
private:
void threadFunc();
EventLoop *loop_;
bool exiting_;
Thread thread_;
std::mutex mutex_;
std::condition_variable cond_;
ThreadInitCallback callback_;
};