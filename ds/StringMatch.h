#pragma once

#include <string>
using namespace std;

// BF 匹配，失败返回 -1
inline int Index_BF(const string &S, const string &T, int pos = 0) {
    int n = (int)S.size();
    int m = (int)T.size();
    if (m == 0) return pos;
    int i = pos, j = 0;
    while (i < n && j < m) {
        if (S[i] == T[j]) {
            ++i;
            ++j;
        } else {
            i = i - j + 1;
            j = 0;
        }
    }
    return (j == m) ? (i - m) : -1;
}

// 求 KMP 的 nextval 数组
inline void get_nextval(const string &T, int nextval[]) {
    int m = (int)T.size();
    if (m <= 0) return;
    int i = 0, j = -1;
    nextval[0] = -1;
    while (i < m - 1) {
        if (j == -1 || T[i] == T[j]) {
            ++i;
            ++j;
            nextval[i] = (T[i] != T[j]) ? j : nextval[j];
        } else {
            j = nextval[j];
        }
    }
}

// KMP 匹配，失败返回 -1
inline int Index_KMP(const string &S, const string &T, int pos = 0) {
    int n = (int)S.size();
    int m = (int)T.size();
    if (m == 0) return pos;
    int *nextval = new int[m];
    get_nextval(T, nextval);

    int i = pos, j = 0;
    while (i < n && j < m) {
        if (j == -1 || S[i] == T[j]) {
            ++i;
            ++j;
        } else {
            j = nextval[j];
        }
    }
    delete[] nextval;
    return (j == m) ? (i - m) : -1;
}
