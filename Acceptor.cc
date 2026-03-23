//Acceptor主要运行在mainReactor,用于建立连接和分发连接给subReactor


#include "Acceptor.h"
#include "Logger.h"
#include <sys/types.h> 
#include <sys/socket.h>
#include <errno.h>
#include <unistd.h>
#include "InetAddress.h"
//核心作用是创建一个具备 “非阻塞”“自动关闭 exec” 特性的 IPv4 TCP 流式套接字（socket）；
//
static int createNonblocking()
{
    int sockfd=::socket(AF_INET,SOCK_STREAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
    if(sockfd<0)// 判断套接字创建是否失败（失败时返回-1）
    {
        LOG_FATAL("%s:%s:%d listen socket create err:%d \n",__FILE__, __FUNCTION__ , __LINE__,errno);
    }
}
Acceptor::Acceptor(EventLoop *loop, const InetAddress &listenAddr, bool reuseport)
    :loop_(loop)
    ,acceptSocket_(createNonblocking())
    ,acceptChannel_(loop,acceptSocket_.fd())
    ,listenning_(false)
    {
    acceptSocket_.setReuseAddr(true);
    acceptSocket_.setReusePort(true);
    acceptSocket_.bindAddreass(listenAddr);
    //TcpServer::start()=》 Acceptor.listen 有新用户连接，执行一个回调，建立连接后，（connfd->channel->subloop）
    acceptChannel_.setReadCallback(std::bind(&Acceptor::handleRead,this));
    }


Acceptor::~ Acceptor()
{
    acceptChannel_.disableAll();
    acceptChannel_.remove();
}

   
void Acceptor::listen()
{
    listenning_=true;
    acceptSocket_.listen();
    acceptChannel_.enableReading();//将acceptChannel_注册到Poller,如果有事件发生，
    //acceptChannel_执行setReadCallback()
}
   
//listenfd有新事件发生了，就是有用户连接了
void Acceptor::headleRead()
{
    InetAddress peerAddr;
    int connfd=acceptSocket_.accept(&peerAddr);
    if(connfd>=0)
    {
        if(NewConnectionCallback_)
        {
            NewConnectionCallback_(connfd, peerAddr);//轮询找到subLoop,唤醒，分发当前新用户的channel
        }else{
            ::close(connfd);
        }
    }
    else{
         LOG_ERROR("%s:%s:%d accept err:%d \n",__FILE__, __FUNCTION__ , __LINE__,errno);
         if(errno==EMFILE)
         {
            LOG_ERROR("%s:%s:%d sockfd reached limit!%d \n",__FILE__, __FUNCTION__ , __LINE__,errno);
         }
        }
}