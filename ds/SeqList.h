#pragma once

using namespace std;

// 顺序表
template <typename T>
struct SqList {
    T *elem;       // 数组指针
    int length;    // 当前长度
    int capacity;  // 最大容量
};

// 初始化
template <typename T>
void InitList(SqList<T> &L, int initCap = 32) {
    L.capacity = initCap > 0 ? initCap : 32;
    L.elem = new T[L.capacity];
    L.length = 0;
}

// 销毁
template <typename T>
void DestroyList(SqList<T> &L) {
    delete[] L.elem;
    L.elem = nullptr;
    L.length = 0;
    L.capacity = 0;
}

// 清空
template <typename T>
void ClearList(SqList<T> &L) {
    L.length = 0;
}

// 2倍扩容
template <typename T>
void ExpandList(SqList<T> &L) {
    int newCap = L.capacity * 2;
    T *newElem = new T[newCap];
    for (int i = 0; i < L.length; ++i) {
        newElem[i] = L.elem[i];
    }
    delete[] L.elem;
    L.elem = newElem;
    L.capacity = newCap;
}

// 获取长度
template <typename T>
int ListLength(const SqList<T> &L) {
    return L.length;
}

// 尾插
template <typename T>
void ListPushBack(SqList<T> &L, const T &e) {
    if (L.length >= L.capacity) {
        ExpandList(L);
    }
    L.elem[L.length++] = e;
}

// 取第 i 个元素(1-based)
template <typename T>
bool GetElem(const SqList<T> &L, int i, T &e) {
    if (i < 1 || i > L.length) {
        return false;
    }
    e = L.elem[i - 1];
    return true;
}

// 第 i 位插入(1-based)
template <typename T>
bool ListInsert(SqList<T> &L, int i, const T &e) {
    if (i < 1 || i > L.length + 1) {
        return false;
    }
    if (L.length >= L.capacity) {
        ExpandList(L);
    }
    for (int j = L.length - 1; j >= i - 1; --j) {
        L.elem[j + 1] = L.elem[j];
    }
    L.elem[i - 1] = e;
    ++L.length;
    return true;
}

// 删除第 i 位(1-based)
template <typename T>
bool ListDelete(SqList<T> &L, int i) {
    if (i < 1 || i > L.length) {
        return false;
    }
    for (int j = i; j < L.length; ++j) {
        L.elem[j - 1] = L.elem[j];
    }
    --L.length;
    return true;
}
