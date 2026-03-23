#include "EventLoop.h"
#include <sys/eventfd.h>
#include <unistd.h>
#include <fcntl.h>
#include "Logger.h"
#include <errno.h>
#include "Poller.h"
#include <memory>
#include "CurrentThread.h"
#include "Channel.h"
#include <vector>
#include "EPollPoller.h"
//防止一个线程创建多个EventLoop; __thread 变量：每个线程有独立副本
/*
创建 EventLoop 时，先检查这个指针是否为 nullptr：
✅ 是 nullptr → 允许创建，且将指针指向新创建的 EventLoop；
❌ 非 nullptr → 说明当前线程已创建过 EventLoop，直接终止程序（避免多实例）。
*/
__thread EventLoop *t_loopInThisThread=nullptr;

const int kPollTimeMs=10000;//定义默认的PollerIO复用接口的超时时间： 10s
//创建wakeupfd,用来notify唤醒subReactor处理新来的channel
int createEventfd(){
    /*
    evtfd 的核心是「内核计数器 + fd 事件机制」，所有操作围绕这个计数器展开：
    初始值由 eventfd 的第一个参数 initval 指定（通常设为 0）；
    设为 0：初始无事件，写入后才触发可读；
    向 eventfd 写入的是一个 uint64_t 类型的数值 v，内核计数器会直接累加 v;
    这表示有v个事件待处理。
1、fd 关闭：使用完 evtfd 后必须调用 ::close(evtfd)，否则会导致 fd 泄漏；
2、非阻塞模式：EventLoop 场景必须设 EFD_NONBLOCK，否则 read/write 会阻塞事件循环；
3、数据类型：写入 / 读取必须是 uint64_t 类型（8 字节），写入其他长度会返回错误（EINVAL）；
4、计数器溢出：写入值不能超过 UINT64_MAX - 1，否则会触发错误（EAGAIN 或 EINVAL）；
5、跨平台：eventfd 是 Linux 特有，跨平台项目需封装兼容层（如 Windows 用 Event 对象）。
    */
    int evtfd=::eventfd(0,EFD_NONBLOCK|EFD_CLOEXEC);
    if(evtfd<0){
        LOG_FATAL("eventfd error:%d \n", errno);
    }
    return evtfd;
}

  EventLoop::EventLoop()
  :looping_(false)//标记 EventLoop 是否正在运行事件循环
  ,quit_(false)//标记是否需要退出事件循环；初始不退出。
  ,callingPendingFunctors_(false)////标识当前loop是否有需要执行的回调操作
  ,threadId_(CurrentThread::tid())//记录 EventLoop 所属线程的 tid
  ,poller_(Poller::newDefaultPoller(this))//创建事件多路分发器（Poller）：- 传入 this 让 Poller 关联当前 EventLoop，Poller 检测到的事件会回调 EventLoop 处理。
  ,wakeupFd_(createEventfd())//	创建用于跨线程唤醒 EventLoop 的 eventfd
  ,wakeupChannel_(new Channel(this, wakeupFd_))//封装 wakeupFd_ 为 Channel 对象：
