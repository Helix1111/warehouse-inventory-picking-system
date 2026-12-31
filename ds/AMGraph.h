#pragma once

#include <string>
#include "ds/LinkStack.h"
#include "ds/SeqList.h"
using namespace std;

const int MVNum = 128;     // 最大顶点数（支持答辩注入更大仓库图）
const int INF_DIST = 1e9;  // 无穷大距离

// 邻接矩阵无向网
struct AMGraph {
    string vexs[MVNum];      // 顶点表
    int arcs[MVNum][MVNum];  // 邻接矩阵
    int vexnum;              // 顶点数
    int arcnum;              // 边数
};

// 初始化图
inline void InitGraph(AMGraph &G) {
    G.vexnum = 0;
    G.arcnum = 0;
    for (int i = 0; i < MVNum; ++i) {
        for (int j = 0; j < MVNum; ++j) {
            G.arcs[i][j] = (i == j) ? 0 : INF_DIST;
        }
    }
}

// 查找顶点下标
inline int LocateVex(const AMGraph &G, const string &v) {
    for (int i = 0; i < G.vexnum; ++i) {
        if (G.vexs[i] == v) return i;
    }
    return -1;
}

// 添加顶点
inline int AddVex(AMGraph &G, const string &v) {
    int idx = LocateVex(G, v);
    if (idx != -1) return idx;
    if (G.vexnum >= MVNum) return -1;
    G.vexs[G.vexnum] = v;
    return G.vexnum++;
}

// 添加无向边
inline bool AddEdge(AMGraph &G, const string &v1, const string &v2, int w) {
    if (w <= 0) return false;
    int i = LocateVex(G, v1);
    int j = LocateVex(G, v2);
    if (i == -1 || j == -1 || i == j) return false;
    if (G.arcs[i][j] == INF_DIST) ++G.arcnum;
    if (w < G.arcs[i][j]) {
        G.arcs[i][j] = w;
        G.arcs[j][i] = w;
    }
    return true;
}

// 等长路径字典序比较
inline bool IsLexSmallerPath(const AMGraph &G, int v0, int candPrev, int target, const int Path[]) {
    string p1[MVNum], p2[MVNum];
    int len1 = 0, len2 = 0;

    LinkStack<int> s1;
    InitStack(s1);
    Push(s1, target);
    for (int u = candPrev; u != -1; u = Path[u]) {
        Push(s1, u);
        if (u == v0) break;
    }
    int node;
    while (Pop(s1, node)) p1[len1++] = G.vexs[node];

    LinkStack<int> s2;
    InitStack(s2);
    for (int u = target; u != -1; u = Path[u]) {
        Push(s2, u);
        if (u == v0) break;
    }
    while (Pop(s2, node)) p2[len2++] = G.vexs[node];

    int minLen = len1 < len2 ? len1 : len2;
    for (int i = 0; i < minLen; ++i) {
        if (p1[i] != p2[i]) return p1[i] < p2[i];
    }
    return len1 < len2;
}

// Dijkstra 最短路径
inline void ShortestPath_DIJ(const AMGraph &G, int v0, int D[], int Path[]) {
    int n = G.vexnum;
    bool S[MVNum];
    for (int v = 0; v < n; ++v) {
        S[v] = false;
        D[v] = G.arcs[v0][v];
        Path[v] = (D[v] < INF_DIST && v != v0) ? v0 : -1;
    }
    S[v0] = true;
    D[v0] = 0;

    for (int i = 1; i < n; ++i) {
        int minDist = INF_DIST, v = -1;
        for (int w = 0; w < n; ++w) {
            if (!S[w] && D[w] < minDist) {
                v = w;
                minDist = D[w];
            }
        }
        if (v == -1) break;
        S[v] = true;

        for (int w = 0; w < n; ++w) {
            if (S[w] || G.arcs[v][w] >= INF_DIST) continue;
            if (D[v] + G.arcs[v][w] < D[w]) {
                D[w] = D[v] + G.arcs[v][w];
                Path[w] = v;
            } else if (D[v] + G.arcs[v][w] == D[w] && Path[w] != -1) {
                if (IsLexSmallerPath(G, v0, v, w, Path)) {
                    Path[w] = v;
                }
            }
        }
    }
}

// 用链栈回溯最短路径
inline bool GetPathByStack(int v0, int dest, const int Path[], SqList<int> &outPath) {
    ClearList(outPath);
    if (v0 == dest) {
        ListPushBack(outPath, v0);
        return true;
    }
    if (Path[dest] == -1) return false;
    LinkStack<int> S;
    InitStack(S);
    int cur = dest;
    while (cur != -1) {
        Push(S, cur);
        if (cur == v0) break;
        cur = Path[cur];
    }
    if (cur != v0) {
        DestroyStack(S);
        return false;
    }
    int node;
    while (Pop(S, node)) ListPushBack(outPath, node);
    return true;
}

// Floyd 全源最短路径
inline void ShortestPath_Floyd(const AMGraph &G, int D[][MVNum]) {
    int n = G.vexnum;
    for (int i = 0; i < n; ++i) {
        for (int j = 0; j < n; ++j) D[i][j] = G.arcs[i][j];
    }
    for (int k = 0; k < n; ++k) {
        for (int i = 0; i < n; ++i) {
            for (int j = 0; j < n; ++j) {
                if (D[i][k] < INF_DIST && D[k][j] < INF_DIST &&
                    D[i][k] + D[k][j] < D[i][j]) {
                    D[i][j] = D[i][k] + D[k][j];
                }
            }
        }
    }
}
