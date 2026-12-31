#pragma once

using namespace std;

// 链队节点
template <typename T>
struct QNode {
    T data;       // 数据域
    QNode *next;  // 指针域
};

// 链队列
template <typename T>
struct LinkQueue {
    QNode<T> *front;  // 队头指针
    QNode<T> *rear;   // 队尾指针
    int length;       // 队列长度
};

// 初始化
template <typename T>
void InitQueue(LinkQueue<T> &Q) {
    Q.front = Q.rear = new QNode<T>;
    Q.front->next = nullptr;
    Q.length = 0;
}

// 判空
template <typename T>
bool QueueEmpty(const LinkQueue<T> &Q) {
    return Q.front == Q.rear;
}

// 长度
template <typename T>
int QueueLength(const LinkQueue<T> &Q) {
    return Q.length;
}

// 入队
template <typename T>
void EnQueue(LinkQueue<T> &Q, const T &e) {
    QNode<T> *p = new QNode<T>;
    p->data = e;
    p->next = nullptr;
    Q.rear->next = p;
    Q.rear = p;
    ++Q.length;
}

// 出队
template <typename T>
bool DeQueue(LinkQueue<T> &Q, T &e) {
    if (Q.front == Q.rear) return false;
    QNode<T> *p = Q.front->next;
    e = p->data;
    Q.front->next = p->next;
    if (Q.rear == p) Q.rear = Q.front;
    delete p;
    --Q.length;
    return true;
}

// 取队头
template <typename T>
bool GetHead(const LinkQueue<T> &Q, T &e) {
    if (Q.front == Q.rear) return false;
    e = Q.front->next->data;
    return true;
}

// 按条件删除节点
template <typename T, typename Pred>
bool RemoveFromQueue(LinkQueue<T> &Q, Pred pred, T &removedOut) {
    QNode<T> *prev = Q.front;
    QNode<T> *curr = Q.front->next;
    while (curr != nullptr) {
        if (pred(curr->data)) {
            removedOut = curr->data;
            prev->next = curr->next;
            if (Q.rear == curr) Q.rear = prev;
            delete curr;
            --Q.length;
            return true;
        }
        prev = curr;
        curr = curr->next;
    }
    return false;
}

// 销毁
template <typename T>
void DestroyQueue(LinkQueue<T> &Q) {
    T tmp;
    while (DeQueue(Q, tmp)) {
    }
    delete Q.front;
    Q.front = Q.rear = nullptr;
}
