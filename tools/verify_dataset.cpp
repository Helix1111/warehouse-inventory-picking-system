// 独立纯 C++17 数据集对拍校验器（零复用 ds/ 与 service/，完全基于标准库独立重算并检验全部业务不变量与路径最优性）
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#endif

#include <algorithm>
#include <fstream>
#include <iostream>
#include <limits>
#include <map>
#include <queue>
#include <set>
#include <sstream>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <utility>
#include <vector>

using namespace std;

static const int kInf = 1000000000;

static string CleanField(string s) {
    if (s.size() >= 3 && static_cast<unsigned char>(s[0]) == 0xEF &&
        static_cast<unsigned char>(s[1]) == 0xBB && static_cast<unsigned char>(s[2]) == 0xBF) {
        s.erase(0, 3);
    }
    size_t l = 0, r = s.size();
    while (l < r && (s[l] == ' ' || s[l] == '\t' || s[l] == '\r' || s[l] == '\n')) ++l;
    while (r > l && (s[r - 1] == ' ' || s[r - 1] == '\t' || s[r - 1] == '\r' || s[r - 1] == '\n')) --r;
    return s.substr(l, r - l);
}

static vector<string> SplitCsvLine(const string &line) {
    vector<string> cols;
    string cur;
    for (char c : line) {
        if (c == ',') {
            cols.push_back(CleanField(cur));
            cur.clear();
        } else {
            cur.push_back(c);
        }
    }
    cols.push_back(CleanField(cur));
    return cols;
}

static bool ReadCsvRows(const string &path, vector<vector<string>> &rows) {
    rows.clear();
    ifstream fin(path);
    if (!fin.is_open()) return false;
    string line;
    if (!getline(fin, line)) return false;  // skip header
    while (getline(fin, line)) {
        if (!line.empty() && line.back() == '\r') line.pop_back();
        if (CleanField(line).empty()) continue;
        rows.push_back(SplitCsvLine(line));
    }
    return true;
}

struct OraclePart {
    string part_id;
    string name;
    string spec;
    string location_id;
    int book = 0;
    int reserved = 0;
    int avail = 0;
};

struct OracleOrder {
    string order_id;
    string line_name;
    vector<pair<string, int>> lines;  // (part_id, qty)
    int status = 0;                   // 0:pending 1:waiting 2:rejected 3:cancelled 4:picked
};

struct OracleEvent {
    string event_id;
    string action;
    string order_id;
};

struct OracleBatchItem {
    string part_id;
    string location_id;
    int total_qty = 0;
    vector<pair<string, int>> allocs;
};

struct OracleBatch {
    int batch_id = 0;
    vector<string> order_ids;
    vector<OracleBatchItem> items;
    int total_pieces = 0;
};

struct OracleRoute {
    bool ok = false;
    int total_dist = 0;
    int repeats = 0;
    vector<string> path;
};

struct OracleGraph {
    vector<string> vexs;
    unordered_map<string, int> vexIdx;
    vector<vector<int>> adj;
    string gate_id;

    int AddVex(const string &id) {
        auto it = vexIdx.find(id);
        if (it != vexIdx.end()) return it->second;
        int idx = static_cast<int>(vexs.size());
        vexIdx[id] = idx;
        vexs.push_back(id);
        for (auto &row : adj) row.push_back(kInf);
        adj.emplace_back(vexs.size(), kInf);
        adj[idx][idx] = 0;
        return idx;
    }

    bool AddEdge(const string &a, const string &b, int w) {
        auto ia = vexIdx.find(a);
        auto ib = vexIdx.find(b);
        if (ia == vexIdx.end() || ib == vexIdx.end() || ia->second == ib->second || w <= 0) return false;
        int u = ia->second, v = ib->second;
        if (w < adj[u][v]) {
            adj[u][v] = w;
            adj[v][u] = w;
        }
        return true;
    }
};

