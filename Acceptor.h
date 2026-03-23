#pragma once
#include "noncopyable.h"
#include <functional>
#include "Socket.h"
#include "Channel.h"

class EventLoop;
class InetAddress;
class Acceptor
{
    public:
    using NewConnectionCallback =std::function<void(int sockfd, const InetAddress&)>;
    Acceptor(EventLoop *loop, const InetAddress &listenAddr, bool reuseport);
   ~ Acceptor();

   void NewConnectionCallback(const NewConnectionCallback &cb)
   {
    NewConnectionCallback_=cb;
   }

   bool listenning() const {return listenning_;}
   void listen();
   
    private:
    void headleRead();
    EventLoop *loop_;//Acceptor用的就是用户定义的那个baseLoop_, 也称作mainloop
    Socket acceptSocket_;
    Channel acceptChannel_;
    NewConnectionCallback NewConnectionCallback_;
    bool listenning_;
};