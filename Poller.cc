#include "Poller.h"
#include "Channel.h"
Poller::Poller(EventLoop *loop)
   : ownerLoop_(loop){ }

   //检查指定的channel对象是否已被当前Poller管理
bool Poller::hasChannel(Channel *channel) const{
   auto it = channels_.find(channel->fd());
return it !=channels_.end()&&it->second==channel;
}