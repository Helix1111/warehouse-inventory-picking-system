#pragma once

#include "ds/SeqList.h"
using namespace std;

// 顺序查找，失败返回 -1
template <typename T, typename Key, typename KeyGetter>
int Search_Seq(const SqList<T> &L, const Key &key, KeyGetter getKey) {
    for (int i = 0; i < L.length; ++i) {
        if (getKey(L.elem[i]) == key) {
            return i;
        }
    }
    return -1;
}

// 折半查找，失败返回 -1
template <typename T, typename Key, typename KeyGetter>
int Search_Bin(const SqList<T> &L, const Key &key, KeyGetter getKey) {
    int low = 0, high = L.length - 1;
    while (low <= high) {
        int mid = low + (high - low) / 2;
        if (getKey(L.elem[mid]) == key) {
            return mid;
        } else if (key < getKey(L.elem[mid])) {
            high = mid - 1;
        } else {
            low = mid + 1;
        }
    }
    return -1;
}
