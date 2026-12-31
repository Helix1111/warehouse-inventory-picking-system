#pragma once

#include <cstdint>
#include <string>
using namespace std;

// 哈希表槽位
template <typename V>
struct HashNode {
    string key;  // 键
    V value;     // 值
    bool used;   // 是否占用
};

// 哈希表(线性探测)
template <typename V>
struct HashTable {
    HashNode<V> *table;  // 哈希数组
    int m;               // 表长
    int count;           // 元素数
};

// 字符串哈希函数
inline int HashFunc(const string &key, int m) {
    uint64_t h = 14695981039346656037ULL;
    for (unsigned char c : key) {
        h ^= c;
        h *= 1099511628211ULL;
    }
    return (int)(h % (uint64_t)m);
}

// 初始化
template <typename V>
void InitHash(HashTable<V> &HT, int tableSize = 20011) {
    HT.m = tableSize;
    HT.count = 0;
    HT.table = new HashNode<V>[HT.m];
    for (int i = 0; i < HT.m; ++i) {
        HT.table[i].used = false;
    }
}

// 销毁
template <typename V>
void DestroyHash(HashTable<V> &HT) {
    delete[] HT.table;
    HT.table = nullptr;
    HT.m = 0;
    HT.count = 0;
}

// 插入或更新
template <typename V>
bool InsertHash(HashTable<V> &HT, const string &key, const V &val) {
    if (HT.count >= HT.m) return false;
    int H0 = HashFunc(key, HT.m);
    for (int i = 0; i < HT.m; ++i) {
        int Hi = (H0 + i) % HT.m;
        if (!HT.table[Hi].used) {
            HT.table[Hi].key = key;
            HT.table[Hi].value = val;
            HT.table[Hi].used = true;
            ++HT.count;
            return true;
        }
        if (HT.table[Hi].key == key) {
            HT.table[Hi].value = val;
            return true;
        }
    }
    return false;
}

// 查找
template <typename V>
bool SearchHash(const HashTable<V> &HT, const string &key, V &outVal) {
    int H0 = HashFunc(key, HT.m);
    for (int i = 0; i < HT.m; ++i) {
        int Hi = (H0 + i) % HT.m;
        if (!HT.table[Hi].used) return false;
        if (HT.table[Hi].key == key) {
            outVal = HT.table[Hi].value;
            return true;
        }
    }
    return false;
}
