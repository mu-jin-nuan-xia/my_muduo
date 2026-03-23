//Poller.h 本质是IO 多路复用的抽象接口 + epoll 实现的核心声明：
/*
1. 先定义 Poller 基类，统一 epoll/poll/select 的调用接口，让上层无需关心具体复用方式；
2. 再声明 EPollPoller 子类，封装 epoll 的具体操作（epoll_create/epoll_ctl/epoll_wait）；

Poller* 指针归 EventLoop 且指向 EPollPoller ：Poller 确实是 Poller 基类类型的指针，
但它的 “所有权” 和 “使用场景” 决定了它必须由 EventLoop 持有*，而非 Poller 基类自己持有。

基类指针指向谁，取决于运行时给它赋值的派生类对象；这也是使用纯虚函数的原因（编译阶段晚绑定）
继承:EPollPoller必须继承Poller里的所有规则，拥有其接口。
多态：EventLoop拥有Poller*指针并执行，EPollPoller按照自己方式执行
*/

#pragma once
#include "noncopyable.h"
#include <vector>
#include <unordered_map>
#include "Timestamp.h"

class Channel;
class EventLoop;//前向声明:不提供具体实现
class Poller:noncopyable{
public:
    using  ChannelList = std::vector<Channel*>;//存放Channel
    Poller(EventLoop *loop);
    virtual ~Poller()=default;

    //给所有IO复用保留统一接口
    /*
    Channel::update():Channel 主动发起 “更新自己监听事件” 的请求，把自己交给 Poller 处理（不碰底层）
    Poller::updateChannel():Poller 接收 Channel 的请求，调用 epoll_ctl 完成底层事件的注册 / 修改（碰内核）
    */
virtual Timestamp poll(int timeoutMs, ChannelList *activeChannels)=0;
virtual void updateChannel(Channel *channel)=0;
virtual void removeChannel(Channel *channel)=0;

//判断参数channel是否在当前Poller当中，
bool hasChannel(Channel *channel) const;
//EventLoop可以通过该接口获取默认的IO复用具体实现
static Poller* newDefaultPoller(EventLoop *Loop);
protected:
//fd从内核epoll返回poller;
//ChannelMap：存「fd → Channel」映射，用来快速查找
   using ChannelMap = std::unordered_map<int, Channel*>;
   ChannelMap channels_;
private:
//1. 明确归属关系：一个 Poller 只属于一个 EventLoop
//2. EventLoop 是线程绑定的（一个 EventLoop 运行在一个线程中，通常是 IO 线程），
//而 Poller 的所有操作（如 updateChannel、poll）都必须在所属 EventLoop 的线程中执行。
   EventLoop *ownerLoop_;
};
