#include "EventLoopThread.h"
#include "CurrentThread.h"
#include "EventLoop.h"
#include <semaphore.h>

/*
把 EventLoopThread 类的成员函数 threadFunc 绑定到当前对象（this）上，
转换成可被 std::thread 调用的无额外参数的可调用对象，再传给 std::thread 构造函数，
创建并启动一个名为 name 的新线程，线程的入口函数就是绑定后的 threadFunc。
*/

//通过 std::bind 绑定类成员函数 threadFunc 和当前对象的 this 指针，生成可调用对象，传给 std::thread 构造函数，创建并启动名为 name 的新线程；
EventLoopThread::EventLoopThread(const ThreadInitCallback &cb,
const std::string &name)//传入回调函数和线程名称
:loop_(nullptr)
,exiting_(false)
,thread_(std::bind(&EventLoopThread::threadFunc,this),name)
,mutex_()
,cond_()
,callback_(cb)
{}
  /*
std::thread 的构造函数要求传入的 “入口函数” 必须是可独立调用的（比如全局函数、静态成员函数、绑定后的对象）；
非静态成员函数 threadFunc 依赖 this 指针（知道属于哪个 EventLoopThread 对象），没有 this 就无法调用；
std::bind(&EventLoopThread::threadFunc, this) 把 this 绑定进去后，生成的可调用对象就 “自带 this”，满足 std::thread 的要求。
  */  

//析构函数
EventLoopThread::~EventLoopThread()
{
    exiting_=true;
    if(loop_!=nullptr)
    {
        loop_->quit();
        thread_.join();
    }
}

EventLoop* EventLoopThread::startLoop()
{
    thread_.start();//启动底层的新线程
    EventLoop *loop=nullptr;
    {
        std::unique_lock<std::mutex> lock(mutex_);//加锁
        while(loop_==nullptr)//loop_什么也没绑定时，条件变量一直等待
        {
            cond_.wait(lock);
        }
        loop=loop_;
    }
    return loop;
}
//下面的方法在单独的新线程里面运行
void EventLoopThread::threadFunc()
{
    EventLoop loop;
    if(callback_)
    {
        callback_(&loop);//loop绑定回调
    }
    {
        std::unique_lock<std::mutex> lock(mutex_);//加锁
        loop_=&loop;//将loop交给EventLoopTread初始化的loop_
        cond_.notify_one();//唤醒线程
    }
    loop.loop();//EventLoop loop => Poller.poll(), 
     std::unique_lock<std::mutex> lock(mutex_);//加锁
     loop_=nullptr;
}



std::mutex mtx;
std::condition_variable cv;//条件变量
bool ready = false;

