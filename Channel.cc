#include "EventLoop.h"
#include "Channel.h"
#include "Logger.h"
#include <sys/epoll.h>//引入Linux下的epoll机制头文件，这是IO多路复用的核心。
// 映射到 epoll 内核事件（但对外屏蔽）
const int Channel::kNoneEvent=0;
const int Channel::kReadEvent=EPOLLIN | EPOLLPRI;// 读事件+紧急数据事件
const int Channel::kWriteEvent=EPOLLOUT;// 写事件
//初始化一个 Channel 对象，为后续管理文件描述符（fd）的 IO 事件做好准备。
Channel::Channel(EventLoop *loop, int fd)//构造函数
: loop_(loop)//// 绑定当前Channel所属的事件循环（EventLoop）
, fd_(fd)
, events_(0)// 初始化"感兴趣的事件"为0（暂时不关注任何事件）
, revents_(0)// 初始化"实际发生的事件"为0（poller还未返回任何事件）
, index_(-1)// 标记该Channel在Poller中的索引/状态（-1表示未注册）
, tied_(false){  }// 标记是否绑定了对象生命周期管理（比如TcpConnection）
Channel::~Channel(){ }

/*Channel类的生命周期安全保护机制，核心作用是：把Channel和一个外部对象
（比如TcpConnection）进行绑定，保证事件回调执行时，被绑定的对象不会被提前析构（悬空）
weak_ptr除了解决shared_ptr的循环引用问题，还可以用来观察shared_ptr管理的对象生命周期，
且不增加对象的引用计数，完美解决了shared_ptr循环引用导致的内存泄漏问题，也能安全判断对象是否还存活。
*/
//将一个外部的std::shared_ptr<void>类型对象绑定到当前Channel实例上(tie_为Channel成员变量)；
//通过bool类型的tied_标记，快速判断该Channel是否绑定过外部对象（性能优化）。
void Channel::tie(const std::shared_ptr<void> &obj){
tie_=obj;
tied_=true;//快速判断当前Channel是否被调用过 tie() 绑定了外部对象，是一个性能优化的“开关”，
}

//update():让epoll调用epoll_ctl进行增删查改
//channel无法直接访问Poller，必须通过EventLoop去调用EPollPoller相关操作
void Channel::update(){
//通过channel所属的EventLoop, 调用poller的相应方法，注册fd的events事件。
loop_->updateChannel(this);
}

//在channel 所属的EventLoop中，把当前的channel删除掉
void Channel::remove(){
loop_->removeChannel(this);
 }

 /*
 fd返回poller以后，channel回到EventLoop,调度执行channel->handleEvent()处理事件
在执行真正的事件处理前，
先完成「绑定对象的生命周期安全检查」，确保只有绑定对象存活时，才执行事件处理逻辑
 */

 void Channel::handleEvent(Timestamp receiveTime){
//guard是一个空的shared_ptr，不指向任何对象，也没有持有任何强引用，引用计数相关的操作都不会触发；
std::shared_ptr<void> guard;
if(tied_){
//tie_.lock() ：尝试将Channel内部的弱引用（tie_）升级为强引用，升级成功则返回指向绑定对象（如TcpConnection）的 shared_ptr<void> ，失败则返回空；
//赋值给 guard 后，guard就持有了绑定对象的强引用，对象的强引用计数+1——只要 guard 还存在（函数没执行完），计数就>0，对象绝对不会被析构。
    guard = tie_.lock();
    if(guard){// 升级成功 → 绑定对象还存活,执行；不存活，不执行
handleEventWithGuard(receiveTime);
}
}else{//当前Channel没有绑定任何对象，直接执行
handleEventWithGuard(receiveTime);
}
}

//根据poller通知的channel发生的具体事件，由channel负责调用具体的回调操作
void Channel::handleEventWithGuard(Timestamp receiveTime){
    //LOG_INFO("channel handleEvent revents:%d\n",revents_);
   if((revents_&EPOLLHUP)&&!(revents_&EPOLLIN)){
    if(closeCallback_){
        closeCallback_();
    }
}
if(revents_&EPOLLERR){
   if(errorCallback_){
    errorCallback_();
}
}
if(revents_&(EPOLLIN|EPOLLPRI)){
   if(readCallback_){
   readCallback_(receiveTime);
   }
}
if(revents_&EPOLLOUT){
   if(writeCallback_){
   writeCallback_();
   }
}
}