//- 第一个参数 this：Channel 绑定当前 EventLoop；
//- 第二个参数 wakeupFd_：Channel 关联的 fd 是唤醒用的 eventfd；
  ,currentActiveChannel_(nullptr)
  {
    LOG_DEBUG("EventLoop created %p in thread %d \n",this, threadId_);
    if(t_loopInThisThread){
        LOG_FATAL("another EventLoop %p exists in this thread %d \n", t_loopInThisThread, threadId_);  
    }else
    {
        t_loopInThisThread=this;
    }
    //设置wakeupfd的事件类型以及发生事件的回调操作
    wakeupChannel_->setReadCallback(std::bind(&EventLoop::handleRead,this));
//每一个eventLoop都将监听wakeupchannel的EPOLLIN读事件
    wakeupChannel_->enableReading();
  }
  EventLoop::~EventLoop(){
    wakeupChannel_->disableAll();//让channel对所有事件不感兴趣
    wakeupChannel_->remove();//从列表中删除channel
    ::close(wakeupFd_);//关闭fd
    //将该线程置空，表示没有创建EventLoop
    t_loopInThisThread=nullptr;
  }

  //开启事件循环
  void EventLoop::loop()
  {
    looping_=true;
    quit_=false;
    LOG_INFO("EventLoop %p start looping \n",this);
    while(!quit_){
        activeChannels_.clear();
        /*监听两类fd，一种是client的fd，一种是wakeupfd
         -第一种是accept() 新连接返回的fd，主要用于监听读写事件，第二种是唤醒fd，主要是mainLoop和subLoop之间通信用的。用于分发给subLoop相关channel，并唤醒subLoop。
        */
        pollReturnTime_=poll(kPollTimeMs, &activeChannels_);
        for(Channel *channel:activeChannels_)
        {
            //Poller监听哪些channel发生事件了，然后上报给EventLoop，通知channel处理相应的事件
            channel->handleEvent(pollReturnTime_);

            /*IO线程：mainLoop的主要作用是接收新的连接，将fd打包成channel，并将已连接事件的channel分发给subloop，用于处理后续的读写事件，
             mainLoop会事先注册一个回调，这个回调由subLoop执行。此时subLoop还没有被唤醒，通过eventfd唤醒subLoop，
            */
           //执行当前EventLoop事件循环需要处理的回调操作
           doPendingFunctors();//放了所有的回调
        }
    }
    LOG_INFO("EventLoop %p stop looping. \n", this);
    looping_=false;
  }

  /*
  handleRead() 就是在 EventLoop（不管是 SubReactor 还是 MainReactor）被唤醒后，把 “唤醒状态” 彻底清空 —— 
  本质是把 eventfd 的内核计数器重置为 0，让这个 “唤醒信号” 被清除，既避免重复触发唤醒，也为下一次唤醒做好准备。
  */
  void EventLoop::handleRead()
  {
    uint64_t one=1;
    ssize_t n=read(wakeupFd_, &one, sizeof one);
    if(n!=sizeof one){
        LOG_ERROR("EventLoop::handleRead() reads %d bytes instead of 8", n);
    }
  }

  //无论在「EventLoop 所属线程」还是「其他线程」调用quit ()，都能让 EventLoop 快速、可靠地退出事件循环。
  //退出事件循环： 1. loop在自己线程中调用quit;  
  //2.在非loop的线程中，调用loop的quit
  /*
                mainLoop1
    subLoop1     subLoop2     subLoop3
  */
  void EventLoop::quit()
  {
    quit_=true;
    if(!isInLoopThread())//如果是在其他线程中，调用的quit,在一个subloop(worker)中，调用了mainLoop(IO)的quit
    {
        /*
        先标记退出，再主动唤醒 EventLoop（打破 epoll_wait 阻塞），让它能检测到退出标记并退出
        例如想在subLoop1线程里面退出subLoop2，所以必须通过subLoop1唤醒subLoop2,让subLoop2自己去执行退出。
        */
        wakeup(); // 唤醒EventLoop（避免它阻塞在epoll_wait，看不到quit_的变化）
    }
  }

  //在当前loop执行cb
  void EventLoop::runInLoop(Functor cb)
  {
    //判断是否在当前线程运行,在当前的loop线程中执行回调cb
    if(isInLoopThread()){
        cb();
    }
    else//在非当前loop执行cb，就需要唤醒loop所在线程执行回调
    {
        queueInLoop(cb);
    }
  }
  
  //把cb放入队列中，唤醒loop所在线程，执行cb
    void EventLoop::queueInLoop(Functor cb){//队列需要加锁
        {
            std::unique_lock<std::mutex> lock(mutex_);
            pendingFunctors_.emplace_back(cb);//存储回调函数
        }
        //唤醒相应的，需要执行上面回调操作的loop的线程了
        //回调结束callingPendingFunctors_赋值为false，回调执行结束回阻塞在poll()，allingPendingFunctors_=true表示
        //当前正在执行回调，会不断唤醒线程。
        if(!isInLoopThread()||callingPendingFunctors_)
        {
            wakeup();//唤醒loop所在线程
        }
    }
//用来唤醒loop所在线程, 向wakeupfd_写一个数据，wakeupChannel就会发生读事件，当前loop线程就会被唤醒
    void EventLoop::wakeup(){
        uint64_t one=1;
        ssize_t n=write(wakeupFd_, &one, sizeof one);
        if(n!=sizeof one){
            LOG_ERROR("EventLoop::wakeup() writes %d bytes instead of 8", n);
        }
    }
//EventLoop的方法-》 Poller的方法: channel通过EventLoop与Poller沟通
    void EventLoop::updateChannel(Channel *channel){//EventLoop持有Poller指针，调用EPollPoller方法
        poller_->updateChannel(channel);
    }
    void EventLoop::removeChannel(Channel *channel){
        poller_->removeChannel(channel);
    }
    bool EventLoop::hasChannel(Channel *channel){
        return poller_->hasChannel(channel);
    }

    //执行回调
     void doPendingFunctors(){
        std::vector<Functor> functors;
        callingPendingFunctors_=true;
        {
             std::unique_lock<std::mutex> lock(mutex_);
             functors.swap(pendingFunctors_);//将pendingFunctors_里面的回调全部放到 functors，避免每次取出需要不断加去锁，节省开销
        }
        for(const Functor &functor : functors)
        {
            functor();//执行当前loop需要执行的回调操作
        }
        callingPendingFunctors_=false;
     }