#include "TcpConnection.h"
#include "Logger.h"
#include "Socket.h"
#include "Channel.h"
#include "EventLoop.h"
#include <functional>
#include <errno.h>
#include "EventLoop.h"
#include <sys/types.h>
#include <sys/socket.h>
#include <strings.h>
#include <netinet/tcp.h>



static EventLoop* CheckLoopNotNull(EventLoop *loop)
{
if(loop==nullptr)
{
LOG_FATAL("%s:%s:%d TcpConnection Loop is null! \n", __FILE__, __FUNCTION__, __LINE__);
}
return loop;
}
TcpConnection::TcpConnection( EventLoop *Loop,
                const std::string &name,
                int sockfd,
                const InetAddress& localAddr,
                const InetAddress& peerAddr)
: loop_(CheckLoopNotNull(loop))
, name_(nameArg)
, state_(kConnecting)
, reading(true)
, socket_(new Socket(sockfd))
, channel_(new Channel(loop, sockfd))
, localAddr_(localAddr)
, peerAddr_(peerAddr)
, highWaterMark_(64*1024*1024)
{
//下面给channel设置相应的回调函数，Poller给channel通知感兴趣的事件发生，channel会回调相应的操作函数
//在对象B内调用对象A内的func函数。我就需要通过bind确认func是A内对象
channel_->setReadCallback(
std::bind(&TcpConnection::handleRead, this, std::placeholders:_1) );
channel_->setWriteCallback(
std::bind(&TcpConnection::handleWrite, this) );
channel_->setCloseCallback(
std::bind(&TcpConnection::handleClose, this) );
channel_->setErrorCallback(
std::bind(&TcpConnection::handleError, this) );
LOG_INFO("TcpConnection::ctor[%s] at fd =%d\n", name_.c_str(), sockfd);
socket_->setKeepAlive(true);
}

TcpConnection::~TcpConnection()
{
LOG_INFO("TcpConnection::dtor[%s] at fd=%d state=%d \n",
name.c_str(), channel_->fd(), state_);
}

//往一个已经建立好的TCP连接发送数据，并且严格保证线程安全
void TcpConnection::send(const std::string &buf)
{
if(state_==kConnected)//只有连接真正建立成功时，才允许发送
{
if(loop_->isInLoopThread() )//判断是否在当前线程
{//情况1：当前就是 IO 线程
//直接调用真正发送函数 sendInLoop ，把字符串的地址和长度传过去
sendInLoop(buf.c_str(), buf.size() );
}
else
{//情况2：不在 IO 线程，-  runInLoop ：把一个函数/任务丢到 IO 线程里去执行
loop_->runInLoop(std::bind(&TcpConnection::sendInLoop, this, buf.c_str(), buf.size() ) );
}
}
}

/**
*发送数据 应用写的快， 而内核发送数据慢， 需要把待发送数据写入缓冲区，而且设置了水位回调
*/
/*
TcpConnection::send () 就是用来完成服务端和客户端之间的双向通信，而通信的数据内容、
格式、逻辑完全由你（开发者 / 用户）自定义。
服务端调用send()：把自定义数据从服务端发往客户端
客户端调用send()可以把数据发往服务端
*/
void TcpConnection::sendInLoop(const void* data, size_t len)
{
ssize_t nwrote=0;
ssize_t remaining = len;
bool faultError=false;

//之前调用过该connection的shutdown，不能再进行发送了
if(state_==kDisconnected)
{
LOG_ERROR("disconnected, give up writing!");
return;
}

//这是第一次开始写，之前没有任何数据在排队，也没有写事件在跑。
//表示channel_第一次开始写数据，而且缓冲区没有待发送数据
if(!channel_->isWriting()&&outputBuffer_.readableBytes()==0)
{
nwrote=::write(channel_->fd(), data, len);//返回实际发出去的字节数
if(nwrote>=0)
{
remaining = len-nwrote;//- 如果 write 成功（没出错）
//- 剩下没发完的 = 总长度 - 已发送长度
if(remaining==0&&writeCompleteCallback_)//都发送完了且需要调用发送完毕的回调
//既然在这里数据全部发送完毕，就不用再给channel设置epollout事件了
loop_->queueInLoop(std::bind(writeCompleteCallback_, shared_from_this() ) );
}
}
else//nwrote<0
{
    nwrote=0;
    if(errno!=EWOULDBLOCK)
    {
        LOG_ERROR("TcpConnection::sendInLoop");
        if(errno==EPIPE||errno==ECONNRESET)
        {
            faultError=true;
        }
    }
}
/*
*说明当前这一次true,并没有把数据全部发送出去 剩余的数据需要保存到缓冲区当中，然后给channel
*注册epollout事件，poller发现tcp的发送缓冲区有空间，会通知相应的sock-channel，调用
*writeCallback_回调方法，也就是调用TcpConnection::handleWrite方法，把发送缓冲区中的全部数据发送完成
*/

/*
当应用层输出缓冲区的待发送数据量达到预设的 “高水位阈值” 时，触发回调通知用户 “发送速度过快，
需要限流”，避免缓冲区无限膨胀导致内存溢出。
*/
if(!faultError && remaining>0)
{
    //目前发送缓冲区待发生数据的长度
    ssize_t oldlen = outputBuffer_.readableBytes();
    //oldlen是缓冲区已有的待发数据，remaining是本次新增的待发数据
    //// 2. 核心判断：是否“刚触发高水位”
    if(oldlen+remaining>=highWaterMark_// 缓冲后总数据≥高水位阈值
      && oldlen<highWaterMark_ // 缓冲前数据<高水位阈值（避免重复触发）
      && highWaterMarkCallback_)// 用户设置了高水位回调
      {
        loop_->queueInLoop(
            std::bind(highWaterMarkCallback_, shared_from_this(), olden+remaining)
        );
      }
      //将待发送数据添加到缓冲区中
      outputBuffer_.append((char*)date+nwrote, remaining);
      if(!channel_->iswriting())
      {
        channel_->enableWriting();//注册channel的写事件，否则poller不会给channel通知epollout
      }
}
}


