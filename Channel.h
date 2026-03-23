/*
Channel 就是对一个 fd 的封装：
保存 fd、要监听的事件(如EPOLLIN(可读), EPOLLOUT(可写)事件)、状态、回调，
不负责创建 fd，不负责 epoll，只负责 “我这个 fd 要干嘛”。
*/
/*
1、枚举 / 常量
各种 IO 事件：kNoneEvent、kReadEvent、kWriteEvent 等
2、成员变量
所属 EventLoop*
fd_：文件描述符
events_：要监听的事件
revents_：实际发生的事件
index_：在 epoll 中的状态（kNew/kAdded/kDeleted）
四个回调函数：读、写、关闭、错误
3、核心方法
handleEvent()：事件发生时被调用
enableReading() / disableReading() / enableWriting() 等
setIndex() / index()：操作 epoll 状态
setXxxCallback()：设置回调
*/
//重点理清楚EventLoop、Channel、Poller之间的关系
#pragma once
#include "Timestamp.h"
#include "noncopyable.h"
#include <functional>
#include <memory>
class EventLoop;//前向声明
class Channel : noncopyable{
    public:
typedef std::function<void()> EventCallback;//起别名,定义了回调的规则——无参数、无返回值的函数逻辑；
using ReadEventCallback=std::function<void(Timestamp)>;//using 别名=原类型，作用：起别名;定义规则--传入Timestamp类型
Channel(EventLoop *Loop, int fd);//传入事件循环指针和事件标志符fd
~Channel();
//传入事件被检测到/接收到的时间，用于事件的时间相关处理
//fd从内核epoll返回poller，fd封装成Channel,并放到Channels_列表，由EventLoop进行调度：channel->handleEvent，处理事件
void handleEvent(Timestamp receiveTime);
//设置回调函数对象
void setReadCallback(ReadEventCallback cb){//设置读回调
readCallback_=std::move(cb);//右值引用，把资源全部转移过去
}
void setWriteCallback(EventCallback cb){//设置写回调
writeCallback_=std::move(cb);
}
void setCloseCallback(EventCallback cb){
closeCallback_=std::move(cb);
}
void setErrorCallback(EventCallback cb){
errorCallback_=std::move(cb);
}

//防止当channel 被手动move掉，channel还在执行回调操作
void tie(const std::shared_ptr<void>&);
int fd()const{return fd_;}//返回监听对象
int events()const{return events_;}//返回注册监听事件
int set_revents(int revt){revents_=revt;return revents_;} //需要设置对外接口，poller用于监听具体哪个事件，
bool isNoneEvent(){return events_==kNoneEvent;}//判断fd有没有注册感兴趣的事件

void enableReading(){//让fd对读事件感兴趣
events_|=kReadEvent;   update();
}//update通知Poller调用epoll_crtl,把fd感兴趣事件添加到epoll里面
// 禁用读事件：让fd取消对读事件的感兴趣
void disableReading(){
events_&=~kReadEvent;   update();
}
void enableWriting(){
events_|=kWriteEvent;   update();
}//update通知Poller调用epoll_crtl,把fd感兴趣事件添加到epoll里面
// 禁用读事件：让fd取消对写事件的感兴趣
void disableWriting(){
events_&=~kWriteEvent;   update();
}
void disableAll(){
    events_=kNoneEvent; update();
}

//返回fd当前的事件状态
bool isNoneEvent() const{ return events_==kNoneEvent;}
bool isWriting()const{return events_&kWriteEvent;}
bool isReading()const{return events_&kReadEvent;}
int index(){return index_;}
void set_index(int idx){index_=idx;}

//根据CPU内核数量设置线程，一个EventLoop就是一个线程。
EventLoop* ownerLoop(){return loop_;}
/*核心作用：给 Channel 等组件绑定所属的 EventLoop ，让组件能精准找到自己的调度核心，
保证一个 Channel 的所有IO事件始终由同一个 EventLoop 线程处理。因为可以同时设置多个EventLoop。*/
void remove();//移除channel

private:
/*
当Channel需要新增/修改/删除监听的事件（比如从「无监听」→「读监听」、「读监听」→「读+写监听」）时，
调用update() ，由它统一把最新的事件状态同步到epoll内核中，无需业务层直接调用epoll_ctl，
而是通过update()由epoll实现调用epoll_ctl。
*/
void update();
//Channel中处理就绪IO事件的核心方法，负责根据epoll监听到的具体事件类型（读/写/异常/关闭），触发对应的业务处理逻辑；
void handleEventWithGuard(Timestamp receiveTime);
static const int kNoneEvent;
static const int kReadEvent;
static const int kWriteEvent;

EventLoop *loop_;//事件循环
const int fd_;//fd是Poller监听的的对象
int events_;//注册fd感兴趣的事件
int revents_;//Poller返回的具体发生的事件
int index_;
std::weak_ptr<void> tie_;
bool tied_;

//因为channel通道里面能够获知fd最重发生的具体的事件revents,所以它负责调用具体事件的回调。
//定义四个事件回调成员变量，分别对应读，写，关闭，异常四种。
ReadEventCallback readCallback_;//用kReadEvent/kWriteEvent封装epoll内核的EPOLLIN/EPOLLOUT
EventCallback writeCallback_;
EventCallback closeCallback_;
EventCallback errorCallback_;
};