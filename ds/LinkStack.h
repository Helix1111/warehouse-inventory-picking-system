#pragma once

using namespace std;

// 链栈节点
template <typename T>
struct StackNode {
    T data;           // 数据域
    StackNode *next;  // 指针域
};

template <typename T>
using LinkStack = StackNode<T> *;

// 初始化
template <typename T>
void InitStack(LinkStack<T> &S) {
    S = nullptr;
}

// 判空
template <typename T>
bool StackEmpty(LinkStack<T> S) {
    return S == nullptr;
}

// 入栈
template <typename T>
void Push(LinkStack<T> &S, const T &e) {
    StackNode<T> *p = new StackNode<T>;
    p->data = e;
    p->next = S;
    S = p;
}

// 出栈
template <typename T>
bool Pop(LinkStack<T> &S, T &e) {
    if (S == nullptr) return false;
    e = S->data;
    StackNode<T> *p = S;
    S = S->next;
    delete p;
    return true;
}

// 取栈顶
template <typename T>
bool GetTop(LinkStack<T> S, T &e) {
    if (S == nullptr) return false;
    e = S->data;
    return true;
}

// 销毁
template <typename T>
void DestroyStack(LinkStack<T> &S) {
    T tmp;
    while (Pop(S, tmp)) {
    }
}
