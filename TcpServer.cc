#include "TcpServer.h"
#include "Logger.h"
#include <functional>
EventLoop* CheckLoopNotNull(EventLoop *loop)
{
if(loop==nullptr)
{LOG_FATAL("%s:%s:%d mainloop is null \n", __FILE__, __FUNCTION__, __LINE__);
//定义哪个文件哪一行出错了
}
return loop;
}

TcpServer::TcpServer(EventLoop *loop,
            const InetAddress &listenAddr,
const std::string &nameArg,
            Option option =kNoReusePort)
: loop_(CheckLoopNotNull(loop))
, ipPort_(listenAddr.toIpPort())
, name_(nameArg)
, acceptor_(new Acceptor(loop, listenAddr, option==kReusePort))
, threadPool_(new EventLoopThreadPool(loop,name_))
, connectionCallback_()
, messageCallback_()
, nextConnId_(1)
{
    //TcpServer里设置连接回调:当有新用户连接时，会执行TcpServer::newConnection回调
acceptor_->setNewConnectionCallback(std::bind(&TcpServer::newConnection, this,
    std::placeholders::_1, std::placeholders::_2));
}

//设置底层subloop的个数
void TcpServer::setThreadNum(int numThreads)
{
    threadPool_->setThreadNum(numThreads);
}

//开启服务器监听 loop.loop()
void TcpServer::start()
{
    if(started_++==0)//防止一个TcpServer对象被start多次
    {
        threadPool_->start(threadInitCallback_);//启动底层的loop线程池
        loop_->runInLoop(std::bind(&Acceptor::listen, acceptor_.get()));
    }
}

void TcpServer::newConnetion(int sockfd, const InetAddress &peerAddr)
{
    
}