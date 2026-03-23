/*
Buffer在muduo里的作用
1）接收缓冲区：攒数据，直到凑成一个完整包
- 从 socket  read  到 Buffer
- 一直攒，直到你能按协议拆出一条完整消息
- 读完一条，就把这部分从缓冲区移除，剩下的数据留在里面等下一条
2）发送缓冲区：攒数据，统一批量发
- 你要发的数据先写到 Buffer
- 底层可写时再一次性发出去
- 避免频繁  write ，减少系统调用，提高吞吐量
3）自动扩容、避免内存拷贝
- 内部是一块连续内存（类似 vector）
- 预留前置空间，方便直接在头部加协议长度字段
- 尽量零拷贝/少拷贝
*/

/*
缓冲区在读数据和写数据各自划分一块区域
Buffer 内部是一块连续的内存，被分成三个区域：
1. prependable bytes（前置预留区）
- 位置：从内存起始位置到  readerIndex 
- 作用：预留空间，方便在数据前面插入协议头（比如长度字段），避免内存拷贝。
2. readable bytes（可读区 / 内容区）
- 位置：从  readerIndex  到  writerIndex 
- 作用：存放已经从 socket 读到、但还没被应用层处理的数据，也就是有效内容。
3. writable bytes（可写区）
- 位置：从  writerIndex  到整个 buffer 的末尾（ size ）
- 作用：存放即将写入 socket、但还没发送出去的数据，或者等待写入的新数据。
*/

#pragma once
#include <vector>
#include <string>
#include <algorithm>
class Buffer
{
public:
static const size_t kCheapPrepend=8;
static const size_t kInitialSize=1024;
explicit Buffer(size_t initialSize = kInitialSize)
:buffer_(kCheapPrepend+initalSize)
, readerIndex_(kCheapPrepend)
, writerIndex_(kCheapPrepend)
{ }

size_t readableBytes() const
{
return writerIndex_-readerIndex_;
}

size_t writableBytes() const
{
return buffer_.size() - writerIndex_; 
}

size_t prependableBytes() const
{
return readerIndex_;
}

//返回缓冲区中可读数据的起始地址
const char* peek() const
{
return begin()+readerIndex_;
}
//onMessage  Buffer->string
/*readableBytes() ：返回当前缓冲区中可以读取的字节数。
len ：这是 retrieve(size_t len) 函数的参数，表示用户希望从缓冲区中读取并丢弃的字节数。
- 作用：当调用 retrieve(len) 时，程序会检查 len 是否小于等于readableBytes()，以确保不会读取超出缓冲区范围的数据。
*/
void retrieve(size_t len)
{//缓冲区没满，可以将readerIndex_后移
if(len<readableBytes()){
//应用只读取了刻度缓冲区的一部分，就是len，还剩下这个位置到writerIndex_
readerIndex_+=len;
}
else{
retrieveAll();
}
}
void retrieveAll()//复位
{
readerIndex_=writerIndex_=kCheapPrepend;
}
//把onMessage函数上报的Buffer数据，转成string类型的数据返回
std::string retrieveAllAsString()
{
return retrieveAsString(readableBytes());//n应用可读数据的长度
}
std::string retrieveAsString(size_t len)
{
std::string result(peek(), len);
retrieve(len);//上面一句把缓冲区中可读的数据，已经读取出来，这里肯定要对缓冲区做复位操作
return result;
}
//buffer_.size() - writeIndex_
void ensureWriteableBytes(size_t len)
{
if(writableBytes()<len)//需要扩容
{
makeSpace(len);//扩容函数
}
}
//把[data, data+len]内存上的数据，添加到writable缓冲区当中。
void append(const char *data, size_t len)
{//判断是否有len空间可用
ensureWriteableBytes(len);
std::copy(data, data+len,beginWrite());
writerIndex_+=len;
}

char* beginWrite()
{
return begin()+writeIndex_;
}
const char* beginWrite() const
{
return begin()+writeIndex_;
}

//从fd上读取数据
//安全版的read，把出错码通过指针带出来，防止errno被覆盖。
//readFd就是封装了read，并且把出错的错误码通过saveErrno带出来，不使用全局 errno。
ssize_t readFd(int fd, int* saveErrno);//从fd上读取数据
ssize_t writeFd(int fd, int *saveErrno); //通过fd发送数据

private:

//这两个 begin() 函数是C++中典型的重载（overload）设计，目的是为了同时支持可修改和不可修改的缓冲区访问，同时保证const正确性。
char* begin()
{
return &*buffer_.begin();//vector底层数组首元素的地址
}
const char* begin() const
{
return &*buffer_.begin();//vector底层数组首元素的地址
}

void makeSpace(size_t len)
{
if(writableBytes()+prependableBytes()<len+kCheapPrepend)
{
buffer_.resize(writerIndex_+len);
}
else{//将未读数据搬运到已读数据区
size_t readable = readableBytes();//先计算没读的数据
// 把 [readerIndex_, writerIndex_) 这段「待读数据」往前拷贝
std::copy(begin()+readerIndex_,
          begin()+writerIndex_,
      begin()+kCheapPrepend);
//重新定位指针
readerIndex_ = kCheapPrepend;
writerIndex_ = readerIndex_+readalbe;// 用的就是刚才算好的「待读长度」
}
}
std::vector<char> buffer_;
size_t readerIndex_;
size_t writerIndex_;
};