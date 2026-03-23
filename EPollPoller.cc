//在EPollPoller实现epoll的epoll_wait、epoll_ctl、epoll_create
#include "EPollPoller.h"
#include "Logger.h"
#include <errno.h>
#include "Channel.h"
#include <unistd.h>
#include <strings.h>
//表示channel在poller中的状态
//channel未添加到Poller中，也不在channels_中
const int kNew = -1;//channel的成员index_=-1
//channel已添加poller，并且在channels_中
const int kAdded = 1;
//channel已从poller中删除，但是还在channels_列表
const int kDeleted = 2;
/*
为什么需要明确当前Channel在Poller的状态？
- 如果Channel已经在epoll中注册（kAdded），当它关心的事件变化时，只需要调用EPOLL_CTL_MOD修改，而不是重新EPOLL_CTL_ADD。
- 如果Channel已经被删除（kDeleted），再次添加时可以直接恢复，而不需要重新创建映射关系。
- 这样可以减少不必要的系统调用，提升性能。
*/

//epoll创建，在构造函数完成
/*
1. 创建 epoll 实例（epoll fd），这是与内核交互的核心句柄；
2. 初始化存储就绪事件的数组（epoll_event 数组）；
3. 绑定所属的 EventLoop（确保线程安全，一个 Poller 属于一个 EventLoop）。
*/
//在内核实现epoll_create
EPollPoller::EPollPoller(EventLoop *loop)
:Poller(loop)//指向所属的事件循环对象，表示这个epoll实例归属于某个EventLoop
, epollfd_(::epoll_create1(EPOLL_CLOEXEC))
, events_(kInitEventListsize)// 初始化列表：初始化就绪事件数组成员
{
if (epollfd_<0){
LOG_FATAL("epoll_create error:%d \n", errno);
} 
}
EPollPoller::~EPollPoller(){
::close(epollfd_);
}



//调用 epoll_wait 系统调用等待 IO 事件发生，在指定超时时间内收集所有就绪的 IO 事件，
//并将这些事件对应的 Channel 填充到传入的 activeChannels 列表中，同时返回事件发生的时间戳。
//epoll_wait 负责「从内核拿就绪事件」，channels_ 负责「用户态映射 fd 到 Channel」；

//将activeChannels列表传给EventLoop, 这里会返回当前时间
Timestamp EPollPoller ::poll(int timeoutMs,ChannelList *activeChannels){
  //实际上应该用LOG_DEBUG输出日志更为合理
LOG_INFO("func=%s=>fd total count:%lu\n",__FUNCTION__,channels_.size());//明确channels_内部事件数量
int numEvents=::epoll_wait(epollfd_, &*events_.begin(), static_cast<int> (events_.size()), timeoutMs);
//vector 首地址，用来存返回的事件数组；最多监听多少个事件。
int saveErrno=errno;//保存错误码，因为后面日志可能会修改 errno
Timestamp now(Timestamp::now());//- 获取当前时间戳，用于记录事件发生时间
if(numEvents>0){//说明真的有返回事件
LOG_INFO("%d events happened \n", numEvents);
fillActiveChannels(numEvents, activeChannels);//把epoll 返回的事件转成 Channel，塞进  activeChannels
if(numEvents==events_.size()){//- 如果返回事件数 == 数组大小，说明数组不够用了
events_.resize(events_.size()*2);//扩容:直接 vector 扩容 2 倍，避免下次溢出
}
}
else if(numEvents==0){//- 超时，没有事件发生
LOG_DEBUG("%s timeout| \n", __FUNCTION__);
}
else{//- 出错
//- EINTR 是被信号中断，不算真错误，忽略
//- 其他错误才打印日志
if(saveErrno!=EINTR){
errno = saveErrno;
LOG_ERROR("EPollPoller::poll() err!");
}
}
return now;
}

//updateChannel 是Channel和Epoll之间的同步接口：
/*
                 EventLoop
         ChannelList    Poller
                       ChannelMap  <fd, Channel*>        
*/