//连接建立
void TcpConnection::connectEstablished(){
    setState(kConnected);
    //调用 shared_from_this() 时，会返回一个指向当前对象的 std::shared_ptr 实例
    channel_->tie(shared_from_this());
    channel_->enableReading();//向poller注册channel的epollin事件

    //新连接建立，执行回调
    connectionCallback_(shared_from_this());
}


//连接销毁
void TcpConnection::connectionDestroyed(){
    if(stste_==kConnected){
        channel_->disableAll();//把channel的所有感兴趣的事件，从poller中del掉
        connectionCallback_(shared_from_this());
    }
    channel_->remove();//把channel从poller中删除掉
}

//关闭连接：网络层面使TCP断开，释放内核资源
void TcpConnection::shutdown(){
    if(state_==kConnected){
        setState(kDisconnecting);
        loop_->runInLoop(
            std::bind(&TcpConnection::shutdownInLoop, this);
        );
    }

}

//连接销毁：指Tcpconnection对象的析构
void TcpConnection::shutdownInLoop( ){
    if(!channel_->isWriting()){//说明当前outputBuffer中的数据已经全部发送完成
        
    }
}


void TcpConnection:: handleRead(Timestamp receiveTime)
{
int savedErrno = 0;//保存的错误号，0表示没有错误。
//返回n判断事件是否读取正常
ssize_t n = inputBuffer_.readFd(channel_->fd(), &savedErrno);
if(n>0)
{
//已建立连接的用户，有可读事件发生了，调用用户传入的回调操作onMessage
messageCallback_(std::shared_from_this(), &inputBuffer_,receiveTime);
}
else if(n==0){
handleClose();
}
else
{
errno = savedErrno;
LOG_ERROR("TcpConnection::handleRead");
handleError();
}
}

void TcpConnection::handleWrite( )
{
if(channel_->isWriting())
{
int savedErrno = 0;
ssize_t n = outputBuffer_.writeFd(channel_->fd());
if(n>0)
{
outputBuffer_.retrieve(n);
if(outputBuffer_.readableBytes()==0)
{
channel_->disableWriting();
if(writeCompleteCallback_)
{//唤醒loop_对应的thread线程，执行回调
loop_->queueLoop(
std::bind(writeCompleteCallback_, std::shared_from_this())
);
}
if(state_==kDisconnecting){
shutdownInLoop();
}
}
}
else {
LOG_ERROR("TcpConnection::handleWrite");
}
}
else{
LOG_ERROR("TcpConnection fd =%d is down, no more writing \n", channel_->fd() );
}
}
void TcpConnection::handleClose( )
{
LOG_INFO("fd=%d state=%d \n", channel_->fd(), state_);
setState(kDisconnected());
channel_->disableAll();//channel对所有事件不感兴趣

TcpConnectionPtr connptr(std::shared_from_this() );
connectionCallback_(connPtr);//执行连接关闭的回调
closeCallback_(connPtr);//关闭连接的回调
} 
void TcpConnection::handleError( )
{
int optval;
socklen_t optlen = sizeof optval;
int err = 0;
if(::getsocketopt(channel->fd(), SOL_SO_ERROR, &optval, &optlen)<0)
{
err=errno;
}
else
{
err=optval;
}
LOG_ERROR("TcpConnection::handleError name:%s - SO_ERROR:%d\n", name_.c_str(), err);
}  