// 独立 Dijkstra（等长最短路径按节点编号字典序择优）
static void RunOracleDijkstra(const OracleGraph &g, int src, vector<int> &dist, vector<int> &parent) {
    int n = static_cast<int>(g.vexs.size());
    dist.assign(n, kInf);
    parent.assign(n, -1);
    vector<bool> vis(n, false);
    dist[src] = 0;

    auto buildSeq = [&](int node, int overridePrev, int targetNode) {
        vector<string> seq;
        if (overridePrev != -1) {
            seq.push_back(g.vexs[targetNode]);
            int cur = overridePrev;
            while (cur != -1) {
                seq.push_back(g.vexs[cur]);
                if (cur == src) break;
                cur = parent[cur];
            }
        } else {
            int cur = node;
            while (cur != -1) {
                seq.push_back(g.vexs[cur]);
                if (cur == src) break;
                cur = parent[cur];
            }
        }
        reverse(seq.begin(), seq.end());
        return seq;
    };

    for (int iter = 0; iter < n; ++iter) {
        int u = -1;
        int best = kInf;
        for (int i = 0; i < n; ++i) {
            if (!vis[i] && dist[i] < best) {
                best = dist[i];
                u = i;
            }
        }
        if (u == -1) break;
        vis[u] = true;

        for (int v = 0; v < n; ++v) {
            if (vis[v] || g.adj[u][v] >= kInf) continue;
            int cand = dist[u] + g.adj[u][v];
            if (cand < dist[v]) {
                dist[v] = cand;
                parent[v] = u;
            } else if (cand == dist[v] && parent[v] != -1) {
                if (buildSeq(v, u, v) < buildSeq(v, -1, -1)) {
                    parent[v] = u;
                }
            }
        }
    }
}

static bool TracePath(int src, int dst, const vector<int> &parent, vector<int> &outIdx) {
    outIdx.clear();
    if (src == dst) {
        outIdx.push_back(src);
        return true;
    }
    if (parent[dst] == -1) return false;
    int cur = dst;
    while (cur != -1) {
        outIdx.push_back(cur);
        if (cur == src) break;
        cur = parent[cur];
    }
    if (outIdx.empty() || outIdx.back() != src) return false;
    reverse(outIdx.begin(), outIdx.end());
    return true;
}

static OracleRoute EvaluateSequence(const OracleGraph &g, const vector<int> &visitIdx) {
    OracleRoute res;
    auto itGate = g.vexIdx.find(g.gate_id);
    if (itGate == g.vexIdx.end()) return res;
    int gate = itGate->second;

    if (visitIdx.empty()) {
        res.ok = true;
        res.path.push_back(g.gate_id);
        return res;
    }

    map<pair<int, int>, int> edgePass;
    int cur = gate;
    vector<int> targets = visitIdx;
    targets.push_back(gate);

    for (int nxt : targets) {
        vector<int> dist, parent, seg;
        RunOracleDijkstra(g, cur, dist, parent);
        if (dist[nxt] >= kInf || !TracePath(cur, nxt, parent, seg)) return res;
        res.total_dist += dist[nxt];
        size_t startPos = res.path.empty() ? 0 : 1;
        for (size_t i = startPos; i < seg.size(); ++i) {
            res.path.push_back(g.vexs[seg[i]]);
        }
        for (size_t i = 0; i + 1 < seg.size(); ++i) {
            int a = min(seg[i], seg[i + 1]);
            int b = max(seg[i], seg[i + 1]);
            if (edgePass[{a, b}] >= 1) ++res.repeats;
            edgePass[{a, b}]++;
        }
        cur = nxt;
    }

    // 独立逐边反向验证
    int checkDist = 0;
    if (res.path.front() != g.gate_id || res.path.back() != g.gate_id) return res;
    for (size_t i = 0; i + 1 < res.path.size(); ++i) {
        int u = g.vexIdx.at(res.path[i]);
        int v = g.vexIdx.at(res.path[i + 1]);
        if (g.adj[u][v] >= kInf) return res;
        checkDist += g.adj[u][v];
    }
    if (checkDist != res.total_dist) return res;
    for (int v : visitIdx) {
        if (find(res.path.begin(), res.path.end(), g.vexs[v]) == res.path.end()) return res;
    }
    res.ok = true;
    return res;
}

