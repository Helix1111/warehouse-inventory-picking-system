#pragma once

#include <string>
#include "ds/SeqList.h"
using namespace std;

// 货位树节点(孩子-兄弟法)
struct CSTNode {
    string id;             // 节点编号
    int level;             // 层级:0根/1区/2架/3位
    CSTNode *firstchild;   // 第一个孩子
    CSTNode *nextsibling;  // 下一个兄弟
};

using LocationTree = CSTNode *;

// 初始化树
inline void InitTree(LocationTree &T) {
    T = new CSTNode{"Warehouse", 0, nullptr, nullptr};
}

// 销毁树
inline void DestroyTree(LocationTree &T) {
    if (T == nullptr) return;
    DestroyTree(T->firstchild);
    DestroyTree(T->nextsibling);
    delete T;
    T = nullptr;
}

// 查找直接子节点
inline CSTNode *FindChild(CSTNode *parent, const string &id) {
    if (parent == nullptr) return nullptr;
    CSTNode *p = parent->firstchild;
    while (p != nullptr) {
        if (p->id == id) return p;
        p = p->nextsibling;
    }
    return nullptr;
}

// 查找或新增子节点
inline CSTNode *GetOrAddChild(CSTNode *parent, const string &id, int level) {
    CSTNode *p = FindChild(parent, id);
    if (p != nullptr) return p;

    CSTNode *node = new CSTNode{id, level, nullptr, nullptr};
    if (parent->firstchild == nullptr) {
        parent->firstchild = node;
    } else {
        CSTNode *tail = parent->firstchild;
        while (tail->nextsibling != nullptr) tail = tail->nextsibling;
        tail->nextsibling = node;
    }
    return node;
}

// 添加货位
inline void AddLocation(LocationTree T, const string &zone, const string &rackId, const string &locId) {
    CSTNode *zNode = GetOrAddChild(T, zone, 1);
    CSTNode *rNode = GetOrAddChild(zNode, rackId, 2);
    GetOrAddChild(rNode, locId, 3);
}

// 收集子树所有货位
inline void CollectLocations(CSTNode *node, SqList<string> &outLocs) {
    if (node == nullptr) return;
    if (node->level == 3) ListPushBack(outLocs, node->id);
    CSTNode *c = node->firstchild;
    while (c != nullptr) {
        CollectLocations(c, outLocs);
        c = c->nextsibling;
    }
}

// 按库区查货位
inline bool GetLocationsByZone(LocationTree T, const string &zone, SqList<string> &outLocs) {
    ClearList(outLocs);
    CSTNode *zNode = FindChild(T, zone);
    if (zNode == nullptr) return false;
    CollectLocations(zNode, outLocs);
    return true;
}

// 按货架查货位
inline bool GetLocationsByRack(LocationTree T, const string &rackId, SqList<string> &outLocs) {
    ClearList(outLocs);
    CSTNode *zNode = T->firstchild;
    while (zNode != nullptr) {
        CSTNode *rNode = FindChild(zNode, rackId);
        if (rNode != nullptr) {
            CollectLocations(rNode, outLocs);
            return true;
        }
        zNode = zNode->nextsibling;
    }
    return false;
}
