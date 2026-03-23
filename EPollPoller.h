//重写Poller.h的纯虚函数
//Poller* 指针由 EventLoop持有 且指向 EPollPoller 
#pragma once
#include "Poller.h"
#include <vector>
#include <sys/epoll.h>
#include "Timestamp.h"

/**
*epoll的使用
*epoll_create创建epoll实例
*epoll_ctl 实例的增删改查
*epoll_wait
*/
class EPollPoller:public Poller{
public:
//override  是C++11引入的显式重写关键字，用于派生类的虚函数前，明确表示该函数是重写基类的虚函数，编译器会强制校验重写的语法正确性。
EPollPoller(EventLoop *Loop);
~EPollPoller() override;

//重写基类Poller的抽象方法
Timestamp poll(int timeoutMs,ChannelList *activeChannels)override;
void updateChannel(Channel *channel)override;
void removeChannel(Channel *channel)override;
private:
static const int kInitEventListsize = 16;

//填写活跃的连接
/*
1. epoll_wait 会返回就绪事件的数量 numEvents，以及存储事件的数组 events_，
fillActiveChannels 首先遍历这个数组；
2. 这两个结果都先被 EPollPoller（Poller 的子类）获取，再通过 fillActiveChannels 
将解析后的 “活跃 Channel 列表”（本质是 fd + 事件的封装）传递给上层的 Poller 抽象层，最终交给 EventLoop 使用。
*/

//EPollPoller 仅负责把内核返回的「裸事件」填充到「已封装好的 Channel 对象」中;
//Cfd 的封装（绑定）在创建 Channel 时就完成；而「就绪事件（revents_）」的填充在 EPollPoller 中完成，
//「监听事件（events_）」的设置则是在业务层 / 网络层操作 Channel 时完成。
void fillActiveChannels(int numEvents, ChannelList *activeChannels)const;
//更新channel通道
void update(int operation, Channel *channel);
using EventList = std::vector<epoll_event>;
int epollfd_;
EventList events_;//事件列表
};