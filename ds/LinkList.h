#pragma once
using namespace std;

// 单链表节点
template <typename T>
struct LNode {
    T data;       // 数据域
    LNode *next;  // 指针域
};

template <typename T>
using LinkList = LNode<T> *;

// 初始化
template <typename T>
void InitList(LinkList<T> &L) {
    L = new LNode<T>;
    L->next = nullptr;
}

// 清空数据节点
template <typename T>
void ClearList(LinkList<T> &L) {
    LNode<T> *p = L->next;
    while (p != nullptr) {
        LNode<T> *q = p->next;
        delete p;
        p = q;
    }
    L->next = nullptr;
}

// 销毁
template <typename T>
void DestroyList(LinkList<T> &L) {
    if (L == nullptr) return;
    ClearList(L);
    delete L;
    L = nullptr;
}

// 求长度
template <typename T>
int ListLength(LinkList<T> L) {
    int cnt = 0;
    LNode<T> *p = L->next;
    while (p != nullptr) {
        ++cnt;
        p = p->next;
    }
    return cnt;
}

// 尾插
template <typename T>
void ListPushBack(LinkList<T> &L, const T &e) {
    LNode<T> *p = L;
    while (p->next != nullptr) {
        p = p->next;
    }
    LNode<T> *s = new LNode<T>;
    s->data = e;
    s->next = nullptr;
    p->next = s;
}

// 第 i 位插入(1-based)
template <typename T>
bool ListInsert(LinkList<T> &L, int i, const T &e) {
    LNode<T> *p = L;
    int j = 0;
    while (p != nullptr && j < i - 1) {
        p = p->next;
        ++j;
    }
    if (p == nullptr || j > i - 1) return false;
    LNode<T> *s = new LNode<T>;
    s->data = e;
    s->next = p->next;
    p->next = s;
    return true;
}

// 删除第 i 位(1-based)
template <typename T>
bool ListDelete(LinkList<T> &L, int i) {
    LNode<T> *p = L;
    int j = 0;
    while (p->next != nullptr && j < i - 1) {
        p = p->next;
        ++j;
    }
    if (p->next == nullptr || j > i - 1) return false;
    LNode<T> *q = p->next;
    p->next = q->next;
    delete q;
    return true;
}
