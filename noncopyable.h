#pragma once //防止头文件包含
class noncopyable { 
protected: //允许子类构造和析构 
noncopyable() = default;
  ~noncopyable() = default; 
  public:
// C++11 后也可以用 delete 直接禁用 
noncopyable(const noncopyable&) = delete; 
noncopyable& operator=(const noncopyable&) = delete; 
};