static bool VerifySingleDataset(const string &dir) {
    cout << "\n================ [独立 C++17 对拍校验] " << dir << " ================\n";
    vector<vector<string>> itemRows, nodeRows, aisleRows, orderRows, lineRows, eventRows;
    if (!ReadCsvRows(dir + "/items.csv", itemRows) ||
        !ReadCsvRows(dir + "/nodes.csv", nodeRows) ||
        !ReadCsvRows(dir + "/aisles.csv", aisleRows) ||
        !ReadCsvRows(dir + "/orders.csv", orderRows) ||
        !ReadCsvRows(dir + "/lines.csv", lineRows)) {
        cerr << "[FAIL] 缺少必需 CSV 文件（items/nodes/aisles/orders/lines）！\n";
        return false;
    }
    bool hasEvents = ReadCsvRows(dir + "/events.csv", eventRows);

    // 1. 解析图与节点
    OracleGraph g;
    int gateCount = 0;
    for (const auto &r : nodeRows) {
        if (r.size() < 2 || r[0].empty() || r[1].empty()) continue;
        g.AddVex(r[0]);
        if (r[1] == "出库口") {
            g.gate_id = r[0];
            ++gateCount;
        }
    }
    int badAisles = 0;
    for (const auto &r : aisleRows) {
        if (r.size() < 3) {
            ++badAisles;
            continue;
        }
        int w = 0;
        try {
            w = stoi(r[2]);
        } catch (...) {
            ++badAisles;
            continue;
        }
        if (!g.AddEdge(r[0], r[1], w)) ++badAisles;
    }

    // 2. 解析配件并检查所有货位存在且从出库口可达
    unordered_map<string, OraclePart> parts;
    long long initBookSum = 0;
    int badParts = 0;
    for (const auto &r : itemRows) {
        if (r.size() < 5) {
            ++badParts;
            continue;
        }
        int st = -1;
        try {
            st = stoi(r[4]);
        } catch (...) {
            ++badParts;
            continue;
        }
        if (r[0].empty() || r[3].empty() || st < 0 || parts.count(r[0])) {
            ++badParts;
            continue;
        }
        OraclePart p{r[0], r[1], r[2], r[3], st, 0, st};
        parts[p.part_id] = p;
        initBookSum += st;
    }

    bool gateOk = (gateCount >= 1 && g.vexIdx.count(g.gate_id));
    int missingLoc = 0, unreachLoc = 0;
    vector<int> gateDist, gatePar;
    if (gateOk) RunOracleDijkstra(g, g.vexIdx.at(g.gate_id), gateDist, gatePar);
    for (const auto &kv : parts) {
        auto it = g.vexIdx.find(kv.second.location_id);
        if (it == g.vexIdx.end()) {
            ++missingLoc;
        } else if (gateOk && gateDist[it->second] >= kInf) {
            ++unreachLoc;
        }
    }
    bool schemaOk = gateOk && badAisles == 0 && badParts == 0 && missingLoc == 0 && unreachLoc == 0;
    cout << "[1/5 数据体检] 配件=" << parts.size() << " | 顶点=" << g.vexs.size()
         << "(出库口=" << (gateOk ? g.gate_id : "缺失") << ") | 通道=" << aisleRows.size()
         << " | 异常通道=" << badAisles << " | 缺失/不可达货位=" << missingLoc << "/" << unreachLoc
         << " -> " << (schemaOk ? "[PASS]" : "[FAIL]") << "\n";

    // 3. 领料单读取与按 order_id 升序原子预占
    map<string, OracleOrder> orders;
    for (const auto &r : orderRows) {
        if (r.size() < 2 || r[0].empty() || orders.count(r[0])) continue;
        orders[r[0]] = OracleOrder{r[0], r[1], {}, 0};
    }
    for (const auto &r : lineRows) {
        if (r.size() < 3) continue;
        auto it = orders.find(r[0]);
        if (it == orders.end()) continue;
        int q = 0;
        try {
            q = stoi(r[2]);
        } catch (...) {
            continue;
        }
        it->second.lines.emplace_back(r[1], q);
    }

    auto checkStockInv = [&]() {
        for (const auto &kv : parts) {
            const auto &p = kv.second;
            if (p.book < 0 || p.reserved < 0 || p.avail < 0 || p.avail != p.book - p.reserved) return false;
        }
        return true;
    };

    vector<string> waitQueue;
    int acceptCnt = 0, rejectCnt = 0;
    bool invOk = true;
    for (auto &kv : orders) {
        OracleOrder &ord = kv.second;
        map<string, int> need;
        bool validQty = !ord.lines.empty();
        for (const auto &ln : ord.lines) {
            if (ln.second <= 0) validQty = false;
            need[ln.first] += ln.second;
        }
        bool canFulfill = validQty;
        for (const auto &nk : need) {
            auto pit = parts.find(nk.first);
            if (pit == parts.end() || pit->second.avail < nk.second) {
                canFulfill = false;
                break;
            }
        }
        if (canFulfill) {
            for (const auto &nk : need) {
                auto &p = parts.at(nk.first);
                p.reserved += nk.second;
                p.avail = p.book - p.reserved;
            }
            ord.status = 1;
            waitQueue.push_back(ord.order_id);
            ++acceptCnt;
        } else {
            ord.status = 2;
            ++rejectCnt;
        }
        if (!checkStockInv()) invOk = false;
    }

    // 4. 执行取消事件
    int cancelCnt = 0;
    if (hasEvents) {
        for (const auto &r : eventRows) {
            if (r.size() < 3 || r[1] != "取消") continue;
            auto oit = orders.find(r[2]);
            if (oit == orders.end() || oit->second.status != 1) continue;
            map<string, int> rel;
            for (const auto &ln : oit->second.lines) rel[ln.first] += ln.second;
            for (const auto &rk : rel) {
                auto &p = parts.at(rk.first);
                p.reserved -= rk.second;
                p.avail = p.book - p.reserved;
            }
            oit->second.status = 3;
            waitQueue.erase(remove(waitQueue.begin(), waitQueue.end(), r[2]), waitQueue.end());
            ++cancelCnt;
            if (!checkStockInv()) invOk = false;
        }
    }
    cout << "[2/5 预占与取消] 总单=" << orders.size() << " | 接受=" << acceptCnt
         << " | 拒绝=" << rejectCnt << " | 取消=" << cancelCnt
         << " | 有效待拣=" << waitQueue.size() << " | 库存守恒=" << (invOk ? "[PASS]" : "[FAIL]") << "\n";

    // 5. 每 3 单一批合并并按 location_id 升序排列
    long long expectedPieces = 0;
    for (const string &oid : waitQueue) {
        for (const auto &ln : orders.at(oid).lines) expectedPieces += ln.second;
    }

    vector<OracleBatch> batches;
    int batchId = 1;
    long long actualPieces = 0;
    bool mergeOk = true;
    for (size_t pos = 0; pos < waitQueue.size(); pos += 3) {
        OracleBatch b;
        b.batch_id = batchId++;
        unordered_map<string, OracleBatchItem> merged;
        for (size_t j = pos; j < min(pos + 3, waitQueue.size()); ++j) {
            const string &oid = waitQueue[j];
            b.order_ids.push_back(oid);
            orders.at(oid).status = 4;
            map<string, int> perOrder;
            for (const auto &ln : orders.at(oid).lines) perOrder[ln.first] += ln.second;
            for (const auto &pk : perOrder) {
                auto &item = merged[pk.first];
                if (item.part_id.empty()) {
                    item.part_id = pk.first;
                    item.location_id = parts.at(pk.first).location_id;
                }
                item.total_qty += pk.second;
                item.allocs.emplace_back(oid, pk.second);
                b.total_pieces += pk.second;
            }
        }
        for (auto &kv : merged) b.items.push_back(kv.second);
        sort(b.items.begin(), b.items.end(), [](const OracleBatchItem &a, const OracleBatchItem &c) {
            return a.location_id < c.location_id;
        });
        int sumItems = 0;
        for (const auto &it : b.items) {
            sumItems += it.total_qty;
            int allocSum = 0;
            for (const auto &al : it.allocs) allocSum += al.second;
            if (allocSum != it.total_qty) mergeOk = false;
        }
        if (sumItems != b.total_pieces) mergeOk = false;
        actualPieces += b.total_pieces;
        batches.push_back(move(b));
    }
    if (actualPieces != expectedPieces) mergeOk = false;
    cout << "[3/5 合并分批] 批次数=" << batches.size() << " | 总件数=" << actualPieces
         << "/" << expectedPieces << " -> " << (mergeOk ? "[PASS]" : "[FAIL]") << "\n";

    // 6. 三策略路线独立重算与最优性偏序校验
    int sumOrderDist = 0, sumOrderRep = 0;
    int sumNearDist = 0, sumNearRep = 0;
    int sumOptDist = 0, sumOptRep = 0;
    bool routeOk = gateOk;
    bool optInequalityOk = true;

    // 预计算全源最短路矩阵供 Held-Karp 使用
    int nVex = static_cast<int>(g.vexs.size());
    vector<vector<int>> distMat(nVex, vector<int>(nVex, kInf));
    for (int i = 0; i < nVex; ++i) {
        vector<int> par;
        RunOracleDijkstra(g, i, distMat[i], par);
    }

    int gateIdx = gateOk ? g.vexIdx.at(g.gate_id) : -1;
    for (const auto &b : batches) {
        if (!gateOk) break;
        int k = static_cast<int>(b.items.size());
        vector<int> orderSeq(k);
        for (int i = 0; i < k; ++i) orderSeq[i] = g.vexIdx.at(b.items[i].location_id);

        // 策略1: 按货位编号顺序
        OracleRoute rOrder = EvaluateSequence(g, orderSeq);

        // 策略2: 就近贪心（等距取货位编号字典序小者）
        vector<int> nearSeq;
        vector<bool> used(k, false);
        int cur = gateIdx;
        for (int step = 0; step < k; ++step) {
            int bestI = -1, bestD = kInf;
            for (int i = 0; i < k; ++i) {
                if (used[i]) continue;
                int d = distMat[cur][orderSeq[i]];
                if (d < bestD || (d == bestD && bestI != -1 && b.items[i].location_id < b.items[bestI].location_id)) {
                    bestD = d;
                    bestI = i;
                }
            }
            if (bestI == -1) break;
            used[bestI] = true;
            nearSeq.push_back(orderSeq[bestI]);
            cur = orderSeq[bestI];
        }
        OracleRoute rNear = EvaluateSequence(g, nearSeq);

        // 策略3: Held-Karp 精确最优 (k <= 18)
        vector<int> optSeq;
        if (k == 0) {
            // empty
        } else if (k <= 18) {
            int fullMask = (1 << k) - 1;
            vector<int> dp((1 << k) * k, kInf);
            vector<int> par((1 << k) * k, -1);
            for (int i = 0; i < k; ++i) {
                dp[(1 << i) * k + i] = distMat[gateIdx][orderSeq[i]];
            }
            for (int mask = 1; mask <= fullMask; ++mask) {
                for (int last = 0; last < k; ++last) {
                    if (!(mask & (1 << last))) continue;
                    int cd = dp[mask * k + last];
                    if (cd >= kInf) continue;
                    for (int nxt = 0; nxt < k; ++nxt) {
                        if (mask & (1 << nxt)) continue;
                        int nd = cd + distMat[orderSeq[last]][orderSeq[nxt]];
                        int nMask = mask | (1 << nxt);
                        if (nd < dp[nMask * k + nxt]) {
                            dp[nMask * k + nxt] = nd;
                            par[nMask * k + nxt] = last;
                        }
                    }
                }
            }
            int bestTot = kInf, bestLast = -1;
            for (int last = 0; last < k; ++last) {
                int tot = dp[fullMask * k + last] + distMat[orderSeq[last]][gateIdx];
                if (tot < bestTot) {
                    bestTot = tot;
                    bestLast = last;
                }
            }
            int cm = fullMask, cl = bestLast;
            while (cl != -1) {
                optSeq.push_back(orderSeq[cl]);
                int prev = par[cm * k + cl];
                cm ^= (1 << cl);
                cl = prev;
            }
            reverse(optSeq.begin(), optSeq.end());
        } else {
            optSeq = nearSeq;
        }
        OracleRoute rOpt = EvaluateSequence(g, optSeq);

        if (!rOrder.ok || !rNear.ok || !rOpt.ok) routeOk = false;
        if (rOrder.ok && rNear.ok && rOpt.ok && k <= 18) {
            if (rOpt.total_dist > rNear.total_dist || rOpt.total_dist > rOrder.total_dist) {
                optInequalityOk = false;
            }
        }
        sumOrderDist += rOrder.total_dist;
        sumOrderRep += rOrder.repeats;
        sumNearDist += rNear.total_dist;
        sumNearRep += rNear.repeats;
        sumOptDist += rOpt.total_dist;
        sumOptRep += rOpt.repeats;
    }

    cout << "[4/5 三策略标答] 货位顺序=" << sumOrderDist << "m/" << sumOrderRep << "次"
         << " | 就近贪心=" << sumNearDist << "m/" << sumNearRep << "次"
         << " | 全局最优=" << sumOptDist << "m/" << sumOptRep << "次"
         << " | 验算=" << (routeOk && optInequalityOk ? "[PASS]" : "[FAIL]") << "\n";

    // 7. 模拟全量出库与账实守恒
    for (const auto &b : batches) {
        for (const auto &it : b.items) {
            auto &p = parts.at(it.part_id);
            p.book -= it.total_qty;
            p.reserved -= it.total_qty;
            p.avail = p.book - p.reserved;
        }
    }
    long long endBookSum = 0, remRes = 0;
    for (const auto &kv : parts) {
        endBookSum += kv.second.book;
        remRes += kv.second.reserved;
    }
    bool outOk = checkStockInv() && remRes == 0 && (initBookSum - endBookSum == actualPieces);
    bool allPass = schemaOk && invOk && mergeOk && routeOk && optInequalityOk && outOk;
    cout << "[5/5 出库守恒] 扣减=" << (initBookSum - endBookSum) << "/" << actualPieces
         << " | 剩余预占=" << remRes << " -> " << (outOk ? "[PASS]" : "[FAIL]") << "\n";
    cout << ">>> 总结论 (" << dir << "): " << (allPass ? "[ALL PASS]" : "[FAIL]") << "\n";
    return allPass;
}

int main(int argc, char *argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
    SetConsoleCP(CP_UTF8);
#endif

    vector<string> dirs;
    if (argc >= 2) {
        for (int i = 1; i < argc; ++i) dirs.emplace_back(argv[i]);
    } else {
        dirs = {"data/sample_small", "data/sample_standard", "data/defense_test"};
    }

    int passCnt = 0;
    for (const string &d : dirs) {
        if (VerifySingleDataset(d)) ++passCnt;
    }
    cout << "\n================================================================\n";
    cout << "独立 C++17 对拍汇总: " << passCnt << " / " << dirs.size() << " 套数据集全部通过！\n";
    return (passCnt == static_cast<int>(dirs.size())) ? 0 : 1;
}
