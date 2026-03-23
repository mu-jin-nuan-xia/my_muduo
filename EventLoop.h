//EventLoop持有Poller指针，直接对Poller派生类EPollPoller进行操作。
//Poller需要调用 Channel 的 fd()/events()/set_revents() 等方法，来完成 epoll 操作；
/*Channel 不认识 Poller/EPollPoller，
Channel 只和 EventLoop 打交道，把 fd、事件、回调都交给 EventLoop
EventLoop再去调用Poller（实际是EPollPoller）做epoll_ctl、epoll_wait
*/
//除了mainReactor，可能还存在subReactor,这样会存在多个EventLoop。
#pragma once
#include "noncopyable.h"
#include <functional>
#include <vector>
#include <atomic>
#include <memory>
#include <mutex>
#include "Timestamp.h"
#include "CurrentThread.h"

//前向声明
class Channel;
class Poller;//EventLoop持有Poller指针

/*
Channel 是「文件描述符（fd）+ 事件（events/revents）+ 回调」的封装，
它从创建到销毁，始终绑定到唯一一个 EventLoop 线程
*/
//时间循环类，主要包含了两大模块 Channel  Poller(epoll的抽象)
class EventLoop:noncopyable{
    public:
    using Functor=std::function<void>;

    EventLoop();
    ~EventLoop();

    void loop();//开启事件循环
    void quit();//退出事件循环
    Timestamp pollReturnTime()const{return pollReturnTime_;}//
    void runInLoop(Functor cb);//在当前loop执行cb
    void queueInLoop(Functor cb);//把cb放入队列中，唤醒loop所在线程，执行cb

    void wakeup();//用来唤醒loop所在线程

    void updateChannel(Channel *channel);
    void removeChannel(Channel *channel);
    bool hasChannel(Channel *channel);


    //获取当前正在执行这段代码的线程的 ID（即调用者线程的 ID）。
   //==：比较两个线程 ID 是否相等，相等则返回 true，否则返回 false。
    bool isInLoopThread()const{return threadId_==CurrentThread::tid();}//检查EventLoop是否在自己的线程里面，
    //如果不在，就需要通过queueInLoop换到当前线程执行


    private:
    void handleRead();//
    void doPendingFunctors();

    using ChannelList=std::vector<Channel*>;
    std::atomic_bool looping_;//原子操作：通过CAS实现的;核心作用是「在多线程环境下，无锁且线程安全地读写布尔值」
    std::atomic_bool quit_;//标识退出loop循环
    std::atomic_bool callingPendingFunctors_;//标识当前loop是否有需要执行的回调操作
    const pid_t threadId_;//记录当前loop所在线程的id
    Timestamp pollReturnTime_;//poller返回发生事件的channels的时间点
    std::unique_ptr<Poller> poller_;
    /*
    当mainReactor得到一个新的连接，如何将channel分发给subReactor,如何唤醒线程。
    */
   int wakeupFd_;//主要作用：当mainReactor获取一个新用户的channel，通过轮训算法选择一个subloop,
   //通过该成员唤醒subloop处理channel.需要唤醒执行的事件fd
   std::unique_ptr<Channel> wakeupChannel_;//唤醒的channel
   ChannelList activeChannels_;//通过列表管理所有的channel
   Channel *currentActiveChannel_;

   std::vector<Functor> pendingFunctors_;//存储loop/"
   
   //需要执行的所有回调操作

   std::mutex mutex_;//互斥锁：用来保护上面vector容器的线程安全操作
};