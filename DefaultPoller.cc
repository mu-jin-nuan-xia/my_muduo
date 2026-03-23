/*
需要通过poller调控EPollPoller和PollPoller，间接控制epoll，也就是说polker.cc实现就得知道这两个的接口。
就得包含这两个头文件。但是这两个头文件属于poller头文件的派生类，不能直接包含。我们就用到了 DefaultPoller.cc。
那么头文件就放在了这里面，当poller向下调用接口时，依靠DefaultPoller进行实现。
增加一个实现文件DefaultPoller.cc，在DefaultPoller.cc 这个实现文件里，才包含 PollPoller.h 和 EPollPoller.h 。
- 这样就把具体实现的依赖，和基类的抽象定义完全分离开来
*/

#include "Poller.h"
#include <stdlib.h>
#include "EPollPoller.h"
// 根据环境变量选择EPollPoller还是PollPoller派生类
Poller* Poller::newDefaultPoller(EventLoop *Loop){
  if(::getenv("MUDUO_USE_POLL")){
  return nullptr;//生成poll的实例
  }else{
  return new EPollPoller(Loop);//生成epoll的实例
  }
}