//用于实现epoll_ctl，确定当前channel在epoll状态；
/*
如果channel状态为kAdded,说明已经注册了，这里的注册表示事件已经添加事件到epoll，且添加channel到ChannelMap，
但是如果channel对事件已经不感兴趣了，先从epoll取消注册，然后从ChannelMap列表去除channel
*/
void EPollPoller::updateChannel(Channel *channel){
  const int index = channel->index();//判断当前channel状态
  LOG_INFO("func=%s=>fd=%d events=%d index=%d \n", __FUNCTION__,channel->fd(), channel->events(), index);
//kNew表示channel目前还没有被放到channels_ 这个map容器里。
//是fd传入poller后，建立新的channel，然后poller需要查看是否在Map列表里，如果是kNew说明是新建立的，放入列表
if(index==kNew || index==kDeleted){
   if(index==kNew){//Channel刚初始化，此时index=-1,表示从来没有添加到Poller的ChannelMap列表中
      int fd = channel->fd();
      channels_[fd] = channel;//放入channels_列表
   }
   channel->set_index(kAdded);//标记channel当前状态
   update(EPOLL_CTL_ADD, channel);//将事件更新到内核epoll,开始监听；update定义在下面
}
   else{//channel已经在poller注册过了
     int fd = channel->fd();
     if(channel->isNoneEvent()){//channel对事件不感兴趣
       update(EPOLL_CTL_DEL, channel);//移除事件
       channel->set_index(kDeleted);//更新当前channel标记
     }
     else{
       update(EPOLL_CTL_MOD, channel);
     }
   }
}

//更新channel通道： epoll_ctl   add/mod/del
//Channel实现update(),EPollPoller
void EPollPoller::update(int operation, Channel *channel){
  /*
  epoll_event 是 epoll 机制的核心数据结构，贯穿 epoll 的「事件注册、事件等待、事件获取」全流程，
  是用户态和内核态之间传递事件信息的唯一载体，通过event内部data可以拿到fd，
  通过event内部data也可以拿到channel地址。
  data 字段的本质（联合体），意味着同一时刻只能用其中一个成员（存 fd 就不能存 ptr)，
  联合体的特性决定了 data.ptr 和 data.fd 不能同时赋值，否则会覆盖数据，导致程序异常；
类型安全：用 data.ptr 存 Channel 指针时，取出必须用 static_cast<Channel*> 强转，确保类型正确；
  */
  epoll_event event;
  bzero(&event, sizeof event);
  int fd = channel->fd();

  event.events = channel->events();
  event.data.fd=fd;
  event.data.ptr = channel;
  
  if(::epoll_ctl(epollfd_, operation,fd,&event)<0){
    if(operation==EPOLL_CTL_DEL){
        LOG_ERROR("epoll_ctl del error:%d\n",errno);
    }
    else{
         LOG_ERROR("epoll_ctl add/mod del error:%d\n",errno);
    }

  }
}

//移除Channel， 从Poller中删除channel:从channels_列表中删除channel
void EPollPoller::removeChannel(Channel *channel){
  int fd = channel->fd();//获取待移除Channel对应的文件描述符
  int index = channel->index();//获取channel在poller当前状态

  channels_.erase(fd);//从ChannelMap中删除
    LOG_INFO("func=%s=>fd=%d \n", __FUNCTION__,fd);
  if(index==kAdded){//如果已添加，调用epoll_ctl(EPOLL_CTL_DEL)从epoll实例中删除该fd的事件监听
    update(EPOLL_CTL_DEL, channel);
  }
  channel->set_index(kNew);//将Channel的状态重置为kNew（未注册状态），避免后续误用
}


void EPollPoller::fillActiveChannels(int numEvents, ChannelList *activeChannels)const
{
for(int i=0; i<numEvents; ++i){
Channel *channel = static_cast<Channel*>(events_[i].data.ptr);//我们注册 epoll 时自己塞进去的指针- 这里存的就是 Channel 对象地址
channel->set_revents(events_[i].events);//events_是一块用来接收epoll事件的缓冲区数组
activeChannels->push_back(channel);//EventLoop就拿到了它的poller给它返回的所有发生事件的channel列表了
}
}